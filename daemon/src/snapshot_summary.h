// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Snapshot Summary & JSON Serialization

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct FleetSnapshotSummary {
  std::size_t total_active_profiles = 0;
  std::size_t profiles_with_snapshots = 0;
  std::size_t profiles_without_snapshots = 0;
  std::size_t total_snapshots = 0;
  std::size_t max_snapshots_per_profile = 0;
  std::string oldest_snapshot_at;
  std::string newest_snapshot_at;
  std::map<std::string, std::size_t> by_profile;
};

FleetSnapshotSummary SummarizeFleetSnapshots(const ProfileStore& store,
                                             const SnapshotStore& snapshots);

std::string SnapshotSummaryToJson(const FleetSnapshotSummary& summary);

}  // namespace prismd
