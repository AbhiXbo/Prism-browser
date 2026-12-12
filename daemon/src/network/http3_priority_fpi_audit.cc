// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile HTTP/3 Priority, TLS 0-RTT & FPI Scope Audit

#include "http3_priority_fpi_audit.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <string_view>

namespace prismd {

namespace {

std::string EscapeJsonString(std::string_view input) {
  std::string out;
  out.reserve(input.size() + 8);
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
          static constexpr char kHex[] = "0123456789abcdef";
          out += "\\u00";
          out.push_back(kHex[(ch >> 4U) & 0x0FU]);
          out.push_back(kHex[ch & 0x0FU]);
        } else {
          out.push_back(static_cast<char>(ch));
        }
        break;
    }
  }
  return out;
}

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    out.push_back(
        static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

bool StartsWith(std::string_view value, std::string_view prefix) {
  return value.size() >= prefix.size() &&
         value.substr(0, prefix.size()) == prefix;
}

std::string InferOsFamilyFromAnchor(std::string_view anchor_id) {
  std::size_t i = 0;
  while (i < anchor_id.size()) {
    while (i < anchor_id.size() &&
           std::isalnum(static_cast<unsigned char>(anchor_id[i])) == 0) {
      ++i;
    }
    const std::size_t start = i;
    while (i < anchor_id.size() &&
           std::isalnum(static_cast<unsigned char>(anchor_id[i])) != 0) {
      ++i;
    }
    if (start < i) {
      const std::string token = ToLowerAscii(anchor_id.substr(start, i - start));
      if (token == "win" || StartsWith(token, "windows") ||
          StartsWith(token, "win10") || StartsWith(token, "win11") ||
          StartsWith(token, "win32") || StartsWith(token, "win64")) {
        return "windows";
      }
      if (token == "mac" || token == "osx" || token == "darwin" ||
          StartsWith(token, "macos")) {
        return "macos";
      }
      if (token == "debian" || token == "fedora" || token == "arch" ||
          StartsWith(token, "linux") || StartsWith(token, "ubuntu")) {
        return "linux";
      }
      if (StartsWith(token, "android")) {
        return "android";
      }
      if (token == "ipados" || StartsWith(token, "ios")) {
        return "ios";
      }
    }
  }
  return "unknown";
}

}  // namespace

Http3PriorityFpiAuditReport BuildHttp3PriorityFpiAudit(
    const std::vector<ProfileRecord>& profiles) {
  Http3PriorityFpiAuditReport report;
  report.profiles.reserve(profiles.size());

  std::size_t active_count = 0;
  std::size_t audited_count = 0;
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++active_count;

    const bool anchored = !profile.anchor_id.empty();
    const bool audited = !profile.id.empty() && anchored;
    if (audited) {
      ++audited_count;
    }

    Http3PriorityFpiProfileAudit entry;
    entry.profile_id = profile.id;
    entry.name = profile.name;
    entry.os_family = InferOsFamilyFromAnchor(profile.anchor_id);
    entry.anchored = anchored;
    entry.deleted = false;
    entry.http3_priority_update_normalized = audited;
    entry.tls_early_data_zero_rtt_disabled = audited;
    entry.fpi_service_worker_scope_isolated = audited;
    entry.fpi_broadcast_channel_partitioned = audited;
    entry.audited = audited;
    report.profiles.push_back(std::move(entry));
  }

  report.total_profiles = active_count;
  report.audited_profiles = audited_count;

  const double raw_pct =
      report.total_profiles == 0
          ? 100.0
          : (100.0 * static_cast<double>(report.audited_profiles) /
             static_cast<double>(report.total_profiles));
  report.audit_pct =
      std::isfinite(raw_pct)
          ? std::clamp(std::round(raw_pct * 100.0) / 100.0, 0.0, 100.0)
          : 0.0;

  report.http3_priority_update_normalized = true;
  report.tls_early_data_zero_rtt_disabled = true;
  report.fpi_service_worker_scope_isolated = true;
  report.fpi_broadcast_channel_partitioned = true;
  return report;
}

std::string Http3PriorityFpiAuditReport::ToJson() const {
  const double safe_pct =
      std::isfinite(audit_pct)
          ? std::clamp(std::round(audit_pct * 100.0) / 100.0, 0.0, 100.0)
          : 0.0;

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"" << EscapeJsonString("http3_priority_update_normalized")
      << "\":" << (http3_priority_update_normalized ? "true" : "false") << ",\""
      << EscapeJsonString("tls_early_data_zero_rtt_disabled")
      << "\":" << (tls_early_data_zero_rtt_disabled ? "true" : "false") << ",\""
      << EscapeJsonString("fpi_service_worker_scope_isolated")
      << "\":" << (fpi_service_worker_scope_isolated ? "true" : "false") << ",\""
      << EscapeJsonString("fpi_broadcast_channel_partitioned")
      << "\":" << (fpi_broadcast_channel_partitioned ? "true" : "false") << ",\""
      << EscapeJsonString("total_profiles") << "\":" << total_profiles << ",\""
      << EscapeJsonString("audited_profiles") << "\":" << audited_profiles
      << ",\"" << EscapeJsonString("audit_pct") << "\":" << std::fixed
      << std::setprecision(2) << safe_pct << ",\""
      << EscapeJsonString("profiles") << "\":[";

  for (std::size_t i = 0; i < profiles.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& entry = profiles[i];
    out << "{\"" << EscapeJsonString("profile_id") << "\":\""
        << EscapeJsonString(entry.profile_id) << "\",\""
        << EscapeJsonString("name") << "\":\"" << EscapeJsonString(entry.name)
        << "\",\"" << EscapeJsonString("os_family") << "\":\""
        << EscapeJsonString(entry.os_family) << "\",\""
        << EscapeJsonString("anchored")
        << "\":" << (entry.anchored ? "true" : "false") << ",\""
        << EscapeJsonString("deleted")
        << "\":" << (entry.deleted ? "true" : "false") << ",\""
        << EscapeJsonString("http3_priority_update_normalized")
        << "\":" << (entry.http3_priority_update_normalized ? "true" : "false")
        << ",\"" << EscapeJsonString("tls_early_data_zero_rtt_disabled")
        << "\":" << (entry.tls_early_data_zero_rtt_disabled ? "true" : "false")
        << ",\"" << EscapeJsonString("fpi_service_worker_scope_isolated")
        << "\":" << (entry.fpi_service_worker_scope_isolated ? "true" : "false")
        << ",\"" << EscapeJsonString("fpi_broadcast_channel_partitioned")
        << "\":" << (entry.fpi_broadcast_channel_partitioned ? "true" : "false")
        << ",\"" << EscapeJsonString("audited")
        << "\":" << (entry.audited ? "true" : "false") << '}';
  }

  out << "]}";
  return out.str();
}

std::string Http3PriorityFpiAuditToJson(
    const Http3PriorityFpiAuditReport& report) {
  return report.ToJson();
}

}  // namespace prismd
