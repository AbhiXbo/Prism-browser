// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "rate_limiter.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iterator>
#include <limits>
#include <string_view>
#include <utility>

namespace prismd {

namespace {

constexpr std::size_t kKeyHashHexLength = 32;  // 128-bit dual hash hex digest
static_assert(LoopbackRateLimiter::kMaxBucketKeyBytes > kKeyHashHexLength + 1,
              "kMaxBucketKeyBytes must exceed hash suffix length plus delimiter");
// Largest IEEE-754 double strictly less than 2^63 (avoids UB on int64_t cast).
constexpr double kMaxSafeDoubleInt64 = 9223372036854774784.0;

std::size_t ClampMaxPerWindow(std::size_t max_per_window) noexcept {
  if (max_per_window == 0) {
    return 1;
  }
  return std::min(max_per_window, LoopbackRateLimiter::kMaxRequestsPerWindow);
}

int64_t ClampWindowMs(int64_t window_ms) noexcept {
  if (window_ms <= 0) {
    return 1;
  }
  return std::min(window_ms, LoopbackRateLimiter::kMaxWindowMs);
}

bool IsTimestampExpired(int64_t timestamp_ms,
                        int64_t now_ms,
                        int64_t window_ms) noexcept {
  if (window_ms <= 0) {
    return true;
  }
  if (now_ms < timestamp_ms) {
    // Guard against negative elapsed time (clock regression / out-of-order now_ms).
    return false;
  }
  // Unsigned subtraction in two's complement avoids signed int64_t overflow UB.
  const uint64_t elapsed_ms =
      static_cast<uint64_t>(now_ms) - static_cast<uint64_t>(timestamp_ms);
  return elapsed_ms >= static_cast<uint64_t>(window_ms);
}

uint64_t Fnv1a64Seeded(std::string_view data,
                       uint64_t offset_basis,
                       uint64_t prime) noexcept {
  uint64_t hash = offset_basis;
  for (char c : data) {
    hash ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
    hash *= prime;
  }
  return hash;
}

std::string HexEncodeUint64(uint64_t value) {
  static constexpr std::array<char, 16> kHexDigits = {
      '0', '1', '2', '3', '4', '5', '6', '7',
      '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
  std::string out(16, '0');
  for (std::size_t i = 0; i < 16; ++i) {
    const unsigned shift = static_cast<unsigned>((15 - i) * 4);
    out[i] = kHexDigits[(value >> shift) & 0x0FULL];
  }
  return out;
}

std::string NormalizeBucketKey(const std::string& bucket_key) {
  bool has_visible_char = false;
  for (char c : bucket_key) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc > 0x20U && uc != 0x7FU) {
      has_visible_char = true;
      break;
    }
  }
  if (!has_visible_char) {
    return std::string(LoopbackRateLimiter::kFallbackBucketKey);
  }
  if (bucket_key.size() <= LoopbackRateLimiter::kMaxBucketKeyBytes) {
    return bucket_key;
  }

  // Bound stored key length to prevent per-key memory amplification while
  // preserving strong 128-bit collision resistance via two domain-separated
  // 64-bit hashes incorporating the full key bytes and length.
  constexpr std::size_t kPrefixLen =
      LoopbackRateLimiter::kMaxBucketKeyBytes - kKeyHashHexLength - 1;
  const uint64_t h1 = Fnv1a64Seeded(bucket_key, 14695981039346656037ULL,
                                    1099511628211ULL);
  const uint64_t h2 =
      Fnv1a64Seeded(bucket_key,
                    0x9e3779b97f4a7c15ULL ^
                        static_cast<uint64_t>(bucket_key.size()),
                    0x100000001b3ULL) ^
      (static_cast<uint64_t>(bucket_key.size()) * 0xbf58476d1ce4e5b9ULL);

  std::string bounded;
  bounded.reserve(LoopbackRateLimiter::kMaxBucketKeyBytes);
  bounded.append(bucket_key.data(), kPrefixLen);
  bounded.push_back('#');
  bounded.append(HexEncodeUint64(h1));
  bounded.append(HexEncodeUint64(h2));
  return bounded;
}

}  // namespace

