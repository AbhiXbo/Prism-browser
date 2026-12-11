// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile CSS Media, Font Synthesis & SVG CTM Guard

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct CssMediaFontSynthesisGuard {
  bool prefers_reduced_motion_anchored = true;
  bool font_synthesis_clamped = true;
  bool svg_ctm_quantized = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

CssMediaFontSynthesisGuard BuildCssMediaFontSynthesisGuard(
    const ProfileStore& store);

std::string CssMediaFontSynthesisGuardToJson(
    const CssMediaFontSynthesisGuard& report);

}  // namespace prismd
