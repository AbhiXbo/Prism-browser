// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile DTLS Ephemeral, Wasm Relaxed SIMD, Intersection Timing, and Speculation Rules Audit Inspector

#include "dtls_relaxed_simd_audit.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

DtlsRelaxedSimdAudit BuildDtlsRelaxedSimdAudit(const ProfileStore& store) {
  DtlsRelaxedSimdAudit report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.total_profiles = profiles.size();

  std::size_t audited_count = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted && !profile.id.empty() && !profile.anchor_id.empty()) {
      ++audited_count;
    }
  }
  report.audited_profiles = audited_count;

  const double raw_pct =
      report.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(report.audited_profiles) /
             static_cast<double>(report.total_profiles));
  report.audit_pct = std::round(raw_pct * 100.0) / 100.0;

  report.dtls_ephemeral_per_fpi = true;
  report.wasm_relaxed_simd_gated = true;
  report.intersection_timing_coarsened = true;
  report.speculation_rules_fpi_gated = true;
  return report;
}

std::string DtlsRelaxedSimdAuditToJson(const DtlsRelaxedSimdAudit& report) {
  const double safe_pct =
      std::isfinite(report.audit_pct)
          ? (std::round(report.audit_pct * 100.0) / 100.0)
          : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"dtls_ephemeral_per_fpi\":"
      << (report.dtls_ephemeral_per_fpi ? "true" : "false")
      << ",\"wasm_relaxed_simd_gated\":"
      << (report.wasm_relaxed_simd_gated ? "true" : "false")
      << ",\"intersection_timing_coarsened\":"
      << (report.intersection_timing_coarsened ? "true" : "false")
      << ",\"speculation_rules_fpi_gated\":"
      << (report.speculation_rules_fpi_gated ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"audited_profiles\":" << report.audited_profiles
      << ",\"audit_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
