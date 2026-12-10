// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile CSS ScrollTimeline & Graphics Timing Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct ScrollTimelinePrivacyGuardReport {
  bool scroll_timeline_progress_coarsened = true;
  bool view_transition_ready_quantized = true;
  bool path2d_winding_rule_deterministic = true;
  bool webgl2_transform_feedback_capped = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

ScrollTimelinePrivacyGuardReport BuildScrollTimelinePrivacyGuard(
    const ProfileStore& store);

std::string ScrollTimelinePrivacyGuardToJson(
    const ScrollTimelinePrivacyGuardReport& report);

}  // namespace prismd
