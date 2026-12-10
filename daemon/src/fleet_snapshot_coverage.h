// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Snapshot Coverage Summary

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct FleetSnapshotCoverage {
  std::size_t total_profiles = 0;
  std::size_t covered_profiles = 0;
  std::size_t uncovered_profiles = 0;
  std::size_t total_snapshots = 0;
  double avg_snapshots_per_profile = 0.0;
  double coverage_pct = 0.0;
  std::vector<std::string> uncovered_profile_ids;
};

FleetSnapshotCoverage BuildFleetSnapshotCoverage(
    const ProfileStore& store,
    const SnapshotStore& snapshots);

std::string FleetSnapshotCoverageToJson(const FleetSnapshotCoverage& cov);

}  // namespace prismd
