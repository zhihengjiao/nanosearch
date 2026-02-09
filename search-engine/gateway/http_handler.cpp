#include "gateway/http_handler.h"

#include <chrono>

#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

#include "orchestrator/search_service.h"

namespace search {

HttpHandler::HttpHandler(std::shared_ptr<SearchService> search_service,
                         std::shared_ptr<StageMetrics> metrics,
                         double rate_limit_qps, int rate_limit_burst)
    : search_service_(std::move(search_service)),
      metrics_(std::move(metrics)),
      rate_limiter_(rate_limit_qps, rate_limit_burst) {}

void HttpHandler::serve(int port) {
    // Serve frontend static files
    server_.set_mount_point("/", "static");

    server_.Get("/search", [this](const httplib::Request& req,
                                   httplib::Response& res) {
        handle_search(req, res);
    });

    server_.Get("/health", [this](const httplib::Request& req,
                                   httplib::Response& res) {
        handle_health(req, res);
    });

    spdlog::info("HTTP server listening on port {}", port);
    server_.listen("0.0.0.0", port);
}

void HttpHandler::stop() {
    server_.stop();
}

void HttpHandler::handle_search(const httplib::Request& req,
                                 httplib::Response& res) {
    // Rate limiting
    if (!rate_limiter_.allow()) {
        res.status = 429;
        res.set_content(R"({"error":"rate limit exceeded"})", "application/json");
        return;
    }

    // Parse query params
    auto q_it = req.params.find("q");
    if (q_it == req.params.end() || q_it->second.empty()) {
        res.status = 400;
        res.set_content(R"({"error":"missing query parameter 'q'"})",
                        "application/json");
        return;
    }
    std::string query = q_it->second;

    int page_size = 10;
    auto ps_it = req.params.find("page_size");
    if (ps_it != req.params.end()) {
        try {
            page_size = std::stoi(ps_it->second);
            if (page_size < 1) page_size = 1;
            if (page_size > 100) page_size = 100;
        } catch (...) {
            page_size = 10;
        }
    }

    spdlog::info("Search request: q={} page_size={}", query, page_size);
    metrics_->inc_qps("search");

    try {
        auto search_resp = search_service_->search(query, page_size);

        metrics_->record_latency("total",
                                 static_cast<double>(search_resp.total_latency_us));

        nlohmann::json response;
        response["query"] = query;
        response["latency_ms"] = search_resp.total_latency_us / 1000.0;
        response["cache_hit"] = search_resp.cache_hit;

        // Per-stage breakdown
        response["stages"] = nlohmann::json::array();
        for (const auto& stage : search_resp.stages) {
            response["stages"].push_back({
                {"name", stage.name},
                {"latency_us", stage.latency_us},
                {"latency_ms", stage.latency_us / 1000.0},
                {"candidates", stage.candidates}
            });
        }

        response["results"] = nlohmann::json::array();
        for (const auto& doc : search_resp.results) {
            response["results"].push_back({
                {"doc_id", doc.doc_id},
                {"score", doc.score},
                {"text", doc.text}
            });
        }

        res.set_content(response.dump(), "application/json");
    } catch (const std::exception& e) {
        spdlog::error("Search error: {}", e.what());
        metrics_->inc_error("search");
        res.status = 500;
        res.set_content(
            nlohmann::json({{"error", e.what()}}).dump(),
            "application/json");
    }
}

void HttpHandler::handle_health(const httplib::Request& /*req*/,
                                 httplib::Response& res) {
    res.set_content(R"({"status":"ok"})", "application/json");
}

}  // namespace search
