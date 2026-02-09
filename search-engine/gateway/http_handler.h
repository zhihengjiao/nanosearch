#pragma once

#include <memory>
#include <string>

#include <httplib.h>

#include "gateway/rate_limiter.h"
#include "metrics/stage_metrics.h"

namespace search {

// Forward declaration
class SearchService;

/// HTTP gateway handling /search and /health endpoints.
class HttpHandler {
public:
    HttpHandler(std::shared_ptr<SearchService> search_service,
                std::shared_ptr<StageMetrics> metrics,
                double rate_limit_qps, int rate_limit_burst);

    /// Start the HTTP server (blocking).
    void serve(int port);

    /// Stop the server.
    void stop();

private:
    void handle_search(const httplib::Request& req, httplib::Response& res);
    void handle_health(const httplib::Request& req, httplib::Response& res);

    std::shared_ptr<SearchService> search_service_;
    std::shared_ptr<StageMetrics> metrics_;
    RateLimiter rate_limiter_;
    httplib::Server server_;
};

}  // namespace search
