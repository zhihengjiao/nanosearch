"""Coarse ranking using cross-encoder/ms-marco-MiniLM-L-6-v2."""

import logging
import os
import time

from transformers import AutoModelForSequenceClassification, AutoTokenizer
import torch

logger = logging.getLogger(__name__)

MODEL_NAME = os.environ.get(
    "COARSE_MODEL", "cross-encoder/ms-marco-MiniLM-L-6-v2"
)
MAX_LENGTH = 256
BATCH_SIZE = 128


class CoarseRanker:
    """Lightweight cross-encoder for coarse ranking (22M params)."""

    def __init__(self):
        logger.info("Loading coarse ranker model %s ...", MODEL_NAME)
        self.tokenizer = AutoTokenizer.from_pretrained(MODEL_NAME)
        self.model = AutoModelForSequenceClassification.from_pretrained(MODEL_NAME)
        self.model.eval()
        logger.info("Coarse ranker loaded.")

    @torch.no_grad()
    def rank(self, query: str, doc_ids: list, doc_texts: list):
        """Score and rank documents. Returns list of (doc_id, score, text)."""
        start = time.monotonic()
        pairs = [(query, text) for text in doc_texts]

        all_scores = []
        for i in range(0, len(pairs), BATCH_SIZE):
            batch = pairs[i:i + BATCH_SIZE]
            encoded = self.tokenizer(
                batch, padding=True, truncation=True,
                max_length=MAX_LENGTH, return_tensors="pt"
            )
            logits = self.model(**encoded).logits.squeeze(-1)
            all_scores.extend(logits.tolist())

        latency_us = int((time.monotonic() - start) * 1_000_000)

        results = list(zip(doc_ids, all_scores, doc_texts))
        results.sort(key=lambda x: x[1], reverse=True)

        logger.debug("CoarseRank query=%r candidates=%d latency=%dus",
                      query, len(doc_ids), latency_us)
        return results, latency_us
