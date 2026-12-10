// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Snapshot Comparison and JSON Diff Reporting Utilities

#pragma once

#include <string>
#include <vector>

#include "profile_snapshot.h"

namespace prismd {

struct SnapshotFieldChange {
  std::string field;
  std::string before_value;
  std::string after_value;
};

struct SnapshotDiffReport {
  std::string profile_id;
  std::string snapshot_a_id;
  std::string snapshot_b_id;
  bool identical = true;
  std::vector<std::string> changed_fields;
  std::vector<SnapshotFieldChange> changes;
};

[[nodiscard]] SnapshotDiffReport CompareSnapshots(const SnapshotRecord& a,
                                                  const SnapshotRecord& b);

[[nodiscard]] std::string SnapshotDiffToJson(const SnapshotDiffReport& report);

}  // namespace prismd
