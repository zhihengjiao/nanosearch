#include "reranker/dedup.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace search {

namespace {

float text_similarity(const std::string& a, const std::string& b) {
    if (a.empty() || b.empty()) return 0.0f;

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

std::vector<DocResult> Deduplicator::dedup(
    const std::vector<DocResult>& candidates) const {
    std::vector<DocResult> kept;
    kept.reserve(candidates.size());

    for (const auto& doc : candidates) {
        bool is_dup = false;
        for (const auto& kept_doc : kept) {
            if (text_similarity(doc.text, kept_doc.text) > threshold_) {
                is_dup = true;
                break;
            }
        }
        if (!is_dup) {
            kept.push_back(doc);
        }
    }

    return kept;
}

}  // namespace search
