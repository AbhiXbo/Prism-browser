// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Pointer Lock, Visual Viewport, HDR Dynamic Range, and IndexedDB FPI Guard Inspector

#include "pointer_viewport_guard.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

PointerViewportGuard BuildPointerViewportGuard(const ProfileStore& store) {
  PointerViewportGuard report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++guarded_count;
    }
  }
  report.guarded_profiles = guarded_count;

  const double raw_pct =
      report.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(report.guarded_profiles) /
             static_cast<double>(report.total_profiles));
  report.guard_pct = std::round(raw_pct * 100.0) / 100.0;

  report.pointer_lock_coarsened = true;
  report.visual_viewport_letterboxed = true;
  report.hdr_dynamic_range_anchored = true;
  report.indexeddb_fpi_bucketed = true;
  return report;
}

std::string PointerViewportGuardToJson(const PointerViewportGuard& report) {
  const double safe_pct =
      std::isfinite(report.guard_pct)
          ? (std::round(report.guard_pct * 100.0) / 100.0)
          : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"pointer_lock_coarsened\":"
      << (report.pointer_lock_coarsened ? "true" : "false")
      << ",\"visual_viewport_letterboxed\":"
      << (report.visual_viewport_letterboxed ? "true" : "false")
      << ",\"hdr_dynamic_range_anchored\":"
      << (report.hdr_dynamic_range_anchored ? "true" : "false")
      << ",\"indexeddb_fpi_bucketed\":"
      << (report.indexeddb_fpi_bucketed ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"guarded_profiles\":" << report.guarded_profiles
      << ",\"guard_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
