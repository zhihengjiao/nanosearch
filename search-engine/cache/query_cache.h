#pragma once

#include <chrono>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include <hiredis/hiredis.h>

namespace search {

/// Thread-safe LRU cache entry with TTL.
struct CacheEntry {
    std::string key;
    std::string value;
    std::chrono::steady_clock::time_point expires_at;
};

/// Two-level cache: L1 in-process LRU + L2 Redis.
class QueryCache {
public:
    QueryCache(size_t l1_capacity, int l1_ttl_seconds,
               int l2_ttl_seconds, const std::string& redis_addr);
    ~QueryCache();

    /// Get cached result. Returns nullopt on miss.
    std::optional<std::string> get(const std::string& key);

    /// Put result into both L1 and L2.
    void put(const std::string& key, const std::string& value);

    /// Cache stats.
    uint64_t l1_hits() const { return l1_hits_; }
    uint64_t l1_misses() const { return l1_misses_; }
    uint64_t l2_hits() const { return l2_hits_; }
    uint64_t l2_misses() const { return l2_misses_; }

private:
    // L1: in-process LRU
    std::optional<std::string> l1_get(const std::string& key);
    void l1_put(const std::string& key, const std::string& value);

    // L2: Redis
    std::optional<std::string> l2_get(const std::string& key);
    void l2_put(const std::string& key, const std::string& value);

    void connect_redis();

    size_t l1_capacity_;
    int l1_ttl_seconds_;
    int l2_ttl_seconds_;
    std::string redis_addr_;

    mutable std::mutex mu_;
    std::list<CacheEntry> lru_list_;
    std::unordered_map<std::string, std::list<CacheEntry>::iterator> lru_map_;

    redisContext* redis_ctx_ = nullptr;

    uint64_t l1_hits_ = 0;
    uint64_t l1_misses_ = 0;
    uint64_t l2_hits_ = 0;
    uint64_t l2_misses_ = 0;
};

}  // namespace search
