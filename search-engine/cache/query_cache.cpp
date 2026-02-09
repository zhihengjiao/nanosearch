#include "cache/query_cache.h"

#include <spdlog/spdlog.h>

namespace search {

QueryCache::QueryCache(size_t l1_capacity, int l1_ttl_seconds,
                       int l2_ttl_seconds, const std::string& redis_addr)
    : l1_capacity_(l1_capacity),
      l1_ttl_seconds_(l1_ttl_seconds),
      l2_ttl_seconds_(l2_ttl_seconds),
      redis_addr_(redis_addr) {
    connect_redis();
}

QueryCache::~QueryCache() {
    if (redis_ctx_) {
        redisFree(redis_ctx_);
    }
}

void QueryCache::connect_redis() {
    // Parse host:port
    std::string host = "127.0.0.1";
    int port = 6379;
    auto colon = redis_addr_.find(':');
    if (colon != std::string::npos) {
        host = redis_addr_.substr(0, colon);
        port = std::stoi(redis_addr_.substr(colon + 1));
    }

    struct timeval timeout = {1, 0};  // 1 second
    redis_ctx_ = redisConnectWithTimeout(host.c_str(), port, timeout);
    if (redis_ctx_ == nullptr || redis_ctx_->err) {
        if (redis_ctx_) {
            spdlog::warn("Redis connection error: {}", redis_ctx_->errstr);
            redisFree(redis_ctx_);
            redis_ctx_ = nullptr;
        } else {
            spdlog::warn("Redis: cannot allocate context");
        }
    } else {
        spdlog::info("Connected to Redis at {}:{}", host, port);
    }
}

std::optional<std::string> QueryCache::get(const std::string& key) {
    // Try L1 first
    auto result = l1_get(key);
    if (result.has_value()) {
        return result;
    }

    // Try L2
    result = l2_get(key);
    if (result.has_value()) {
        // Write back to L1
        l1_put(key, result.value());
        return result;
    }

    return std::nullopt;
}

void QueryCache::put(const std::string& key, const std::string& value) {
    l1_put(key, value);
    l2_put(key, value);
}

// --- L1 LRU ---

std::optional<std::string> QueryCache::l1_get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = lru_map_.find(key);
    if (it == lru_map_.end()) {
        l1_misses_++;
        return std::nullopt;
    }

    auto& entry = *(it->second);
    if (std::chrono::steady_clock::now() > entry.expires_at) {
        // Expired
        lru_list_.erase(it->second);
        lru_map_.erase(it);
        l1_misses_++;
        return std::nullopt;
    }

    // Move to front (most recently used)
    lru_list_.splice(lru_list_.begin(), lru_list_, it->second);
    l1_hits_++;
    return entry.value;
}

void QueryCache::l1_put(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mu_);

    auto it = lru_map_.find(key);
    if (it != lru_map_.end()) {
        lru_list_.erase(it->second);
        lru_map_.erase(it);
    }

    auto expires = std::chrono::steady_clock::now() +
                   std::chrono::seconds(l1_ttl_seconds_);
    lru_list_.push_front({key, value, expires});
    lru_map_[key] = lru_list_.begin();

    // Evict if over capacity
    while (lru_map_.size() > l1_capacity_) {
        auto& back = lru_list_.back();
        lru_map_.erase(back.key);
        lru_list_.pop_back();
    }
}

// --- L2 Redis ---

std::optional<std::string> QueryCache::l2_get(const std::string& key) {
    if (!redis_ctx_) {
        l2_misses_++;
        return std::nullopt;
    }

    auto* reply = static_cast<redisReply*>(
        redisCommand(redis_ctx_, "GET %s", key.c_str()));
    if (!reply) {
        spdlog::warn("Redis GET failed, reconnecting...");
        redisFree(redis_ctx_);
        redis_ctx_ = nullptr;
        connect_redis();
        l2_misses_++;
        return std::nullopt;
    }

    std::optional<std::string> result;
    if (reply->type == REDIS_REPLY_STRING) {
        result = std::string(reply->str, reply->len);
        l2_hits_++;
    } else {
        l2_misses_++;
    }
    freeReplyObject(reply);
    return result;
}

void QueryCache::l2_put(const std::string& key, const std::string& value) {
    if (!redis_ctx_) return;

    auto* reply = static_cast<redisReply*>(
        redisCommand(redis_ctx_, "SETEX %s %d %b",
                     key.c_str(), l2_ttl_seconds_,
                     value.c_str(), value.size()));
    if (!reply) {
        spdlog::warn("Redis SETEX failed, reconnecting...");
        redisFree(redis_ctx_);
        redis_ctx_ = nullptr;
        connect_redis();
        return;
    }
    freeReplyObject(reply);
}

}  // namespace search
