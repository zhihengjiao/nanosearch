#include "orchestrator/search_service.h"

#include <algorithm>
#include <chrono>
#include <future>

#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

namespace search {

SearchService::SearchService(const SearchConfig& config,
                             std::shared_ptr<QueryCache> cache,
                             std::shared_ptr<StageMetrics> metrics)
    : config_(config),
      cache_(std::move(cache)),
      metrics_(std::move(metrics)),
      fusion_(config.rrf_k),
      mmr_(config.mmr_lambda),
      dedup_(config.dedup_threshold),
      freshness_(config.freshness_boost_days, config.freshness_boost_factor),
      cb_bm25_("bm25", config.cb_fail_threshold, config.cb_recover_timeout_seconds),
      cb_dense_("dense", config.cb_fail_threshold, config.cb_recover_timeout_seconds),
      cb_coarse_("coarse_rank", config.cb_fail_threshold, config.cb_recover_timeout_seconds),
      cb_fine_("fine_rank", config.cb_fail_threshold, config.cb_recover_timeout_seconds) {
    // Create gRPC channels
    auto recall_channel = grpc::CreateChannel(
        config_.bm25_addr, grpc::InsecureChannelCredentials());
    recall_stub_ = ::search::RecallService::NewStub(recall_channel);

    auto rank_channel = grpc::CreateChannel(
        config_.coarse_rank_addr, grpc::InsecureChannelCredentials());
    rank_stub_ = ::search::RankService::NewStub(rank_channel);

    spdlog::info("SearchService initialized. recall={} rank={}",
                 config_.bm25_addr, config_.coarse_rank_addr);
}

SearchResponse SearchService::search(const std::string& query,
                                      int page_size) {
    SearchResponse resp;
    auto total_start = std::chrono::steady_clock::now();
    auto deadline = total_start + std::chrono::milliseconds(config_.total_timeout_ms);

    // 1. Check cache
    auto cache_key = make_cache_key(query, page_size);
    auto cached = cache_->get(cache_key);
    if (cached.has_value()) {
        spdlog::info("Cache hit for query={}", query);
        metrics_->inc_cache_hit("combined");
        try {
            auto j = nlohmann::json::parse(cached.value());
            for (const auto& item : j) {
                resp.results.push_back({
                    item["doc_id"].get<std::string>(),
                    item["score"].get<float>(),
                    item["text"].get<std::string>()
                });
            }
            resp.cache_hit = true;
            resp.total_latency_us = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - total_start).count();
            return resp;
        } catch (...) {
            spdlog::warn("Failed to deserialize cached result");
        }
    }
    metrics_->inc_cache_miss("combined");

    // 2. Recall (parallel BM25 + Dense)
    auto recall_start = std::chrono::steady_clock::now();
    auto recall_results = do_recall(query, deadline);
    auto recall_us = std::chrono::duration_cast<std::chrono::microseconds>(
                         std::chrono::steady_clock::now() - recall_start).count();
    metrics_->record_latency("recall", static_cast<double>(recall_us));
    metrics_->record_candidates("recall", static_cast<double>(recall_results.size()));
    resp.stages.push_back({"recall", recall_us, static_cast<int>(recall_results.size())});

