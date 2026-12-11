// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile Snapshot Age & Coverage Report

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct ProfileSnapshotAgeEntry {
  std::string profile_id;
  std::string name;
  std::size_t snapshot_count = 0;
  std::string latest_snapshot_id;
  std::string status;
};

struct SnapshotAgeReport {
  std::size_t total_profiles = 0;
  std::size_t profiles_with_snapshots = 0;
  std::size_t profiles_without_snapshots = 0;
  std::size_t total_snapshots = 0;
  double coverage_pct = 0.0;
  std::vector<ProfileSnapshotAgeEntry> profiles;
};

SnapshotAgeReport BuildSnapshotAgeReport(const ProfileStore& store,
                                         const SnapshotStore& snapshots);

std::string SnapshotAgeReportToJson(const SnapshotAgeReport& report);

}  // namespace prismd
