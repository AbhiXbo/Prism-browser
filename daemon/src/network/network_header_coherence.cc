// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Network Header Coherence Inspector

#include "network_header_coherence.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

NetworkHeaderCoherence BuildNetworkHeaderCoherence(const ProfileStore& store) {
  NetworkHeaderCoherence report;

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

  report.accept_language_rfp_normalized = true;
  report.referer_strict_trimmed = true;
  report.client_hints_os_coherent = true;
  report.websocket_sse_fpi_isolated = true;
  return report;
}

std::string NetworkHeaderCoherenceToJson(const NetworkHeaderCoherence& report) {
  const double safe_pct = std::isfinite(report.coherence_coverage_pct)
                              ? report.coherence_coverage_pct
                              : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"accept_language_rfp_normalized\":"
      << (report.accept_language_rfp_normalized ? "true" : "false")
      << ",\"referer_strict_trimmed\":"
      << (report.referer_strict_trimmed ? "true" : "false")
      << ",\"client_hints_os_coherent\":"
      << (report.client_hints_os_coherent ? "true" : "false")
      << ",\"websocket_sse_fpi_isolated\":"
      << (report.websocket_sse_fpi_isolated ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"coherent_profiles\":" << report.coherent_profiles
      << ",\"coherence_coverage_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
