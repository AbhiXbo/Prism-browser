// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile CHIPS and Bounce Tracking Isolation Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct ChipsBounceIsolationReport {
  bool chips_partitioned_cookies_enforced = true;
  bool bounce_tracking_purge_enabled = true;
  bool storage_buckets_isolated = true;
  std::size_t total_profiles = 0;
  std::size_t protected_profiles = 0;
  double protection_coverage_pct = 100.0;
};

ChipsBounceIsolationReport BuildChipsBounceIsolationReport(
    const ProfileStore& store);

std::string ChipsBounceIsolationReportToJson(
    const ChipsBounceIsolationReport& report);

}  // namespace prismd
