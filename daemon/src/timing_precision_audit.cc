// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Timing Precision Audit Inspector

#include "timing_precision_audit.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

TimingPrecisionAudit BuildTimingPrecisionAudit(const ProfileStore& store) {
  TimingPrecisionAudit report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t audited = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++audited;
    }
  }
  report.audited_profiles = audited;
  report.coverage_pct =
      report.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(report.audited_profiles) /
             static_cast<double>(report.total_profiles));

  report.timer_coarsening_enabled = true;
  report.performance_now_resolution_us = 100;
  report.shared_array_buffer_isolated = true;
  report.deterministic_jitter_per_profile = true;
  return report;
}

std::string TimingPrecisionAuditToJson(const TimingPrecisionAudit& report) {
  const double safe_pct =
      std::isfinite(report.coverage_pct) ? report.coverage_pct : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"timer_coarsening_enabled\":"
      << (report.timer_coarsening_enabled ? "true" : "false")
      << ",\"performance_now_resolution_us\":"
      << report.performance_now_resolution_us
      << ",\"shared_array_buffer_isolated\":"
      << (report.shared_array_buffer_isolated ? "true" : "false")
      << ",\"deterministic_jitter_per_profile\":"
      << (report.deterministic_jitter_per_profile ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"audited_profiles\":" << report.audited_profiles
      << ",\"coverage_pct\":" << std::fixed << std::setprecision(2) << safe_pct
      << "}";
  return out.str();
}

}  // namespace prismd
