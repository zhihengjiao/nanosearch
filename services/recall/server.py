"""gRPC server for recall-service (BM25 + Dense retrieval)."""

import logging
import os
import sys
import time
from concurrent import futures

import grpc

# Add proto path
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "../../proto_gen"))

import recall_pb2
import recall_pb2_grpc

from bm25_retriever import BM25Retriever
from dense_retriever import DenseRetriever

logger = logging.getLogger(__name__)

GRPC_PORT = int(os.environ.get("GRPC_PORT", "50051"))
GRPC_WORKERS = int(os.environ.get("GRPC_WORKERS", "4"))


class RecallServicer(recall_pb2_grpc.RecallServiceServicer):
    """gRPC servicer implementing BM25Recall and DenseRecall."""

    def __init__(self):
        logger.info("Initializing recall servicer...")
        self.bm25 = BM25Retriever()
        self.dense = DenseRetriever()
        logger.info("Recall servicer ready.")

    def BM25Recall(self, request, context):
        logger.info("BM25Recall query=%r top_k=%d", request.query, request.top_k)
        try:
            results, latency_us = self.bm25.search(request.query, request.top_k)
            response = recall_pb2.RecallResponse(latency_us=latency_us)
            for doc_id, score, text in results:
                response.results.append(recall_pb2.DocScore(
                    doc_id=str(doc_id), score=float(score), text=str(text)
                ))
            return response
        except Exception as e:
            logger.error("BM25Recall error: %s", e, exc_info=True)
            context.set_code(grpc.StatusCode.INTERNAL)
            context.set_details(str(e))
            return recall_pb2.RecallResponse()

    def DenseRecall(self, request, context):
        logger.info("DenseRecall query=%r top_k=%d", request.query, request.top_k)
        try:
            results, latency_us = self.dense.search(request.query, request.top_k)
            response = recall_pb2.RecallResponse(latency_us=latency_us)
            for doc_id, score, text in results:
                response.results.append(recall_pb2.DocScore(
                    doc_id=str(doc_id), score=float(score), text=str(text)
                ))
            return response
        except Exception as e:
            logger.error("DenseRecall error: %s", e, exc_info=True)
            context.set_code(grpc.StatusCode.INTERNAL)
            context.set_details(str(e))
            return recall_pb2.RecallResponse()


def serve():
    logging.basicConfig(
        level=logging.INFO,
        format="%(asctime)s [%(levelname)s] %(name)s: %(message)s"
    )

    server = grpc.server(futures.ThreadPoolExecutor(max_workers=GRPC_WORKERS))
    recall_pb2_grpc.add_RecallServiceServicer_to_server(
        RecallServicer(), server
    )
    server.add_insecure_port(f"[::]:{GRPC_PORT}")
    server.start()
    logger.info("Recall service listening on port %d", GRPC_PORT)
    server.wait_for_termination()


if __name__ == "__main__":
    serve()
