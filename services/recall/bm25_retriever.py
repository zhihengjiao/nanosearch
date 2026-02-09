"""BM25 retrieval using Pyserini's LuceneSearcher."""

import logging
import os
import time

from pyserini.search.lucene import LuceneSearcher

logger = logging.getLogger(__name__)

INDEX_PATH = os.environ.get(
    "BM25_INDEX_PATH", "msmarco-v1-passage"
)


class BM25Retriever:
    """BM25 sparse retrieval over MS MARCO passages."""

    def __init__(self):
        logger.info("Loading BM25 index from %s ...", INDEX_PATH)
        try:
            # Try prebuilt index first
            self.searcher = LuceneSearcher.from_prebuilt_index(INDEX_PATH)
        except Exception:
            # Fall back to local path
            self.searcher = LuceneSearcher(INDEX_PATH)
        logger.info("BM25 index loaded.")

    def search(self, query: str, top_k: int = 1000):
        """Return list of (doc_id, score, text) tuples."""
        start = time.monotonic()
        hits = self.searcher.search(query, k=top_k)
        latency_us = int((time.monotonic() - start) * 1_000_000)

        results = []
        for hit in hits:
            doc = self.searcher.doc(hit.docid)
            text = doc.raw() if doc else ""
            results.append((hit.docid, hit.score, text))

        logger.debug("BM25 query=%r top_k=%d hits=%d latency=%dus",
                      query, top_k, len(results), latency_us)
        return results, latency_us
