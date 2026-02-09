#!/bin/bash
# Download MS MARCO passage ranking dataset and build dense index.
set -euo pipefail

DATA_DIR="${DATA_DIR:-/data}"
DENSE_INDEX_DIR="${DENSE_INDEX_DIR:-$DATA_DIR/dense_index}"
NUM_PASSAGES="${NUM_PASSAGES:-500000}"

echo "=== MS MARCO Data Download & Index Build ==="
echo "Data directory: $DATA_DIR"
echo "Dense index directory: $DENSE_INDEX_DIR"
echo "Number of passages: $NUM_PASSAGES"

mkdir -p "$DATA_DIR" "$DENSE_INDEX_DIR"

# --- Step 1: Download MS MARCO passages ---
echo ""
echo "[1/3] Downloading MS MARCO passages..."
COLLECTION_URL="https://msmarco.z22.web.core.windows.net/msmarcoranking/collection.tar.gz"
if [ ! -f "$DATA_DIR/collection.tsv" ]; then
    curl -L "$COLLECTION_URL" -o "$DATA_DIR/collection.tar.gz"
    tar -xzf "$DATA_DIR/collection.tar.gz" -C "$DATA_DIR"
    rm "$DATA_DIR/collection.tar.gz"
    echo "Downloaded $(wc -l < "$DATA_DIR/collection.tsv") passages."
else
    echo "collection.tsv already exists, skipping download."
fi

# --- Step 2: BM25 Index (Pyserini prebuilt) ---
echo ""
echo "[2/3] BM25 index will be auto-downloaded by Pyserini at startup."
echo "       Using prebuilt index: msmarco-v1-passage"

# --- Step 3: Build Dense Index ---
echo ""
echo "[3/3] Building dense (FAISS) index..."
python3 - <<'PYTHON_SCRIPT'
import json
import os
import sys

num_passages = int(os.environ.get("NUM_PASSAGES", "500000"))
data_dir = os.environ.get("DATA_DIR", "/data")
dense_index_dir = os.environ.get("DENSE_INDEX_DIR", f"{data_dir}/dense_index")

collection_path = os.path.join(data_dir, "collection.tsv")
if not os.path.exists(collection_path):
    print(f"ERROR: {collection_path} not found. Run download first.")
    sys.exit(1)

print(f"Reading up to {num_passages} passages from {collection_path}...")
doc_ids = []
texts = []
with open(collection_path, "r") as f:
    for i, line in enumerate(f):
        if i >= num_passages:
            break
        parts = line.strip().split("\t", 1)
        if len(parts) == 2:
            doc_ids.append(parts[0])
            texts.append(parts[1])

print(f"Read {len(doc_ids)} passages.")

# Build FAISS index
print("Loading sentence-transformers model...")
from sentence_transformers import SentenceTransformer
import faiss
import numpy as np

model = SentenceTransformer("sentence-transformers/all-MiniLM-L6-v2")
dim = model.get_sentence_embedding_dimension()
index = faiss.IndexFlatIP(dim)

batch_size = 256
for i in range(0, len(texts), batch_size):
    batch = texts[i:i + batch_size]
    embeddings = model.encode(batch, normalize_embeddings=True, show_progress_bar=False)
    index.add(np.array(embeddings, dtype=np.float32))
    if (i // batch_size) % 100 == 0:
        print(f"  Indexed {min(i + batch_size, len(texts))} / {len(texts)}")

print(f"Index built: {index.ntotal} vectors, dim={dim}")

# Save
os.makedirs(dense_index_dir, exist_ok=True)
faiss.write_index(index, os.path.join(dense_index_dir, "index.faiss"))
with open(os.path.join(dense_index_dir, "docids.json"), "w") as f:
    json.dump(doc_ids, f)
with open(os.path.join(dense_index_dir, "texts.json"), "w") as f:
    json.dump(texts, f)

print(f"Dense index saved to {dense_index_dir}")
PYTHON_SCRIPT

echo ""
echo "=== Done! ==="
echo "BM25 index: auto-downloaded by Pyserini"
echo "Dense index: $DENSE_INDEX_DIR"
