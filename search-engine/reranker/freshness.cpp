#include "reranker/freshness.h"

#include <algorithm>

namespace search {

std::vector<DocResult> FreshnessBooster::boost(
    const std::vector<DocResult>& candidates) const {
    std::vector<DocResult> results = candidates;

    // In a real system, each document would have a publish timestamp.
    // We would check: if (now - publish_time) < boost_days, apply boost.
    // For MS MARCO dataset, we skip actual timestamp checking and demonstrate
    // the mechanism.
    //
    // Example production logic:
    // auto now = std::chrono::system_clock::now();
    // auto threshold = now - std::chrono::hours(boost_days_ * 24);
    // if (doc.publish_time > threshold) doc.score *= boost_factor_;

    // Re-sort after potential boost
    std::sort(results.begin(), results.end(),
              [](const DocResult& a, const DocResult& b) {
                  return a.score > b.score;
              });

    return results;
}

}  // namespace search
