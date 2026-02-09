#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace search {

struct DocResult {
    std::string doc_id;
    float score;
    std::string text;
};

/// Reciprocal Rank Fusion (RRF) to merge results from multiple recall sources.
class RRFFusion {
public:
    explicit RRFFusion(int k = 60) : k_(k) {}

    /// Merge multiple ranked lists using RRF.
    /// score(d) = sum( 1/(k + rank_i(d)) ) for each list i.
    std::vector<DocResult> fuse(
        const std::vector<std::vector<DocResult>>& ranked_lists) const;

private:
    int k_;
};

}  // namespace search
