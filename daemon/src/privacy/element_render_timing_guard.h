// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Element Render Timing, Paint Timing, rAF Cadence &
// Event Timing Guard Inspector

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

inline constexpr double kElementRenderTimeQuantumMsMin = 0.1;
inline constexpr double kElementRenderTimeQuantumMsMax = 100.0;
inline constexpr double kElementRenderTimeQuantumMsDefault = 100.0;

struct ElementRenderTimingProfileAudit {
  std::string profile_id;
  std::string name;
  std::string os_family;
  bool anchored = false;
  bool element_render_time_coarsened = true;
  double element_render_time_quantum_ms = kElementRenderTimeQuantumMsDefault;
  bool paint_timing_subframe_coarsened = true;
  bool raf_cadence_bucketed = true;
  bool event_timing_duration_quantized = true;
  bool guarded = false;
};

struct ElementRenderTimingGuardReport {
  bool element_render_time_coarsened = true;
  double element_render_time_quantum_ms = kElementRenderTimeQuantumMsDefault;
  bool paint_timing_subframe_coarsened = true;
  bool raf_cadence_bucketed = true;
  bool event_timing_duration_quantized = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
  std::vector<ElementRenderTimingProfileAudit> profiles;

  std::string ToJson() const;
};

ElementRenderTimingGuardReport BuildElementRenderTimingGuard(
    const std::vector<ProfileRecord>& profiles);

std::string ElementRenderTimingGuardToJson(
    const ElementRenderTimingGuardReport& report);

}  // namespace prismd
