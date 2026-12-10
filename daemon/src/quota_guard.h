// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile & Snapshot Quota Guard

#pragma once

#include <cstddef>
#include <cstdint>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct QuotaStatus {
  bool within_quota = true;
  std::size_t profile_count = 0;
  std::size_t max_profiles = 250;
  std::size_t snapshot_count = 0;
  std::size_t max_snapshots = 2500;
  double profile_utilization_pct = 0.0;
  double snapshot_utilization_pct = 0.0;
};

std::size_t ClampSignedQuotaLimit(std::int64_t limit,
                                  std::size_t fallback_if_negative = 0) noexcept;
double SanitizeUtilizationPct(double pct) noexcept;
double ComputeQuotaUtilizationPct(std::size_t count, std::size_t limit) noexcept;
std::size_t ComputeQuotaHeadroom(std::size_t count, std::size_t limit) noexcept;
bool HasQuotaHeadroom(std::size_t count,
                      std::size_t additional,
                      std::size_t limit) noexcept;

QuotaStatus CheckFleetQuota(const ProfileStore& profiles,
                            const SnapshotStore& snapshots,
                            std::size_t max_profiles = 250,
                            std::size_t max_snapshots = 2500);

}  // namespace prismd
