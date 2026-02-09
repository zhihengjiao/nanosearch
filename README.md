# NanoSearch — Multi-Stage Search Pipeline

A production-style multi-stage search system demonstrating modern search architecture.
Core orchestrator in **C++ (Bazel + gRPC)**, model serving in **Python (PyTorch)**.

## Architecture

```
Client → HTTP :8080
            │
   ┌────────▼────────┐
   │  search-engine   │  C++ single binary
   │  (Gateway +      │  • HTTP server (cpp-httplib)
   │   Orchestrator +  │  • gRPC client to Python services
   │   RRF Fusion +    │  • L1 LRU cache + L2 Redis
   │   Reranker +      │  • Circuit breaker per downstream
   │   Cache +         │  • Prometheus metrics
   │   Metrics)        │  • Structured logging (spdlog)
   └──┬──────────┬────┘
      │ gRPC     │ gRPC
      ▼          ▼
┌──────────┐ ┌──────────┐
│ recall-  │ │ rank-    │
│ service  │ │ service  │
│ (Python) │ │ (Python) │
│ :50051   │ │ :50052   │
└──────────┘ └──────────┘
      + Redis :6379
      + Prometheus :9091
      + Grafana :3000
```

## Pipeline Stages

| Stage            | Candidates | Latency (CPU) |
|------------------|------------|---------------|
| Recall (parallel)| → 1000     | ~15ms         |
| RRF Fusion       | 1000       | ~3ms          |
| Coarse Rank      | 1000 → 100 | ~80ms         |
| Fine Rank        | 100 → 20   | ~200ms        |
| Rerank (MMR)     | 20 → 10    | ~2ms          |
| **Total**        |            | **~310ms**    |

## Quick Start

```bash
# 1. Build & start all services
docker-compose up -d --build

# 2. Download MS MARCO data (first time only)
bash data/download_msmarco.sh

# 3. Health check
curl http://localhost:8080/health

# 4. Search
curl "http://localhost:8080/search?q=what+is+machine+learning&page_size=10"

# 5. Run benchmark
python3 benchmark/run_benchmark.py --queries 100 --concurrency 4
```

## Monitoring

- **Prometheus**: http://localhost:9091
- **Grafana**: http://localhost:3000 (admin/admin)
  - Pre-provisioned dashboard: "Search Pipeline"

## Features

- **Parallel recall**: BM25 (Pyserini) + Dense (sentence-transformers + FAISS)
- **RRF fusion**: Reciprocal Rank Fusion to merge results
- **Two-stage ranking**: MiniLM (22M) coarse → Electra-base (110M) fine
- **MMR reranking**: Maximal Marginal Relevance for diversity
- **Deduplication**: Cosine similarity > 0.95 removal
- **Freshness boost**: Recent docs get 1.2x score
- **Two-level cache**: L1 in-process LRU + L2 Redis
- **Circuit breaker**: Per-downstream with Closed/Open/HalfOpen states
- **Graceful degradation**: Fallback on timeout at each stage
- **Rate limiting**: Token bucket
- **Observability**: Prometheus metrics + Grafana dashboard

## Development

### Build C++ search-engine locally

```bash
bazel build //search-engine:search-engine
```

### Run Python services locally

```bash
# Generate proto
pip install grpcio-tools
python -m grpc_tools.protoc -Iproto --python_out=proto_gen --grpc_python_out=proto_gen proto/recall.proto proto/ranker.proto

# Recall service
cd services/recall && pip install -r requirements.txt && python server.py

# Rank service
cd services/rank && pip install -r requirements.txt && python server.py
```

## Deploy to Hetzner CPX31

```bash
bash deploy/hetzner_setup.sh
```

## License

MIT
