// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 RFP & First-Party Isolation Status Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct RfpIsolationStatus {
  bool first_party_isolation_enforced = true;
  bool letterboxing_enabled = true;
  int letterbox_step_x = 200;
  int letterbox_step_y = 100;
  bool raf_timing_coarsened = true;
  bool cross_os_font_isolation = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_profiles = 0;
  double isolation_coverage_pct = 100.0;
};

RfpIsolationStatus BuildRfpIsolationStatus(const ProfileStore& store);

std::string RfpIsolationStatusToJson(const RfpIsolationStatus& status);

}  // namespace prismd
