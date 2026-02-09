#pragma once

#include <memory>
#include <string>

#include <prometheus/counter.h>
#include <prometheus/exposer.h>
#include <prometheus/histogram.h>
#include <prometheus/registry.h>

namespace search {

/// Prometheus metrics for the search pipeline.
class StageMetrics {
public:
    explicit StageMetrics(int metrics_port);

    /// Record latency for a pipeline stage (in microseconds).
    void record_latency(const std::string& stage, double latency_us);

    /// Increment QPS counter for a stage.
    void inc_qps(const std::string& stage);

    /// Increment error counter for a stage.
    void inc_error(const std::string& stage);

    /// Increment degradation counter.
    void inc_degradation(const std::string& stage);

    /// Record candidate count at a stage.
    void record_candidates(const std::string& stage, double count);

    /// Record cache hit/miss.
    void inc_cache_hit(const std::string& level);
    void inc_cache_miss(const std::string& level);

private:
    std::unique_ptr<prometheus::Exposer> exposer_;
    std::shared_ptr<prometheus::Registry> registry_;

    prometheus::Family<prometheus::Histogram>& latency_family_;
    prometheus::Family<prometheus::Counter>& qps_family_;
    prometheus::Family<prometheus::Counter>& error_family_;
    prometheus::Family<prometheus::Counter>& degradation_family_;
    prometheus::Family<prometheus::Histogram>& candidates_family_;
    prometheus::Family<prometheus::Counter>& cache_hit_family_;
    prometheus::Family<prometheus::Counter>& cache_miss_family_;
};

}  // namespace search
