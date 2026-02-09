#pragma once

#include <chrono>
#include <mutex>

namespace search {

/// Token bucket rate limiter.
class RateLimiter {
public:
    /// @param qps Maximum queries per second.
    /// @param burst Maximum burst size.
    RateLimiter(double qps, int burst);

    /// Try to consume one token. Returns true if allowed.
    bool allow();

private:
    void refill();

    double qps_;
    int burst_;
    double tokens_;
    std::chrono::steady_clock::time_point last_refill_;
    std::mutex mu_;
};

}  // namespace search
