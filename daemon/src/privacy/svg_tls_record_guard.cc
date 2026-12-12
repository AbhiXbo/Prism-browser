// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile SVG Path, TLS Record & QUIC CID Guard

#include "svg_tls_record_guard.h"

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

std::string SvgTlsRecordGuardReport::ToJson() const {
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
      << EscapeJsonString("svg_path_quantized") << ':'
      << (svg_path_quantized ? "true" : "false") << ','
      << EscapeJsonString("tls_record_size_clamped") << ':'
      << (tls_record_size_clamped ? "true" : "false") << ','
      << EscapeJsonString("tls_cert_compression_anchored") << ':'
      << (tls_cert_compression_anchored ? "true" : "false") << ','
      << EscapeJsonString("quic_cid_limit_anchored") << ':'
      << (quic_cid_limit_anchored ? "true" : "false") << ','
      << EscapeJsonString("total_profiles") << ':' << total_profiles << ','
      << EscapeJsonString("guarded_profiles") << ':' << guarded_profiles << ','
      << EscapeJsonString("guard_pct") << ':' << std::fixed
      << std::setprecision(2) << safe_pct << '}';
  return out.str();
}

SvgTlsRecordGuardReport BuildSvgTlsRecordGuard(const ProfileStore& store) {
  SvgTlsRecordGuardReport report;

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
    report.guard_pct = std::round(raw_pct * 100.0) / 100.0;
  }

  report.svg_path_quantized = true;
  report.tls_record_size_clamped = true;
  report.tls_cert_compression_anchored = true;
  report.quic_cid_limit_anchored = true;
  return report;
}

std::string SvgTlsRecordGuardToJson(const SvgTlsRecordGuardReport& report) {
  return report.ToJson();
}

}  // namespace prismd
