#pragma once

#include "orchestrator/fusion.h"
#include <vector>

namespace search {

/// Remove near-duplicate documents based on text similarity.
class Deduplicator {
public:
    explicit Deduplicator(float threshold = 0.95f) : threshold_(threshold) {}

    /// Remove docs whose similarity to any already-kept doc exceeds threshold.
    std::vector<DocResult> dedup(const std::vector<DocResult>& candidates) const;

private:
    float threshold_;
};

}  // namespace search
