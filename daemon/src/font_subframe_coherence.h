// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Font and Subframe Coherence Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct FontSubframeCoherenceReport {
  bool os_bundled_fonts_enforced = true;
  int max_exposed_fonts = 64;
  bool subframe_commit_coarsened = true;
  bool offscreen_canvas_seeded = true;
  std::size_t total_profiles = 0;
  std::size_t coherent_profiles = 0;
  double coherence_pct = 100.0;
};

FontSubframeCoherenceReport BuildFontSubframeCoherenceReport(
    const ProfileStore& store);

std::string FontSubframeCoherenceReportToJson(
    const FontSubframeCoherenceReport& report);

}  // namespace prismd
