#pragma once

#include "orchestrator/fusion.h"
#include <vector>

namespace search {

/// Boost scores for recently published documents.
class FreshnessBooster {
public:
    FreshnessBooster(int boost_days = 7, float boost_factor = 1.2f)
        : boost_days_(boost_days), boost_factor_(boost_factor) {}

    /// Apply freshness boost to scores.
    /// Documents younger than boost_days get multiplied by boost_factor.
    /// Note: In this implementation, all docs are treated as "fresh" since
    /// MS MARCO doesn't include timestamps. In production, you'd parse
    /// a timestamp field from doc metadata.
    std::vector<DocResult> boost(const std::vector<DocResult>& candidates) const;

private:
    int boost_days_;
    float boost_factor_;
};

}  // namespace search
