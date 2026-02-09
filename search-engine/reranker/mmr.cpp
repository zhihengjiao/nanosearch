#include "reranker/mmr.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <vector>

namespace search {

namespace {

// Simple cosine-like similarity using score as a proxy.
// In production, we'd use actual embeddings. Here we use a heuristic
// based on text overlap (Jaccard-like on words).
float text_similarity(const std::string& a, const std::string& b) {
    if (a.empty() || b.empty()) return 0.0f;

    // Simple word-level Jaccard similarity
    auto tokenize = [](const std::string& text) {
        std::vector<std::string> tokens;
        std::string word;
        for (char c : text) {
            if (std::isalnum(c)) {
                word += std::tolower(c);
            } else if (!word.empty()) {
                tokens.push_back(word);
                word.clear();
            }
        }
        if (!word.empty()) tokens.push_back(word);
        return tokens;
    };

    auto tokens_a = tokenize(a);
    auto tokens_b = tokenize(b);

    std::sort(tokens_a.begin(), tokens_a.end());
    std::sort(tokens_b.begin(), tokens_b.end());

    std::vector<std::string> intersection;
    std::set_intersection(tokens_a.begin(), tokens_a.end(),
                          tokens_b.begin(), tokens_b.end(),
                          std::back_inserter(intersection));

    std::vector<std::string> union_set;
    std::set_union(tokens_a.begin(), tokens_a.end(),
                   tokens_b.begin(), tokens_b.end(),
                   std::back_inserter(union_set));

    if (union_set.empty()) return 0.0f;
    return static_cast<float>(intersection.size()) /
           static_cast<float>(union_set.size());
}

}  // namespace

std::vector<DocResult> MMRReranker::rerank(
    const std::vector<DocResult>& candidates, int top_k) const {
    if (candidates.empty()) return {};

    int n = std::min(top_k, static_cast<int>(candidates.size()));
    std::vector<DocResult> selected;
    selected.reserve(n);

    std::vector<bool> used(candidates.size(), false);

    // Normalize relevance scores to [0, 1]
    float max_score = candidates[0].score;
    float min_score = candidates.back().score;
    float score_range = max_score - min_score;
    if (score_range < 1e-6f) score_range = 1.0f;

    for (int i = 0; i < n; ++i) {
        float best_mmr = -std::numeric_limits<float>::max();
        int best_idx = -1;

        for (size_t j = 0; j < candidates.size(); ++j) {
            if (used[j]) continue;

            float relevance = (candidates[j].score - min_score) / score_range;

            // Max similarity to already selected docs
            float max_sim = 0.0f;
            for (const auto& sel : selected) {
                float sim = text_similarity(candidates[j].text, sel.text);
                max_sim = std::max(max_sim, sim);
            }

            float mmr = lambda_ * relevance - (1.0f - lambda_) * max_sim;
            if (mmr > best_mmr) {
                best_mmr = mmr;
                best_idx = static_cast<int>(j);
            }
        }

        if (best_idx < 0) break;
        used[best_idx] = true;
        selected.push_back(candidates[best_idx]);
    }

    return selected;
}

}  // namespace search
