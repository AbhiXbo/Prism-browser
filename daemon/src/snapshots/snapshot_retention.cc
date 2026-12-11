// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Snapshot Retention Planner

#include "snapshot_retention.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace prismd {

RetentionPlan PlanSnapshotRetention(const SnapshotStore& store,
                                    const std::string& profile_id,
                                    std::size_t keep_latest) {
  RetentionPlan plan;
  plan.profile_id = profile_id;
  if (profile_id.empty()) {
    return plan;
  }

  const std::vector<SnapshotRecord> snapshots = store.ListSnapshots(profile_id);
  plan.total_snapshots = snapshots.size();

  const std::size_t clamped_keep = ClampSnapshotRetentionCount(keep_latest);
  plan.keep_count = std::min(plan.total_snapshots, clamped_keep);
  plan.prune_count = (plan.total_snapshots > plan.keep_count)
                         ? (plan.total_snapshots - plan.keep_count)
                         : 0u;

  const std::size_t prune_limit = std::min(plan.prune_count, snapshots.size());
  plan.prune_snapshot_ids.reserve(prune_limit);
  for (std::size_t i = 0; i < prune_limit; ++i) {
    plan.prune_snapshot_ids.push_back(snapshots[i].snapshot_id);
  }

  return plan;
}

}  // namespace prismd
