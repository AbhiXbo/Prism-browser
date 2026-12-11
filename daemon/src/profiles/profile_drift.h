// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Hardware Anchor Drift Analyzer

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

using HardwareAnchor = AnchorSummary;

struct DriftFinding {
  std::string profile_id;
  std::string profile_name;
  std::string severity;  // "error" | "warning"
  std::string code;      // "UNKNOWN_ANCHOR" | "OS_MISMATCH" | "DUPLICATE_HARDWARE_SEED"
  std::string detail;
};

struct ProfileDriftReport {
  std::size_t total_profiles = 0;
  std::size_t clean_profiles = 0;
  std::size_t drifted_profiles = 0;
  std::size_t unknown_anchor_count = 0;
  std::size_t os_mismatch_count = 0;
  std::size_t duplicate_seed_count = 0;
  std::vector<DriftFinding> findings;
};

ProfileDriftReport AnalyzeProfileDrift(const std::vector<ProfileRecord>& profiles,
                                       const std::vector<HardwareAnchor>& anchors);

std::string ProfileDriftReportToJson(const ProfileDriftReport& report);

}  // namespace prismd
