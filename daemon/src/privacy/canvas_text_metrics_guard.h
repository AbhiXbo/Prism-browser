// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Canvas Text Metrics Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct CanvasTextMetricsGuardReport {
  bool subpixel_quarter_px_quantized = true;
  bool font_bounding_box_clamped = true;
  bool non_finite_metrics_rejected = true;
  bool bundled_font_metrics_coherent = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

CanvasTextMetricsGuardReport BuildCanvasTextMetricsGuard(
    const ProfileStore& store);

std::string CanvasTextMetricsGuardToJson(
    const CanvasTextMetricsGuardReport& report);

}  // namespace prismd
