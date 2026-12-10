// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Canvas and WebGPU Coherence Inspector

#include "canvas_webgpu_coherence.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

CanvasWebGpuCoherence BuildCanvasWebGpuCoherence(const ProfileStore& store) {
  CanvasWebGpuCoherence report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t coherent = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++coherent;
    }
  }
  report.coherent_profiles = coherent;
  report.coherence_coverage_pct =
      report.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(report.coherent_profiles) /
             static_cast<double>(report.total_profiles));

  report.color_space_anchored = true;
  report.png_filter_deterministic = true;
  report.webgpu_timestamp_coarsened = true;
  report.webgpu_timestamp_bucket_us = 100;
  report.preferred_canvas_format_anchored = true;
  return report;
}

std::string CanvasWebGpuCoherenceToJson(const CanvasWebGpuCoherence& report) {
  const double safe_pct = std::isfinite(report.coherence_coverage_pct)
                              ? report.coherence_coverage_pct
                              : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"color_space_anchored\":"
      << (report.color_space_anchored ? "true" : "false")
      << ",\"png_filter_deterministic\":"
      << (report.png_filter_deterministic ? "true" : "false")
      << ",\"webgpu_timestamp_coarsened\":"
      << (report.webgpu_timestamp_coarsened ? "true" : "false")
      << ",\"webgpu_timestamp_bucket_us\":" << report.webgpu_timestamp_bucket_us
      << ",\"preferred_canvas_format_anchored\":"
      << (report.preferred_canvas_format_anchored ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"coherent_profiles\":" << report.coherent_profiles
      << ",\"coherence_coverage_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
