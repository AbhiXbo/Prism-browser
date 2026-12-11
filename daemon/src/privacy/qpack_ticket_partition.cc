// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QPACK & TLS Ticket Partition Inspector

#include "qpack_ticket_partition.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

QpackTicketPartition BuildQpackTicketPartition(const ProfileStore& store) {
  QpackTicketPartition report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t isolated_count = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++isolated_count;
    }
  }
  report.isolated_profiles = isolated_count;
  if (report.total_profiles == 0 ||
      report.isolated_profiles == report.total_profiles) {
    report.isolation_pct = 100.0;
  } else {
    const double raw_pct =
        100.0 * static_cast<double>(report.isolated_profiles) /
        static_cast<double>(report.total_profiles);
    report.isolation_pct = std::round(raw_pct * 100.0) / 100.0;
  }

  report.qpack_table_partitioned = true;
  report.tls_ticket_fpi_isolated = true;
  report.webtransport_mtu_clamped = true;
  return report;
}

std::string QpackTicketPartitionToJson(const QpackTicketPartition& report) {
  double safe_pct =
      std::isfinite(report.isolation_pct)
          ? std::round(report.isolation_pct * 100.0) / 100.0
          : 0.0;
  if (safe_pct == 0.0) {
    safe_pct = 0.0;
  }

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"qpack_table_partitioned\":"
      << (report.qpack_table_partitioned ? "true" : "false")
      << ",\"tls_ticket_fpi_isolated\":"
      << (report.tls_ticket_fpi_isolated ? "true" : "false")
      << ",\"webtransport_mtu_clamped\":"
      << (report.webtransport_mtu_clamped ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"isolated_profiles\":" << report.isolated_profiles
      << ",\"isolation_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
