"""Integration test: send queries to running gRPC services."""

import os
import sys

import grpc

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "../../proto_gen"))

import recall_pb2
import recall_pb2_grpc
import ranker_pb2
import ranker_pb2_grpc


def test_bm25_recall():
    channel = grpc.insecure_channel("localhost:50051")
    stub = recall_pb2_grpc.RecallServiceStub(channel)
    request = recall_pb2.RecallRequest(query="what is machine learning", top_k=10)
    response = stub.BM25Recall(request, timeout=10)
    print(f"BM25 recall: {len(response.results)} results, "
          f"latency={response.latency_us}us")
    for r in response.results[:3]:
        print(f"  {r.doc_id}: {r.score:.4f} - {r.text[:80]}...")
    assert len(response.results) > 0


def test_dense_recall():
    channel = grpc.insecure_channel("localhost:50051")
    stub = recall_pb2_grpc.RecallServiceStub(channel)
    request = recall_pb2.RecallRequest(query="what is machine learning", top_k=10)
    response = stub.DenseRecall(request, timeout=10)
    print(f"Dense recall: {len(response.results)} results, "
          f"latency={response.latency_us}us")
    for r in response.results[:3]:
        print(f"  {r.doc_id}: {r.score:.4f} - {r.text[:80]}...")


def test_coarse_rank():
    # First get some recall results
    recall_channel = grpc.insecure_channel("localhost:50051")
    recall_stub = recall_pb2_grpc.RecallServiceStub(recall_channel)
    recall_resp = recall_stub.BM25Recall(
        recall_pb2.RecallRequest(query="what is machine learning", top_k=10),
        timeout=10
    )

    # Then rank them
    rank_channel = grpc.insecure_channel("localhost:50052")
    rank_stub = ranker_pb2_grpc.RankServiceStub(rank_channel)
    rank_request = ranker_pb2.RankRequest(
        query="what is machine learning",
        candidates=list(recall_resp.results)
    )
    rank_resp = rank_stub.CoarseRank(rank_request, timeout=30)
    print(f"Coarse rank: {len(rank_resp.results)} results, "
          f"latency={rank_resp.latency_us}us")
    for r in rank_resp.results[:3]:
        print(f"  {r.doc_id}: {r.score:.4f} - {r.text[:80]}...")


if __name__ == "__main__":
    print("=== BM25 Recall ===")
    test_bm25_recall()
    print("\n=== Dense Recall ===")
    test_dense_recall()
    print("\n=== Coarse Rank ===")
    test_coarse_rank()
    print("\nAll tests passed!")
