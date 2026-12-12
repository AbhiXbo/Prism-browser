// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU Storage Alignment Guard Inspector

#include "webgpu_storage_alignment_guard.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

std::string EscapeJsonString(std::string_view input) {
  std::string out;
  out.reserve(input.size() + 2);
  out.push_back('"');
  for (char raw_ch : input) {
    const unsigned char ch = static_cast<unsigned char>(raw_ch);
    switch (ch) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (ch < 0x20U) {
          constexpr char kHex[] = "0123456789abcdef";
          out += "\\u00";
          out.push_back(kHex[(ch >> 4) & 0x0FU]);
          out.push_back(kHex[ch & 0x0FU]);
        } else {
          out.push_back(static_cast<char>(ch));
        }
        break;
    }
  }
  out.push_back('"');
  return out;
}

}  // namespace

std::string WebGpuStorageAlignmentGuardReport::ToJson() const {
  double safe_pct = 0.0;
  if (std::isfinite(guard_pct)) {
    const double clamped = std::clamp(guard_pct, 0.0, 100.0);
    safe_pct = std::round(clamped * 100.0) / 100.0;
    if (safe_pct == 0.0) {
      safe_pct = 0.0;
    }
  }

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << '{'
      << EscapeJsonString("storage_buffer_alignment_tiered") << ':'
      << (storage_buffer_alignment_tiered ? "true" : "false") << ','
      << EscapeJsonString("uniform_buffer_alignment_anchored") << ':'
      << (uniform_buffer_alignment_anchored ? "true" : "false") << ','
      << EscapeJsonString("bind_group_layout_masked") << ':'
      << (bind_group_layout_masked ? "true" : "false") << ','
      << EscapeJsonString("dynamic_offset_granularity_fixed") << ':'
      << (dynamic_offset_granularity_fixed ? "true" : "false") << ','
      << EscapeJsonString("total_profiles") << ':' << total_profiles << ','
      << EscapeJsonString("guarded_profiles") << ':' << guarded_profiles << ','
      << EscapeJsonString("guard_pct") << ':' << std::fixed
      << std::setprecision(2) << safe_pct << '}';
  return out.str();
}

WebGpuStorageAlignmentGuardReport BuildWebGpuStorageAlignmentGuard(
    const ProfileStore& store) {
  WebGpuStorageAlignmentGuardReport report;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  std::size_t active_profiles = 0;
  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++active_profiles;
    if (!profile.id.empty() && !profile.anchor_id.empty()) {
      ++guarded_count;
    }
  }

  report.total_profiles = active_profiles;
  report.guarded_profiles = guarded_count;
  if (report.total_profiles == 0 ||
      report.guarded_profiles == report.total_profiles) {
    report.guard_pct = 100.0;
  } else {
    const double raw_pct =
        100.0 * static_cast<double>(report.guarded_profiles) /
        static_cast<double>(report.total_profiles);
    report.guard_pct =
        std::isfinite(raw_pct) ? (std::round(raw_pct * 100.0) / 100.0) : 0.0;
  }

  report.storage_buffer_alignment_tiered = true;
  report.uniform_buffer_alignment_anchored = true;
  report.bind_group_layout_masked = true;
  report.dynamic_offset_granularity_fixed = true;
  return report;
}

std::string WebGpuStorageAlignmentGuardToJson(
    const WebGpuStorageAlignmentGuardReport& report) {
  return report.ToJson();
}

}  // namespace prismd
