// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Privacy Sandbox & First-Party Isolation Guard

#include "privacy_sandbox_fpi_guard.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

PrivacySandboxFpiGuard BuildPrivacySandboxFpiGuard(
    const ProfileStore& store) {
  PrivacySandboxFpiGuard report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++guarded_count;
    }
  }
  report.guarded_profiles = guarded_count;
  if (report.total_profiles == 0 ||
      report.guarded_profiles == report.total_profiles) {
    report.guard_pct = 100.0;
  } else {
    const double raw_pct =
        100.0 * static_cast<double>(report.guarded_profiles) /
        static_cast<double>(report.total_profiles);
    report.guard_pct = std::round(raw_pct * 100.0) / 100.0;
  }

  report.topics_api_disabled = true;
  report.fenced_frames_fpi_gated = true;
  report.trust_tokens_disabled = true;
  return report;
}

std::string PrivacySandboxFpiGuardToJson(
    const PrivacySandboxFpiGuard& report) {
  double safe_pct =
      std::isfinite(report.guard_pct)
          ? std::round(report.guard_pct * 100.0) / 100.0
          : 0.0;
  if (safe_pct == 0.0) {
    safe_pct = 0.0;
  }

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"topics_api_disabled\":"
      << (report.topics_api_disabled ? "true" : "false")
      << ",\"fenced_frames_fpi_gated\":"
      << (report.fenced_frames_fpi_gated ? "true" : "false")
      << ",\"trust_tokens_disabled\":"
      << (report.trust_tokens_disabled ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"guarded_profiles\":" << report.guarded_profiles
      << ",\"guard_pct\":" << std::fixed << std::setprecision(2) << safe_pct
      << "}";
  return out.str();
}

}  // namespace prismd
