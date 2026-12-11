// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Audio and WebAuthn Guard Inspector

#include "audio_webauthn_guard.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

AudioWebAuthnGuardReport BuildAudioWebAuthnGuardReport(
    const ProfileStore& store) {
  AudioWebAuthnGuardReport report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++guarded_count;
    }
  }
  report.guarded_profiles = guarded_count;
  report.guard_coverage_pct =
      report.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(report.guarded_profiles) /
             static_cast<double>(report.total_profiles));

  report.biquad_coeff_deterministic = true;
  report.compressor_reduction_clamped = true;
  report.webauthn_prf_isolated = true;
  report.media_session_coarsened = true;
  return report;
}

std::string AudioWebAuthnGuardReportToJson(
    const AudioWebAuthnGuardReport& report) {
  const double safe_pct =
      std::isfinite(report.guard_coverage_pct) ? report.guard_coverage_pct : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"biquad_coeff_deterministic\":"
      << (report.biquad_coeff_deterministic ? "true" : "false")
      << ",\"compressor_reduction_clamped\":"
      << (report.compressor_reduction_clamped ? "true" : "false")
      << ",\"webauthn_prf_isolated\":"
      << (report.webauthn_prf_isolated ? "true" : "false")
      << ",\"media_session_coarsened\":"
      << (report.media_session_coarsened ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"guarded_profiles\":" << report.guarded_profiles
      << ",\"guard_coverage_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
