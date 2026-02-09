#pragma once

#include "orchestrator/fusion.h"
#include <vector>

namespace search {

/// Maximal Marginal Relevance (MMR) reranking.
/// MMR = lambda * relevance - (1-lambda) * max_similarity_to_selected
class MMRReranker {
public:
    explicit MMRReranker(float lambda = 0.7f) : lambda_(lambda) {}

    /// Rerank using MMR. Returns reordered subset.
    std::vector<DocResult> rerank(
        const std::vector<DocResult>& candidates, int top_k) const;

private:
    float lambda_;
};

}  // namespace search
