"""Dense retrieval using sentence-transformers + FAISS."""

import json
import logging
import os
import time

import faiss
import numpy as np
from sentence_transformers import SentenceTransformer

logger = logging.getLogger(__name__)

MODEL_NAME = os.environ.get(
    "DENSE_MODEL", "sentence-transformers/all-MiniLM-L6-v2"
)
INDEX_DIR = os.environ.get("DENSE_INDEX_DIR", "/data/dense_index")


class DenseRetriever:
    """Dense passage retrieval with FAISS IndexFlatIP."""

    def __init__(self):
        logger.info("Loading dense model %s ...", MODEL_NAME)
        self.model = SentenceTransformer(MODEL_NAME)

        index_path = os.path.join(INDEX_DIR, "index.faiss")
        docids_path = os.path.join(INDEX_DIR, "docids.json")
        texts_path = os.path.join(INDEX_DIR, "texts.json")

        if os.path.exists(index_path):
            logger.info("Loading FAISS index from %s ...", index_path)
            self.index = faiss.read_index(index_path)
            with open(docids_path, "r") as f:
                self.docids = json.load(f)
            with open(texts_path, "r") as f:
                self.texts = json.load(f)
        else:
            logger.warning("No pre-built dense index found at %s. "
                           "Will create empty index.", index_path)
            dim = self.model.get_sentence_embedding_dimension()
            self.index = faiss.IndexFlatIP(dim)
            self.docids = []
            self.texts = []

        logger.info("Dense index loaded: %d vectors", self.index.ntotal)

    def search(self, query: str, top_k: int = 1000):
        """Return list of (doc_id, score, text) tuples."""
        start = time.monotonic()

        query_vec = self.model.encode([query], normalize_embeddings=True)
        query_vec = np.array(query_vec, dtype=np.float32)

        k = min(top_k, self.index.ntotal) if self.index.ntotal > 0 else 0
        if k == 0:
            return [], 0

        scores, indices = self.index.search(query_vec, k)
        latency_us = int((time.monotonic() - start) * 1_000_000)

        results = []
        for score, idx in zip(scores[0], indices[0]):
            if idx < 0:
                continue
            doc_id = self.docids[idx] if idx < len(self.docids) else str(idx)
            text = self.texts[idx] if idx < len(self.texts) else ""
            results.append((doc_id, float(score), text))

        logger.debug("Dense query=%r top_k=%d hits=%d latency=%dus",
                      query, top_k, len(results), latency_us)
        return results, latency_us

    def build_index(self, doc_ids, texts, batch_size=256):
        """Build FAISS index from scratch. Used by data preparation script."""
        logger.info("Building dense index for %d documents...", len(texts))
        dim = self.model.get_sentence_embedding_dimension()
        self.index = faiss.IndexFlatIP(dim)
        self.docids = list(doc_ids)
        self.texts = list(texts)

        for i in range(0, len(texts), batch_size):
            batch = texts[i:i + batch_size]
            embeddings = self.model.encode(batch, normalize_embeddings=True,
                                           show_progress_bar=False)
            self.index.add(np.array(embeddings, dtype=np.float32))
            if (i // batch_size) % 100 == 0:
                logger.info("Indexed %d / %d", i + len(batch), len(texts))

        logger.info("Dense index built: %d vectors", self.index.ntotal)

    def save_index(self):
        """Save index to disk."""
        os.makedirs(INDEX_DIR, exist_ok=True)
        faiss.write_index(self.index, os.path.join(INDEX_DIR, "index.faiss"))
        with open(os.path.join(INDEX_DIR, "docids.json"), "w") as f:
            json.dump(self.docids, f)
        with open(os.path.join(INDEX_DIR, "texts.json"), "w") as f:
            json.dump(self.texts, f)
        logger.info("Dense index saved to %s", INDEX_DIR)
