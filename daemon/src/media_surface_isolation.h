// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Media & Device Surface Isolation Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct MediaSurfaceIsolation {
  bool audio_sinkid_isolated = true;
  bool battery_vibration_suppressed = true;
  bool wake_lock_eyedropper_guarded = true;
  bool webrtc_rtp_order_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_profiles = 0;
  double isolation_coverage_pct = 100.0;
};

MediaSurfaceIsolation BuildMediaSurfaceIsolation(const ProfileStore& store);

std::string MediaSurfaceIsolationToJson(const MediaSurfaceIsolation& report);

}  // namespace prismd
