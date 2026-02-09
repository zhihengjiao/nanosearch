#include "circuit_breaker/circuit_breaker.h"

#include <spdlog/spdlog.h>

namespace search {

CircuitBreaker::CircuitBreaker(const std::string& name, int fail_threshold,
                               int recover_timeout_seconds)
    : name_(name),
      fail_threshold_(fail_threshold),
      recover_timeout_(recover_timeout_seconds) {}

bool CircuitBreaker::allow_request() {
    std::lock_guard<std::mutex> lock(mu_);
    switch (state_) {
        case CircuitState::Closed:
            return true;
        case CircuitState::Open: {
            auto elapsed = std::chrono::steady_clock::now() - last_failure_time_;
            if (elapsed >= recover_timeout_) {
                transition_to(CircuitState::HalfOpen);
                return true;  // Allow one test request
            }
            return false;
        }
        case CircuitState::HalfOpen:
            return true;  // Allow test requests
    }
    return false;
}

void CircuitBreaker::record_success() {
    std::lock_guard<std::mutex> lock(mu_);
    consecutive_failures_ = 0;
    if (state_ == CircuitState::HalfOpen) {
        transition_to(CircuitState::Closed);
    }
}

void CircuitBreaker::record_failure() {
    std::lock_guard<std::mutex> lock(mu_);
    consecutive_failures_++;
    last_failure_time_ = std::chrono::steady_clock::now();

    if (consecutive_failures_ >= fail_threshold_) {
        transition_to(CircuitState::Open);
    }
}

CircuitState CircuitBreaker::state() const {
    std::lock_guard<std::mutex> lock(mu_);
    return state_;
}

void CircuitBreaker::transition_to(CircuitState new_state) {
    if (state_ != new_state) {
        spdlog::info("CircuitBreaker [{}]: {} -> {}", name_,
                     static_cast<int>(state_), static_cast<int>(new_state));
        state_ = new_state;
    }
}

}  // namespace search
