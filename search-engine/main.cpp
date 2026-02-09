#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>
#include <yaml-cpp/yaml.h>

#include "cache/query_cache.h"
#include "gateway/http_handler.h"
#include "metrics/stage_metrics.h"
#include "orchestrator/search_service.h"

using namespace search;

int main(int argc, char* argv[]) {
    spdlog::set_level(spdlog::level::info);
    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [%n] %v");

    // Load config
    std::string config_path = "config.yaml";
    if (argc > 1) {
        config_path = argv[1];
    }

    YAML::Node yaml;
    try {
        yaml = YAML::LoadFile(config_path);
    } catch (const std::exception& e) {
        spdlog::error("Failed to load config {}: {}", config_path, e.what());
        return 1;
    }

    spdlog::info("Loaded config from {}", config_path);

    // Parse config
    SearchConfig search_config;
    search_config.bm25_addr = yaml["recall"]["bm25_addr"].as<std::string>();
    search_config.dense_addr = yaml["recall"]["dense_addr"].as<std::string>();
    search_config.bm25_top_k = yaml["recall"]["bm25_top_k"].as<int>();
    search_config.dense_top_k = yaml["recall"]["dense_top_k"].as<int>();
    search_config.parallel_recall = yaml["recall"]["parallel"].as<bool>();
    search_config.recall_timeout_ms = yaml["recall"]["timeout_ms"].as<int>();

    search_config.rrf_k = yaml["fusion"]["rrf_k"].as<int>();

    search_config.coarse_rank_addr = yaml["coarse_rank"]["addr"].as<std::string>();
    search_config.coarse_input_size = yaml["coarse_rank"]["input_size"].as<int>();
    search_config.coarse_output_size = yaml["coarse_rank"]["output_size"].as<int>();
    search_config.coarse_timeout_ms = yaml["coarse_rank"]["timeout_ms"].as<int>();

    search_config.fine_rank_addr = yaml["fine_rank"]["addr"].as<std::string>();
    search_config.fine_input_size = yaml["fine_rank"]["input_size"].as<int>();
    search_config.fine_output_size = yaml["fine_rank"]["output_size"].as<int>();
    search_config.fine_timeout_ms = yaml["fine_rank"]["timeout_ms"].as<int>();

    search_config.mmr_lambda = yaml["rerank"]["mmr_lambda"].as<float>();
    search_config.dedup_threshold = yaml["rerank"]["dedup_threshold"].as<float>();
    search_config.freshness_boost_days = yaml["rerank"]["freshness_boost_days"].as<int>();
    search_config.freshness_boost_factor = yaml["rerank"]["freshness_boost_factor"].as<float>();

    search_config.total_timeout_ms = yaml["server"]["total_timeout_ms"].as<int>();
    search_config.cb_fail_threshold = yaml["circuit_breaker"]["fail_threshold"].as<int>();
    search_config.cb_recover_timeout_seconds = yaml["circuit_breaker"]["recover_timeout_seconds"].as<int>();

    int http_port = yaml["server"]["http_port"].as<int>();
    int metrics_port = yaml["server"]["metrics_port"].as<int>();

    int l1_capacity = yaml["cache"]["l1_capacity"].as<int>();
    int l1_ttl = yaml["cache"]["l1_ttl_seconds"].as<int>();
    int l2_ttl = yaml["cache"]["l2_ttl_seconds"].as<int>();
    std::string redis_addr = yaml["cache"]["redis_addr"].as<std::string>();

    // Initialize components
    auto metrics = std::make_shared<StageMetrics>(metrics_port);
    spdlog::info("Prometheus metrics exposed on port {}", metrics_port);

    auto cache = std::make_shared<QueryCache>(l1_capacity, l1_ttl,
                                               l2_ttl, redis_addr);

    auto search_service = std::make_shared<SearchService>(
        search_config, cache, metrics);

    // Rate limit: 100 QPS with burst of 200
    double rate_limit_qps = 100.0;
    int rate_limit_burst = 200;

    HttpHandler handler(search_service, metrics,
                        rate_limit_qps, rate_limit_burst);

    spdlog::info("Starting search-engine on port {}", http_port);
    handler.serve(http_port);

    return 0;
}
