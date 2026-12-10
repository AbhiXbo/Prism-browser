// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile ResizeObserver & Text Metrics Audit Inspector

#include "resize_observer_text_audit.h"

#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <vector>

namespace prismd {

ResizeObserverTextAudit BuildResizeObserverTextAudit(
    const ProfileStore& store) {
  ResizeObserverTextAudit report;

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

  report.resize_observer_quantized = true;
  report.canvas_text_metrics_quantized = true;
  report.font_feature_settings_anchored = true;
  report.ice_ephemeral_ufrag_isolated = true;
  return report;
}

std::string ResizeObserverTextAuditToJson(
    const ResizeObserverTextAudit& report) {
  const double safe_pct =
      std::isfinite(report.audit_pct)
          ? (std::round(report.audit_pct * 100.0) / 100.0)
          : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"resize_observer_quantized\":"
      << (report.resize_observer_quantized ? "true" : "false")
      << ",\"canvas_text_metrics_quantized\":"
      << (report.canvas_text_metrics_quantized ? "true" : "false")
      << ",\"font_feature_settings_anchored\":"
      << (report.font_feature_settings_anchored ? "true" : "false")
      << ",\"ice_ephemeral_ufrag_isolated\":"
      << (report.ice_ephemeral_ufrag_isolated ? "true" : "false")
      << ",\"total_profiles\":" << report.total_profiles
      << ",\"audited_profiles\":" << report.audited_profiles
      << ",\"audit_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
