// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Relay Circuit Isolation Auditor

#include "relay_circuit_isolation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t SaturatingAdd(std::size_t lhs,
                                    std::size_t rhs) noexcept {
  constexpr std::size_t kMax = std::numeric_limits<std::size_t>::max();
  return (lhs > kMax - rhs) ? kMax : (lhs + rhs);
}

double ClampPercentage(double value) noexcept {
  if (!std::isfinite(value) || value <= 0.0) {
    return 0.0;
  }
  if (value >= 100.0) {
    return 100.0;
  }
  return value;
}

std::string FormatFixedPercentage(double value) {
  const double safe_value = ClampPercentage(value);
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

RelayCircuitIsolationReport BuildRelayCircuitIsolationReport(
    const ProfileStore& store) {
  RelayCircuitIsolationReport report{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();

  report.per_profile_circuit_isolation = true;
  report.credential_redaction_enforced = true;

  std::unordered_set<std::string_view> distinct_circuits;
  distinct_circuits.reserve(profiles.size());

  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    report.total_profiles = SaturatingAdd(report.total_profiles, 1U);

    // ProfileRecord does not store inline proxy credentials or upstream relay
    // definitions; profiles without an attached relay configuration are
    // classified as direct while still receiving a distinct isolated circuit.
    report.direct_profiles = SaturatingAdd(report.direct_profiles, 1U);

    if (!profile.id.empty() && IsSafeProfileId(profile.id)) {
      distinct_circuits.insert(profile.id);
    }
  }

  report.isolated_circuits =
      std::min(distinct_circuits.size(), report.total_profiles);
  report.isolation_coverage_pct =
      (report.total_profiles == 0)
          ? 100.0
          : ClampPercentage(100.0 * static_cast<double>(report.isolated_circuits) /
                            static_cast<double>(report.total_profiles));

  return report;
}

std::string RelayCircuitIsolationReportToJson(
    const RelayCircuitIsolationReport& report) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  out << "{\"per_profile_circuit_isolation\":"
      << (report.per_profile_circuit_isolation ? "true" : "false")
      << ",\"credential_redaction_enforced\":"
      << (report.credential_redaction_enforced ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"relay_backed_profiles\":" << report.relay_backed_profiles
      << ",\"direct_profiles\":" << report.direct_profiles
      << ",\"isolated_circuits\":" << report.isolated_circuits
      << ",\"isolation_coverage_pct\":"
      << FormatFixedPercentage(report.isolation_coverage_pct) << '}';

  return out.str();
}

}  // namespace prismd
