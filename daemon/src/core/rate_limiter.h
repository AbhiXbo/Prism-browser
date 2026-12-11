// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Loopback Sliding-Window Rate Limiter

#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

namespace prismd {

class LoopbackRateLimiter {
 public:
  static constexpr std::size_t kMaxTrackedClients = 4096;
  static constexpr std::size_t kMaxRequestsPerWindow = 1000000;
  static constexpr int64_t kMaxWindowMs = 86400000;
  static constexpr std::size_t kMaxBucketKeyBytes = 256;
  static constexpr const char* kFallbackBucketKey = "__default__";

  explicit LoopbackRateLimiter(std::size_t max_per_window = 200,
                               int64_t window_ms = 1000);

  LoopbackRateLimiter(const LoopbackRateLimiter&) = delete;
  LoopbackRateLimiter& operator=(const LoopbackRateLimiter&) = delete;
  LoopbackRateLimiter(LoopbackRateLimiter&&) = delete;
  LoopbackRateLimiter& operator=(LoopbackRateLimiter&&) = delete;

  bool Allow(const std::string& bucket_key, int64_t now_ms = 0);
  bool AllowAtTimestamp(const std::string& bucket_key, double now_ms);
  bool AllowTokens(const std::string& bucket_key,
                   std::size_t cost,
                   int64_t now_ms = 0);
  void Reset();

  static int64_t SanitizeTimestampMs(double timestamp_ms) noexcept;
  static std::size_t SanitizeTokenCount(double tokens) noexcept;

  std::size_t max_per_window() const noexcept { return max_per_window_; }
  int64_t window_ms() const noexcept { return window_ms_; }
  std::size_t TrackedClientCount() const;

 private:
  struct BucketEntry {
    int64_t timestamp_ms = 0;
    std::size_t count = 0;
  };

  struct BucketState {
    std::deque<BucketEntry> entries;
    std::size_t total_count = 0;
    uint64_t last_access_seq = 0;
  };

  static int64_t SteadyNowMs() noexcept;
  void PruneBucketEntriesLocked(BucketState& state, int64_t now_ms) noexcept;
  bool AllowTokensLocked(const std::string& normalized_key,
                         std::size_t cost,
                         int64_t effective_now_ms);
  void PruneExpiredBucketsLocked(int64_t now_ms);
  void EvictStaleBucketLocked();

  const std::size_t max_per_window_;
  const int64_t window_ms_;
  mutable std::mutex mu_;
  std::unordered_map<std::string, BucketState> buckets_;
  uint64_t access_seq_ = 0;
};

}  // namespace prismd
