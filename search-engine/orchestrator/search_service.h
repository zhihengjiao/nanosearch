#pragma once

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include <grpcpp/grpcpp.h>

#include "cache/query_cache.h"
#include "circuit_breaker/circuit_breaker.h"
#include "metrics/stage_metrics.h"
#include "orchestrator/fusion.h"
#include "reranker/dedup.h"
#include "reranker/freshness.h"
#include "reranker/mmr.h"

// Generated proto headers
#include "proto/recall.grpc.pb.h"
#include "proto/ranker.grpc.pb.h"

namespace search {

struct SearchConfig {
    // Recall
    std::string bm25_addr;
    std::string dense_addr;
    int bm25_top_k = 1000;
    int dense_top_k = 1000;
    bool parallel_recall = true;
    int recall_timeout_ms = 50;

    // Fusion
    int rrf_k = 60;

    // Coarse rank
    std::string coarse_rank_addr;
    int coarse_input_size = 1000;
    int coarse_output_size = 100;
    int coarse_timeout_ms = 120;

    // Fine rank
    std::string fine_rank_addr;
    int fine_input_size = 100;
    int fine_output_size = 20;
    int fine_timeout_ms = 250;

    // Rerank
    float mmr_lambda = 0.7f;
    float dedup_threshold = 0.95f;
    int freshness_boost_days = 7;
    float freshness_boost_factor = 1.2f;

    // Global
    int total_timeout_ms = 500;

    // Circuit breaker
    int cb_fail_threshold = 5;
    int cb_recover_timeout_seconds = 10;
};

/// Core search pipeline orchestrator.
class SearchService {
public:
    SearchService(const SearchConfig& config,
                  std::shared_ptr<QueryCache> cache,
                  std::shared_ptr<StageMetrics> metrics);

    /// Execute the full search pipeline.
    std::vector<DocResult> search(const std::string& query, int page_size);

private:
    // Pipeline stages
    std::vector<DocResult> do_recall(
        const std::string& query,
        std::chrono::steady_clock::time_point deadline);

    std::vector<DocResult> do_bm25_recall(const std::string& query, int top_k,
                                           int timeout_ms);
    std::vector<DocResult> do_dense_recall(const std::string& query, int top_k,
                                            int timeout_ms);

    std::vector<DocResult> do_coarse_rank(
        const std::string& query, std::vector<DocResult> candidates,
        int timeout_ms);

    std::vector<DocResult> do_fine_rank(
        const std::string& query, std::vector<DocResult> candidates,
        int timeout_ms);

    std::vector<DocResult> do_rerank(std::vector<DocResult> candidates,
                                      int page_size);

    // Helpers
    static std::string make_cache_key(const std::string& query, int page_size);

    SearchConfig config_;
    std::shared_ptr<QueryCache> cache_;
    std::shared_ptr<StageMetrics> metrics_;

    // gRPC stubs
    std::unique_ptr<::search::RecallService::Stub> recall_stub_;
    std::unique_ptr<::search::RankService::Stub> rank_stub_;

    // Pipeline components
    RRFFusion fusion_;
    MMRReranker mmr_;
    Deduplicator dedup_;
    FreshnessBooster freshness_;

    // Circuit breakers
    CircuitBreaker cb_bm25_;
    CircuitBreaker cb_dense_;
    CircuitBreaker cb_coarse_;
    CircuitBreaker cb_fine_;
};

}  // namespace search