LoopbackRateLimiter::LoopbackRateLimiter(std::size_t max_per_window,
                                         int64_t window_ms)
    : max_per_window_(ClampMaxPerWindow(max_per_window)),
      window_ms_(ClampWindowMs(window_ms)) {}

int64_t LoopbackRateLimiter::SanitizeTimestampMs(double timestamp_ms) noexcept {
  if (!std::isfinite(timestamp_ms) || std::signbit(timestamp_ms) ||
      std::fpclassify(timestamp_ms) == FP_SUBNORMAL || timestamp_ms < 1.0) {
    return 0;
  }
  if (timestamp_ms >= kMaxSafeDoubleInt64) {
    return std::numeric_limits<int64_t>::max();
  }
  const int64_t truncated = static_cast<int64_t>(timestamp_ms);
  return (truncated > 0) ? truncated : 0;
}

std::size_t LoopbackRateLimiter::SanitizeTokenCount(double tokens) noexcept {
  if (std::isnan(tokens) || std::signbit(tokens) || tokens == 0.0) {
    return 0;
  }
  if (!std::isfinite(tokens) ||
      tokens >= static_cast<double>(kMaxRequestsPerWindow)) {
    return kMaxRequestsPerWindow;
  }
  if (std::fpclassify(tokens) == FP_SUBNORMAL || tokens < 1.0) {
    return 0;
  }
  const double floored = std::floor(tokens);
  if (!std::isfinite(floored) || floored < 1.0) {
    return 0;
  }
  if (floored >= static_cast<double>(kMaxRequestsPerWindow)) {
    return kMaxRequestsPerWindow;
  }
  return static_cast<std::size_t>(floored);
}

int64_t LoopbackRateLimiter::SteadyNowMs() noexcept {
  const int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now().time_since_epoch())
                         .count();
  return (ms > 0) ? ms : 1;
}

void LoopbackRateLimiter::PruneBucketEntriesLocked(BucketState& state,
                                                   int64_t now_ms) noexcept {
  while (!state.entries.empty() &&
         IsTimestampExpired(state.entries.front().timestamp_ms, now_ms,
                            window_ms_)) {
    const std::size_t expired = state.entries.front().count;
    state.total_count =
        (expired >= state.total_count) ? 0 : (state.total_count - expired);
    state.entries.pop_front();
  }
  if (state.entries.empty()) {
    state.total_count = 0;
  }
}

void LoopbackRateLimiter::PruneExpiredBucketsLocked(int64_t now_ms) {
  for (auto it = buckets_.begin(); it != buckets_.end();) {
    auto& state = it->second;
    PruneBucketEntriesLocked(state, now_ms);
    if (state.entries.empty() || state.total_count == 0) {
      it = buckets_.erase(it);
    } else {
      ++it;
    }
  }
}

void LoopbackRateLimiter::EvictStaleBucketLocked() {
  if (buckets_.empty()) {
    return;
  }

  // Deterministic strict total order independent of unordered_map hash buckets:
  // 1. Empty / zero-count buckets first
  // 2. Oldest last-activity timestamp
  // 3. Oldest monotonic access sequence (true LRU on same-millisecond ties)
  // 4. Oldest first-activity timestamp
  // 5. Lexicographically smallest key
  auto is_staler = [](const auto& cand, const auto& best) noexcept -> bool {
    const bool cand_empty =
        cand.second.entries.empty() || cand.second.total_count == 0;
    const bool best_empty =
        best.second.entries.empty() || best.second.total_count == 0;
    if (cand_empty != best_empty) {
      return cand_empty;
    }
    if (cand_empty && best_empty) {
      if (cand.second.last_access_seq != best.second.last_access_seq) {
        return cand.second.last_access_seq < best.second.last_access_seq;
      }
      return cand.first < best.first;
    }

    const int64_t cand_last = cand.second.entries.back().timestamp_ms;
    const int64_t best_last = best.second.entries.back().timestamp_ms;
    if (cand_last != best_last) {
      return cand_last < best_last;
    }
    if (cand.second.last_access_seq != best.second.last_access_seq) {
      return cand.second.last_access_seq < best.second.last_access_seq;
    }
    const int64_t cand_first = cand.second.entries.front().timestamp_ms;
    const int64_t best_first = best.second.entries.front().timestamp_ms;
    if (cand_first != best_first) {
      return cand_first < best_first;
    }
    return cand.first < best.first;
  };

  auto stalest_it = buckets_.begin();
  for (auto it = std::next(buckets_.begin()); it != buckets_.end(); ++it) {
    if (is_staler(*it, *stalest_it)) {
      stalest_it = it;
    }
  }
  buckets_.erase(stalest_it);
}

