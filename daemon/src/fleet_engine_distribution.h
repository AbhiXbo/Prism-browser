// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Engine Distribution

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct EngineDistributionBucket {
  std::string engine;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct FleetEngineDistribution {
  std::size_t total_profiles = 0;
  std::size_t unique_engines = 0;
  std::size_t chromium_count = 0;
  std::size_t gecko_count = 0;
  std::string dominant_engine;
  std::vector<EngineDistributionBucket> by_engine;
};

FleetEngineDistribution BuildFleetEngineDistribution(const ProfileStore& store);

std::string FleetEngineDistributionToJson(const FleetEngineDistribution& dist);

}  // namespace prismd
