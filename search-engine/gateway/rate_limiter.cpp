#include "gateway/rate_limiter.h"

#include <algorithm>

namespace search {

RateLimiter::RateLimiter(double qps, int burst)
    : qps_(qps),
      burst_(burst),
      tokens_(static_cast<double>(burst)),
      last_refill_(std::chrono::steady_clock::now()) {}

bool RateLimiter::allow() {
    std::lock_guard<std::mutex> lock(mu_);
    refill();
    if (tokens_ >= 1.0) {
        tokens_ -= 1.0;
        return true;
    }
    return false;
}

void RateLimiter::refill() {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration<double>(now - last_refill_).count();
    tokens_ = std::min(static_cast<double>(burst_), tokens_ + elapsed * qps_);
    last_refill_ = now;
}

}  // namespace search
