#include "metrics/stage_metrics.h"

namespace search {

StageMetrics::StageMetrics(int metrics_port)
    : exposer_(std::make_unique<prometheus::Exposer>(
          "0.0.0.0:" + std::to_string(metrics_port))),
      registry_(std::make_shared<prometheus::Registry>()),
      latency_family_(prometheus::BuildHistogram()
                          .Name("search_stage_latency_us")
                          .Help("Per-stage latency in microseconds")
                          .Register(*registry_)),
      qps_family_(prometheus::BuildCounter()
                      .Name("search_stage_qps_total")
                      .Help("Per-stage request count")
                      .Register(*registry_)),
      error_family_(prometheus::BuildCounter()
                        .Name("search_stage_errors_total")
                        .Help("Per-stage error count")
                        .Register(*registry_)),
      degradation_family_(prometheus::BuildCounter()
                              .Name("search_stage_degradations_total")
                              .Help("Per-stage degradation count")
                              .Register(*registry_)),
      candidates_family_(prometheus::BuildHistogram()
                             .Name("search_stage_candidates")
                             .Help("Candidate count per stage")
                             .Register(*registry_)),
      cache_hit_family_(prometheus::BuildCounter()
                            .Name("search_cache_hits_total")
                            .Help("Cache hits")
                            .Register(*registry_)),
      cache_miss_family_(prometheus::BuildCounter()
                             .Name("search_cache_misses_total")
                             .Help("Cache misses")
                             .Register(*registry_)) {
    exposer_->RegisterCollectable(registry_);
}

void StageMetrics::record_latency(const std::string& stage, double latency_us) {
    auto& histogram = latency_family_.Add(
        {{"stage", stage}},
        prometheus::Histogram::BucketBoundaries{
            100, 500, 1000, 5000, 10000, 50000, 100000, 250000, 500000});
    histogram.Observe(latency_us);
}

void StageMetrics::inc_qps(const std::string& stage) {
    qps_family_.Add({{"stage", stage}}).Increment();
}

void StageMetrics::inc_error(const std::string& stage) {
    error_family_.Add({{"stage", stage}}).Increment();
}

void StageMetrics::inc_degradation(const std::string& stage) {
    degradation_family_.Add({{"stage", stage}}).Increment();
}

void StageMetrics::record_candidates(const std::string& stage, double count) {
    auto& histogram = candidates_family_.Add(
        {{"stage", stage}},
        prometheus::Histogram::BucketBoundaries{
            10, 50, 100, 500, 1000, 2000, 5000});
    histogram.Observe(count);
}

void StageMetrics::inc_cache_hit(const std::string& level) {
    cache_hit_family_.Add({{"level", level}}).Increment();
}

void StageMetrics::inc_cache_miss(const std::string& level) {
    cache_miss_family_.Add({{"level", level}}).Increment();
}

}  // namespace search
