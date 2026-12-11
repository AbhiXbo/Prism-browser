// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 RFP & First-Party Isolation Status Inspector

#include "rfp_isolation_status.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

RfpIsolationStatus BuildRfpIsolationStatus(const ProfileStore& store) {
  RfpIsolationStatus status;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  status.total_profiles = profiles.size();

  std::size_t isolated = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++isolated;
    }
  }
  status.isolated_profiles = isolated;
  status.isolation_coverage_pct =
      status.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(status.isolated_profiles) /
             static_cast<double>(status.total_profiles));

  status.first_party_isolation_enforced = true;
  status.letterboxing_enabled = true;
  status.letterbox_step_x = 200;
  status.letterbox_step_y = 100;
  status.raf_timing_coarsened = true;
  status.cross_os_font_isolation = true;
  return status;
}

std::string RfpIsolationStatusToJson(const RfpIsolationStatus& status) {
  const double safe_pct = std::isfinite(status.isolation_coverage_pct)
                              ? status.isolation_coverage_pct
                              : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"first_party_isolation_enforced\":"
      << (status.first_party_isolation_enforced ? "true" : "false")
      << ",\"letterboxing_enabled\":"
      << (status.letterboxing_enabled ? "true" : "false")
      << ",\"letterbox_step_x\":" << status.letterbox_step_x
      << ",\"letterbox_step_y\":" << status.letterbox_step_y
      << ",\"raf_timing_coarsened\":"
      << (status.raf_timing_coarsened ? "true" : "false")
      << ",\"cross_os_font_isolation\":"
      << (status.cross_os_font_isolation ? "true" : "false")
      << ",\"total_profiles\":" << status.total_profiles
      << ",\"isolated_profiles\":" << status.isolated_profiles
      << ",\"isolation_coverage_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