    if (recall_results.empty()) {
        spdlog::warn("Recall returned 0 results for query={}", query);
        resp.total_latency_us = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - total_start).count();
        return resp;
    }

    // 3. RRF Fusion (already done in do_recall)
    // Trim to coarse input size
    int recall_count = static_cast<int>(recall_results.size());
    if (recall_count > config_.coarse_input_size) {
        recall_results.resize(config_.coarse_input_size);
    }

    // 4. Coarse Rank (with graceful degradation)
    auto coarse_start = std::chrono::steady_clock::now();
    auto remaining_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            deadline - coarse_start).count();
    int coarse_timeout = std::min(config_.coarse_timeout_ms,
                                   static_cast<int>(remaining_ms));

    auto coarse_results = do_coarse_rank(query, recall_results, coarse_timeout);
    auto coarse_us = std::chrono::duration_cast<std::chrono::microseconds>(
                         std::chrono::steady_clock::now() - coarse_start).count();
    metrics_->record_latency("coarse_rank", static_cast<double>(coarse_us));

    if (coarse_results.empty()) {
        spdlog::warn("Coarse rank failed, falling back to RRF scores");
        metrics_->inc_degradation("coarse_rank");
        coarse_results = recall_results;
    }

    if (static_cast<int>(coarse_results.size()) > config_.fine_input_size) {
        coarse_results.resize(config_.fine_input_size);
    }
    metrics_->record_candidates("coarse_rank",
                                static_cast<double>(coarse_results.size()));
    resp.stages.push_back({"coarse_rank", coarse_us, static_cast<int>(coarse_results.size())});

    // 5. Fine Rank (with graceful degradation)
    auto fine_start = std::chrono::steady_clock::now();
    remaining_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                       deadline - fine_start).count();
    int fine_timeout = std::min(config_.fine_timeout_ms,
                                 static_cast<int>(remaining_ms));

    auto fine_results = do_fine_rank(query, coarse_results, fine_timeout);
    auto fine_us = std::chrono::duration_cast<std::chrono::microseconds>(
                       std::chrono::steady_clock::now() - fine_start).count();
    metrics_->record_latency("fine_rank", static_cast<double>(fine_us));

    if (fine_results.empty()) {
        spdlog::warn("Fine rank failed, falling back to coarse rank results");
        metrics_->inc_degradation("fine_rank");
        fine_results = coarse_results;
    }

    if (static_cast<int>(fine_results.size()) > config_.fine_output_size) {
        fine_results.resize(config_.fine_output_size);
    }
    metrics_->record_candidates("fine_rank",
                                static_cast<double>(fine_results.size()));
    resp.stages.push_back({"fine_rank", fine_us, static_cast<int>(fine_results.size())});

    // 6. Rerank (MMR + dedup + freshness)
    auto rerank_start = std::chrono::steady_clock::now();
    auto final_results = do_rerank(fine_results, page_size);
    auto rerank_us = std::chrono::duration_cast<std::chrono::microseconds>(
                         std::chrono::steady_clock::now() - rerank_start).count();
    metrics_->record_latency("rerank", static_cast<double>(rerank_us));
    metrics_->record_candidates("rerank",
                                static_cast<double>(final_results.size()));
    resp.stages.push_back({"rerank", rerank_us, static_cast<int>(final_results.size())});

    // 7. Cache result
    nlohmann::json j = nlohmann::json::array();
    for (const auto& doc : final_results) {
        j.push_back({{"doc_id", doc.doc_id},
                      {"score", doc.score},
                      {"text", doc.text}});
    }
    cache_->put(cache_key, j.dump());

    resp.results = std::move(final_results);
    resp.total_latency_us = std::chrono::duration_cast<std::chrono::microseconds>(
                                std::chrono::steady_clock::now() - total_start).count();
    spdlog::info("Search complete: query={} results={} latency={}ms",
                 query, resp.results.size(), resp.total_latency_us / 1000.0);

    return resp;
}

std::vector<DocResult> SearchService::do_recall(
    const std::string& query,
    std::chrono::steady_clock::time_point deadline) {

    auto remaining_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            deadline - std::chrono::steady_clock::now()).count();
    int timeout_ms = std::min(config_.recall_timeout_ms,
                               static_cast<int>(remaining_ms));

    if (config_.parallel_recall) {
        // Launch BM25 and Dense in parallel
        auto bm25_future = std::async(std::launch::async, [&]() {
            return do_bm25_recall(query, config_.bm25_top_k, timeout_ms);
        });
        auto dense_future = std::async(std::launch::async, [&]() {
            return do_dense_recall(query, config_.dense_top_k, timeout_ms);
        });

        auto bm25_results = bm25_future.get();
        auto dense_results = dense_future.get();

        // Fuse results
        auto fuse_start = std::chrono::steady_clock::now();
        auto fused = fusion_.fuse({bm25_results, dense_results});
        auto fuse_us = std::chrono::duration_cast<std::chrono::microseconds>(
                           std::chrono::steady_clock::now() - fuse_start).count();
        metrics_->record_latency("fusion", static_cast<double>(fuse_us));

        return fused;
    } else {
        auto bm25_results = do_bm25_recall(query, config_.bm25_top_k, timeout_ms);
        return bm25_results;
    }
}

std::vector<DocResult> SearchService::do_bm25_recall(
    const std::string& query, int top_k, int timeout_ms) {

    if (!cb_bm25_.allow_request()) {
        spdlog::warn("BM25 circuit breaker open");
        metrics_->inc_error("bm25");
        return {};
    }

    try {
        ::search::RecallRequest request;
        request.set_query(query);
        request.set_top_k(top_k);

        ::search::RecallResponse response;
        grpc::ClientContext context;
        context.set_deadline(std::chrono::system_clock::now() +
                             std::chrono::milliseconds(timeout_ms));

        auto status = recall_stub_->BM25Recall(&context, request, &response);
        if (!status.ok()) {
            spdlog::error("BM25 recall RPC failed: {}", status.error_message());
            cb_bm25_.record_failure();
            metrics_->inc_error("bm25");
            return {};
        }

        cb_bm25_.record_success();
        metrics_->inc_qps("bm25");

        std::vector<DocResult> results;
        results.reserve(response.results_size());
        for (const auto& doc : response.results()) {
            results.push_back({doc.doc_id(), doc.score(), doc.text()});
        }
        return results;
    } catch (const std::exception& e) {
        spdlog::error("BM25 recall exception: {}", e.what());
        cb_bm25_.record_failure();
        metrics_->inc_error("bm25");
        return {};
    }
}

