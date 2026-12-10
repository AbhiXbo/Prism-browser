// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Clone Planner

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

struct CloneSlotPlan {
  std::size_t index = 0;
  std::string suggested_name;
  std::string recommended_anchor_id;
  std::string engine_flavor;
};

struct ProfileClonePlan {
  std::string source_profile_id;
  std::string source_name;
  std::string source_anchor_id;
  std::string source_os_family;
  std::size_t requested_count = 0;
  std::size_t clamped_count = 0;
  std::vector<CloneSlotPlan> slots;
  std::vector<std::string> warnings;
};

// Builds a deterministic clone plan. Guards against empty profile stores,
// missing/empty profile IDs, and ASCII control bytes (< 0x20 or 0x7F).
ProfileClonePlan BuildProfileClonePlan(
    const ProfileRecord& source,
    const std::vector<ProfileRecord>& existing_profiles,
    const std::vector<AnchorSummary>& anchors,
    std::size_t count = 3);

// Serializes a ProfileClonePlan to canonical JSON, escaping quotes,
// backslashes, and ASCII control bytes (< 0x20 or 0x7F).
std::string ProfileClonePlanToJson(const ProfileClonePlan& plan);

}  // namespace prismd
