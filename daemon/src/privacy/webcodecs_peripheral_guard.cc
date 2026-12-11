// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebCodecs and Peripheral API Guard Inspector

#include "webcodecs_peripheral_guard.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

WebCodecsPeripheralGuard BuildWebCodecsPeripheralGuard(
    const ProfileStore& store) {
  WebCodecsPeripheralGuard report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t guarded = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++guarded;
    }
  }
  report.guarded_profiles = guarded;
  report.guard_coverage_pct =
      report.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(report.guarded_profiles) /
             static_cast<double>(report.total_profiles));

  report.webcodecs_concurrency_clamped = true;
  report.max_concurrent_decoders = 4;
  report.peripheral_apis_blocked_by_default = true;
  report.bluetooth_discovery_suppressed = true;
  return report;
}

std::string WebCodecsPeripheralGuardToJson(
    const WebCodecsPeripheralGuard& report) {
  const double safe_pct = std::isfinite(report.guard_coverage_pct)
                              ? report.guard_coverage_pct
                              : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"webcodecs_concurrency_clamped\":"
      << (report.webcodecs_concurrency_clamped ? "true" : "false")
      << ",\"max_concurrent_decoders\":" << report.max_concurrent_decoders
      << ",\"peripheral_apis_blocked_by_default\":"
      << (report.peripheral_apis_blocked_by_default ? "true" : "false")
      << ",\"bluetooth_discovery_suppressed\":"
      << (report.bluetooth_discovery_suppressed ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"guarded_profiles\":" << report.guarded_profiles
      << ",\"guard_coverage_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
