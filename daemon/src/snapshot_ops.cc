// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Snapshot Store Query Operations

#include "snapshot_ops.h"

#include <utility>
#include <vector>

namespace prismd {

std::optional<SnapshotRecord> FindSnapshotById(const SnapshotStore& store,
                                               const std::string& profile_id,
                                               const std::string& snapshot_id) {
  if (profile_id.empty() || snapshot_id.empty()) {
    return std::nullopt;
  }

  std::vector<SnapshotRecord> snapshots = store.ListSnapshots(profile_id);
  for (auto& record : snapshots) {
    if (record.snapshot_id == snapshot_id) {
      return std::move(record);
    }
  }
  return std::nullopt;
}

std::size_t CountTotalSnapshots(const SnapshotStore& store,
                                const ProfileStore& profiles) {
  std::size_t total = 0;
  const std::vector<ProfileRecord> all_profiles = profiles.ListProfiles();
  for (const auto& profile : all_profiles) {
    total += store.ListSnapshots(profile.id).size();
  }
  return total;
}

}  // namespace prismd
