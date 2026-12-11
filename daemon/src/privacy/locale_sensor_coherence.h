// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Locale and Sensor Coherence Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct LocaleSensorCoherence {
  bool bcp47_timezone_coherent = true;
  bool desktop_touch_points_clamped = true;
  bool desktop_motion_sensors_blocked = true;
  bool media_device_labels_masked = true;
  std::size_t total_profiles = 0;
  std::size_t coherent_profiles = 0;
  double coherence_coverage_pct = 100.0;
};

LocaleSensorCoherence BuildLocaleSensorCoherence(const ProfileStore& store);

std::string LocaleSensorCoherenceToJson(const LocaleSensorCoherence& report);

}  // namespace prismd
