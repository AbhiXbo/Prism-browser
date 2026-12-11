// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Tag Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"
#include "profile_tags.h"

namespace prismd {

struct FleetTagBucket {
  std::string tag;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct FleetTagSummary {
  std::size_t total_profiles = 0;
  std::size_t tagged_profiles = 0;
  std::size_t untagged_profiles = 0;
  std::size_t unique_tags = 0;
  double tag_coverage_pct = 0.0;
  std::vector<FleetTagBucket> top_tags;
};

FleetTagSummary BuildFleetTagSummary(const ProfileStore& store,
                                     const ProfileMetaStore& meta_store);

std::string FleetTagSummaryToJson(const FleetTagSummary& summary);

}  // namespace prismd
