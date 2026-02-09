#pragma once

#include <chrono>
#include <functional>
#include <mutex>
#include <string>

namespace search {

enum class CircuitState {
    Closed,    // Normal operation
    Open,      // Failing, reject calls
    HalfOpen   // Testing recovery
};

/// Per-downstream circuit breaker.
class CircuitBreaker {
public:
    CircuitBreaker(const std::string& name, int fail_threshold,
                   int recover_timeout_seconds);

    /// Execute a function through the circuit breaker.
    /// Returns true if the call was allowed and succeeded.
    /// On failure, records the failure and may trip the breaker.
    template <typename F>
    bool call(F&& fn);

    /// Record a success.
    void record_success();

    /// Record a failure.
    void record_failure();

    /// Check if calls are allowed.
    bool allow_request();

    CircuitState state() const;
    const std::string& name() const { return name_; }
    int consecutive_failures() const { return consecutive_failures_; }

private:
    void transition_to(CircuitState new_state);

    std::string name_;
    int fail_threshold_;
    std::chrono::seconds recover_timeout_;

    mutable std::mutex mu_;
    CircuitState state_ = CircuitState::Closed;
    int consecutive_failures_ = 0;
    std::chrono::steady_clock::time_point last_failure_time_;
};

// --- Template implementation ---

template <typename F>
bool CircuitBreaker::call(F&& fn) {
    if (!allow_request()) {
        return false;
    }
    try {
        fn();
        record_success();
        return true;
    } catch (...) {
        record_failure();
        return false;
    }
}

}  // namespace search
