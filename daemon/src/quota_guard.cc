// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile & Snapshot Quota Guard

#include "quota_guard.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace prismd {

std::size_t ClampSignedQuotaLimit(std::int64_t limit,
                                  std::size_t fallback_if_negative) noexcept {
  if (limit < 0) {
    return fallback_if_negative;
  }
  const std::uint64_t unsigned_limit = static_cast<std::uint64_t>(limit);
  constexpr std::uint64_t kMaxSizeT =
      static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max());
  if (unsigned_limit > kMaxSizeT) {
    return std::numeric_limits<std::size_t>::max();
  }
  return static_cast<std::size_t>(unsigned_limit);
}

double SanitizeUtilizationPct(double pct) noexcept {
  if (std::isnan(pct) || pct <= 0.0) {
    return 0.0;
  }
  if (!std::isfinite(pct)) {
    return 100.0;
  }
  return pct;
}

double ComputeQuotaUtilizationPct(std::size_t count, std::size_t limit) noexcept {
  if (count == 0) {
    return 0.0;
  }
  if (limit == 0 || count == limit) {
    return 100.0;
  }
  const long double ratio =
      static_cast<long double>(count) / static_cast<long double>(limit);
  const long double scaled = ratio * 100.0L;
  if (!std::isfinite(scaled) || scaled <= 0.0L) {
    return (scaled > 0.0L) ? 100.0 : 0.0;
  }
  return SanitizeUtilizationPct(static_cast<double>(scaled));
}

std::size_t ComputeQuotaHeadroom(std::size_t count, std::size_t limit) noexcept {
  return (count >= limit) ? 0U : (limit - count);
}

bool HasQuotaHeadroom(std::size_t count,
                      std::size_t additional,
                      std::size_t limit) noexcept {
  if (count > limit) {
    return false;
  }
  return additional <= (limit - count);
}

QuotaStatus CheckFleetQuota(const ProfileStore& profiles,
                            const SnapshotStore& snapshots,
                            std::size_t max_profiles,
                            std::size_t max_snapshots) {
  QuotaStatus status;
  status.max_profiles = max_profiles;
  status.max_snapshots = max_snapshots;

  const std::vector<ProfileRecord> all_profiles = profiles.ListProfiles();
  status.profile_count = all_profiles.size();

  if (all_profiles.empty()) {
    status.snapshot_count = 0;
  } else {
    constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    std::size_t snapshot_total = 0;
    for (const auto& profile : all_profiles) {
      if (profile.id.empty()) {
        continue;
      }
      const std::size_t count = snapshots.ListSnapshots(profile.id).size();
      if (count > kMaxSize - snapshot_total) {
        snapshot_total = kMaxSize;
        break;
      }
      snapshot_total += count;
    }
    status.snapshot_count = snapshot_total;
  }

  status.within_quota = HasQuotaHeadroom(status.profile_count, 0, max_profiles) &&
                        HasQuotaHeadroom(status.snapshot_count, 0, max_snapshots);
  status.profile_utilization_pct =
      ComputeQuotaUtilizationPct(status.profile_count, max_profiles);
  status.snapshot_utilization_pct =
      ComputeQuotaUtilizationPct(status.snapshot_count, max_snapshots);
  return status;
}

}  // namespace prismd
