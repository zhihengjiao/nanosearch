"""gRPC server for rank-service (Coarse + Fine ranking)."""

import logging
import os
import sys
import time
from concurrent import futures

import grpc

# Add proto path
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "../../proto_gen"))

import recall_pb2
import ranker_pb2
import ranker_pb2_grpc

from coarse_ranker import CoarseRanker
from fine_ranker import FineRanker

logger = logging.getLogger(__name__)

GRPC_PORT = int(os.environ.get("GRPC_PORT", "50052"))
GRPC_WORKERS = int(os.environ.get("GRPC_WORKERS", "4"))


class RankServicer(ranker_pb2_grpc.RankServiceServicer):
    """gRPC servicer implementing CoarseRank and FineRank."""

    def __init__(self):
        logger.info("Initializing rank servicer...")
        self.coarse = CoarseRanker()
        self.fine = FineRanker()
        logger.info("Rank servicer ready.")

    def CoarseRank(self, request, context):
        logger.info("CoarseRank query=%r candidates=%d",
                     request.query, len(request.candidates))
        try:
            doc_ids = [c.doc_id for c in request.candidates]
            doc_texts = [c.text for c in request.candidates]
            results, latency_us = self.coarse.rank(
                request.query, doc_ids, doc_texts
            )
            response = ranker_pb2.RankResponse(latency_us=latency_us)
            for doc_id, score, text in results:
                response.results.append(recall_pb2.DocScore(
                    doc_id=str(doc_id), score=float(score), text=str(text)
                ))
            return response
        except Exception as e:
            logger.error("CoarseRank error: %s", e, exc_info=True)
            context.set_code(grpc.StatusCode.INTERNAL)
            context.set_details(str(e))
            return ranker_pb2.RankResponse()

    def FineRank(self, request, context):
        logger.info("FineRank query=%r candidates=%d",
                     request.query, len(request.candidates))
        try:
            doc_ids = [c.doc_id for c in request.candidates]
            doc_texts = [c.text for c in request.candidates]
            results, latency_us = self.fine.rank(
                request.query, doc_ids, doc_texts
            )
            response = ranker_pb2.RankResponse(latency_us=latency_us)
            for doc_id, score, text in results:
                response.results.append(recall_pb2.DocScore(
                    doc_id=str(doc_id), score=float(score), text=str(text)
                ))
            return response
        except Exception as e:
            logger.error("FineRank error: %s", e, exc_info=True)
            context.set_code(grpc.StatusCode.INTERNAL)
            context.set_details(str(e))
            return ranker_pb2.RankResponse()


def serve():
    logging.basicConfig(
        level=logging.INFO,
        format="%(asctime)s [%(levelname)s] %(name)s: %(message)s"
    )

    server = grpc.server(futures.ThreadPoolExecutor(max_workers=GRPC_WORKERS))
    ranker_pb2_grpc.add_RankServiceServicer_to_server(
        RankServicer(), server
    )
    server.add_insecure_port(f"[::]:{GRPC_PORT}")
    server.start()
    logger.info("Rank service listening on port %d", GRPC_PORT)
    server.wait_for_termination()


if __name__ == "__main__":
    serve()
