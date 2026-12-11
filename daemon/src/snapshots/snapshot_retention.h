// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Snapshot Retention Planner

#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "profile_snapshot.h"

namespace prismd {

inline constexpr std::size_t kMinSnapshotRetentionCount = 0;
inline constexpr std::size_t kMaxSnapshotRetentionCount = 1024;

constexpr std::size_t ClampSnapshotRetentionCount(
    std::size_t keep_latest) noexcept {
  return std::clamp<std::size_t>(keep_latest, kMinSnapshotRetentionCount,
                                 kMaxSnapshotRetentionCount);
}

struct RetentionPlan {
  std::string profile_id;
  std::size_t total_snapshots = 0;
  std::size_t keep_count = 0;
  std::size_t prune_count = 0;
  std::vector<std::string> prune_snapshot_ids;
};

RetentionPlan PlanSnapshotRetention(const SnapshotStore& store,
                                    const std::string& profile_id,
                                    std::size_t keep_latest);

}  // namespace prismd
