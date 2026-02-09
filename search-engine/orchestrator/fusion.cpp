#include "orchestrator/fusion.h"

#include <algorithm>

namespace search {

std::vector<DocResult> RRFFusion::fuse(
    const std::vector<std::vector<DocResult>>& ranked_lists) const {

    // Accumulate RRF scores per doc_id
    std::unordered_map<std::string, float> rrf_scores;
    std::unordered_map<std::string, std::string> doc_texts;

    for (const auto& ranked_list : ranked_lists) {
        for (size_t rank = 0; rank < ranked_list.size(); ++rank) {
            const auto& doc = ranked_list[rank];
            rrf_scores[doc.doc_id] += 1.0f / (k_ + static_cast<float>(rank + 1));
            if (doc_texts.find(doc.doc_id) == doc_texts.end()) {
                doc_texts[doc.doc_id] = doc.text;
            }
        }
    }

    // Build result vector
    std::vector<DocResult> results;
    results.reserve(rrf_scores.size());
    for (auto& [doc_id, score] : rrf_scores) {
        results.push_back({doc_id, score, doc_texts[doc_id]});
    }

    // Sort by RRF score descending
    std::sort(results.begin(), results.end(),
              [](const DocResult& a, const DocResult& b) {
                  return a.score > b.score;
              });

    return results;
}

}  // namespace search
