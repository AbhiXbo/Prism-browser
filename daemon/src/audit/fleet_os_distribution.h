// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet OS Distribution Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

struct FleetOsBucket {
  std::string os_family;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct FleetOsDistribution {
  std::size_t total_profiles = 0;
  std::size_t resolved_profiles = 0;
  std::size_t unresolved_profiles = 0;
  std::size_t unique_os_families = 0;
  std::string dominant_os;
  std::vector<FleetOsBucket> by_os;
};

FleetOsDistribution BuildFleetOsDistribution(
    const ProfileStore& store, const std::vector<AnchorSummary>& anchors);

std::string FleetOsDistributionToJson(const FleetOsDistribution& dist);

}  // namespace prismd
