// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Anchor Coverage Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

struct FleetAnchorBucket {
  std::string anchor_id;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct FleetAnchorCoverage {
  std::size_t total_profiles = 0;
  std::size_t profiles_with_valid_anchor = 0;
  std::size_t profiles_with_missing_anchor = 0;
  std::size_t unique_anchors_used = 0;
  std::size_t catalog_anchor_count = 0;
  double valid_coverage_pct = 0.0;
  std::vector<FleetAnchorBucket> top_anchors;
};

FleetAnchorCoverage BuildFleetAnchorCoverage(
    const ProfileStore& store, const std::vector<AnchorSummary>& anchors);

std::string FleetAnchorCoverageToJson(const FleetAnchorCoverage& coverage);

}  // namespace prismd
