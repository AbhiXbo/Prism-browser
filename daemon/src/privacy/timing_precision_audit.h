// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Timing Precision Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct TimingPrecisionAudit {
  bool timer_coarsening_enabled = true;
  int performance_now_resolution_us = 100;
  bool shared_array_buffer_isolated = true;
  bool deterministic_jitter_per_profile = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double coverage_pct = 100.0;
};

TimingPrecisionAudit BuildTimingPrecisionAudit(const ProfileStore& store);

std::string TimingPrecisionAuditToJson(const TimingPrecisionAudit& report);

}  // namespace prismd
