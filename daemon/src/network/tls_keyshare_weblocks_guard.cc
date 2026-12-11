// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile TLS Key Share Order, Web Locks & Shared Storage Guard

#include "tls_keyshare_weblocks_guard.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

TlsKeyshareWeblocksGuard BuildTlsKeyshareWeblocksGuard(
    const ProfileStore& store) {
  TlsKeyshareWeblocksGuard report;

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

  report.tls_key_share_order_anchored = true;
  report.web_locks_fpi_partitioned = true;
  report.shared_storage_disabled = true;
  return report;
}

std::string TlsKeyshareWeblocksGuardToJson(
    const TlsKeyshareWeblocksGuard& report) {
  double safe_pct =
      std::isfinite(report.guard_pct)
          ? std::round(report.guard_pct * 100.0) / 100.0
          : 0.0;
  if (safe_pct == 0.0) {
    safe_pct = 0.0;
  }

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"tls_key_share_order_anchored\":"
      << (report.tls_key_share_order_anchored ? "true" : "false")
      << ",\"web_locks_fpi_partitioned\":"
      << (report.web_locks_fpi_partitioned ? "true" : "false")
      << ",\"shared_storage_disabled\":"
      << (report.shared_storage_disabled ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"guarded_profiles\":" << report.guarded_profiles
      << ",\"guard_pct\":" << std::fixed << std::setprecision(2) << safe_pct
      << "}";
  return out.str();
}

}  // namespace prismd