std::vector<DocResult> SearchService::do_dense_recall(
    const std::string& query, int top_k, int timeout_ms) {

    if (!cb_dense_.allow_request()) {
        spdlog::warn("Dense circuit breaker open");
        metrics_->inc_error("dense");
        return {};
    }

    try {
        ::search::RecallRequest request;
        request.set_query(query);
        request.set_top_k(top_k);

        ::search::RecallResponse response;
        grpc::ClientContext context;
        context.set_deadline(std::chrono::system_clock::now() +
                             std::chrono::milliseconds(timeout_ms));

        auto status = recall_stub_->DenseRecall(&context, request, &response);
        if (!status.ok()) {
            spdlog::error("Dense recall RPC failed: {}", status.error_message());
            cb_dense_.record_failure();
            metrics_->inc_error("dense");
            return {};
        }

        cb_dense_.record_success();
        metrics_->inc_qps("dense");

        std::vector<DocResult> results;
        results.reserve(response.results_size());
        for (const auto& doc : response.results()) {
            results.push_back({doc.doc_id(), doc.score(), doc.text()});
        }
        return results;
    } catch (const std::exception& e) {
        spdlog::error("Dense recall exception: {}", e.what());
        cb_dense_.record_failure();
        metrics_->inc_error("dense");
        return {};
    }
}

std::vector<DocResult> SearchService::do_coarse_rank(
    const std::string& query, std::vector<DocResult> candidates,
    int timeout_ms) {

    if (!cb_coarse_.allow_request()) {
        spdlog::warn("Coarse rank circuit breaker open");
        return {};
    }

    try {
        ::search::RankRequest request;
        request.set_query(query);
        for (const auto& doc : candidates) {
            auto* c = request.add_candidates();
            c->set_doc_id(doc.doc_id);
            c->set_score(doc.score);
            c->set_text(doc.text);
        }

        ::search::RankResponse response;
        grpc::ClientContext context;
        context.set_deadline(std::chrono::system_clock::now() +
                             std::chrono::milliseconds(timeout_ms));

        auto status = rank_stub_->CoarseRank(&context, request, &response);
        if (!status.ok()) {
            spdlog::error("Coarse rank RPC failed: {}", status.error_message());
            cb_coarse_.record_failure();
            metrics_->inc_error("coarse_rank");
            return {};
        }

        cb_coarse_.record_success();
        metrics_->inc_qps("coarse_rank");

        std::vector<DocResult> results;
        results.reserve(response.results_size());
        for (const auto& doc : response.results()) {
            results.push_back({doc.doc_id(), doc.score(), doc.text()});
        }
        return results;
    } catch (const std::exception& e) {
        spdlog::error("Coarse rank exception: {}", e.what());
        cb_coarse_.record_failure();
        metrics_->inc_error("coarse_rank");
        return {};
    }
}

std::vector<DocResult> SearchService::do_fine_rank(
    const std::string& query, std::vector<DocResult> candidates,
    int timeout_ms) {

    if (!cb_fine_.allow_request()) {
        spdlog::warn("Fine rank circuit breaker open");
        return {};
    }

    try {
        ::search::RankRequest request;
        request.set_query(query);
        for (const auto& doc : candidates) {
            auto* c = request.add_candidates();
            c->set_doc_id(doc.doc_id);
            c->set_score(doc.score);
            c->set_text(doc.text);
        }

        ::search::RankResponse response;
        grpc::ClientContext context;
        context.set_deadline(std::chrono::system_clock::now() +
                             std::chrono::milliseconds(timeout_ms));

        auto status = rank_stub_->FineRank(&context, request, &response);
        if (!status.ok()) {
            spdlog::error("Fine rank RPC failed: {}", status.error_message());
            cb_fine_.record_failure();
            metrics_->inc_error("fine_rank");
            return {};
        }

        cb_fine_.record_success();
        metrics_->inc_qps("fine_rank");

        std::vector<DocResult> results;
        results.reserve(response.results_size());
        for (const auto& doc : response.results()) {
            results.push_back({doc.doc_id(), doc.score(), doc.text()});
        }
        return results;
    } catch (const std::exception& e) {
        spdlog::error("Fine rank exception: {}", e.what());
        cb_fine_.record_failure();
        metrics_->inc_error("fine_rank");
        return {};
    }
}

std::vector<DocResult> SearchService::do_rerank(
    std::vector<DocResult> candidates, int page_size) {
    // 1. Dedup
    auto deduped = dedup_.dedup(candidates);

    // 2. Freshness boost
    auto boosted = freshness_.boost(deduped);

    // 3. MMR reranking
    auto final_results = mmr_.rerank(boosted, page_size);

    return final_results;
}

std::string SearchService::make_cache_key(const std::string& query,
                                           int page_size) {
    return "search:" + query + ":" + std::to_string(page_size);
}

}  // namespace search
