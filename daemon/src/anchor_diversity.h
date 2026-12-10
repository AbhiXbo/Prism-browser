// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Diversity & Collision Analyzer

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

struct OverusedAnchor {
  std::string anchor_id;
  std::size_t profile_count = 0;
};

struct AnchorDiversityReport {
  std::size_t active_profiles = 0;
  std::size_t distinct_anchors_used = 0;
  std::size_t distinct_os_families_used = 0;
  std::size_t max_profiles_on_same_anchor = 0;
  double diversity_ratio = 1.0;
  bool collisions_detected = false;
  std::vector<OverusedAnchor> overused_anchors;
};

AnchorDiversityReport ComputeAnchorDiversity(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<AnchorSummary>& anchors);

std::string AnchorDiversityToJson(const AnchorDiversityReport& report);

}  // namespace prismd