bool LoopbackRateLimiter::AllowTokensLocked(const std::string& normalized_key,
                                            std::size_t cost,
                                            int64_t effective_now_ms) {
  if (cost == 0) {
    return true;
  }
  if (cost > max_per_window_) {
    return false;
  }

  auto it = buckets_.find(normalized_key);
  if (it != buckets_.end()) {
    auto& state = it->second;
    PruneBucketEntriesLocked(state, effective_now_ms);
    if (state.total_count > max_per_window_ - cost) {
      if (state.entries.empty() || state.total_count == 0) {
        buckets_.erase(it);
      }
      return false;
    }
    const int64_t recorded_now_ms =
        (!state.entries.empty() &&
         effective_now_ms < state.entries.back().timestamp_ms)
            ? state.entries.back().timestamp_ms
            : effective_now_ms;
    if (!state.entries.empty() &&
        state.entries.back().timestamp_ms == recorded_now_ms) {
      state.entries.back().count += cost;
    } else {
      state.entries.push_back(BucketEntry{recorded_now_ms, cost});
    }
    state.total_count += cost;
    if (access_seq_ < std::numeric_limits<uint64_t>::max()) {
      ++access_seq_;
    }
    state.last_access_seq = access_seq_;
    return true;
  }

  if (buckets_.size() >= kMaxTrackedClients) {
    PruneExpiredBucketsLocked(effective_now_ms);
    while (buckets_.size() >= kMaxTrackedClients) {
      EvictStaleBucketLocked();
    }
  }

  // Construct BucketState before inserting so an allocation failure cannot
  // leave an empty ghost bucket in buckets_.
  BucketState new_state;
  new_state.entries.push_back(BucketEntry{effective_now_ms, cost});
  new_state.total_count = cost;
  if (access_seq_ < std::numeric_limits<uint64_t>::max()) {
    ++access_seq_;
  }
  new_state.last_access_seq = access_seq_;
  buckets_.emplace(normalized_key, std::move(new_state));
  return true;
}

bool LoopbackRateLimiter::Allow(const std::string& bucket_key, int64_t now_ms) {
  return AllowTokens(bucket_key, 1, now_ms);
}

bool LoopbackRateLimiter::AllowAtTimestamp(const std::string& bucket_key,
                                           double now_ms) {
  return Allow(bucket_key, SanitizeTimestampMs(now_ms));
}

bool LoopbackRateLimiter::AllowTokens(const std::string& bucket_key,
                                      std::size_t cost,
                                      int64_t now_ms) {
  if (cost == 0) {
    return true;
  }
  if (cost > max_per_window_) {
    return false;
  }

  const std::string normalized_key = NormalizeBucketKey(bucket_key);

  std::lock_guard<std::mutex> lock(mu_);
  const int64_t effective_now_ms = (now_ms > 0) ? now_ms : SteadyNowMs();
  return AllowTokensLocked(normalized_key, cost, effective_now_ms);
}

void LoopbackRateLimiter::Reset() {
  std::lock_guard<std::mutex> lock(mu_);
  buckets_.clear();
  access_seq_ = 0;
}

std::size_t LoopbackRateLimiter::TrackedClientCount() const {
  std::lock_guard<std::mutex> lock(mu_);
  return buckets_.size();
}

}  // namespace prismd
