// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Hardware Anchor Drift Analyzer

#include "profile_drift.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

bool IsControlOrNul(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

bool HasControlOrNul(std::string_view input) {
  for (const char ch : input) {
    if (IsControlOrNul(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::string SanitizeControlBytes(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (!IsControlOrNul(uch)) {
      out.push_back(ch);
    }
  }
  return out;
}

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    out.push_back(static_cast<char>(
        std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

std::string NormalizeOsFamily(std::string_view raw) {
  const std::string sanitized = SanitizeControlBytes(raw);
  const std::string lower = ToLowerAscii(sanitized);
  if (lower == "windows" || lower == "win" || lower == "win10" ||
      lower == "win11" || lower == "win32" || lower == "win64") {
    return "windows";
  }
  if (lower == "macos" || lower == "mac" || lower == "osx" ||
      lower == "darwin") {
    return "macos";
  }
  if (lower == "linux" || lower == "ubuntu" || lower == "debian" ||
      lower == "fedora" || lower == "arch") {
    return "linux";
  }
  if (lower == "android") {
    return "android";
  }
  if (lower == "ios" || lower == "ipados") {
    return "ios";
  }
  return lower;
}

std::string InferOsFamilyFromText(std::string_view text) {
  std::size_t i = 0;
  while (i < text.size()) {
    while (i < text.size() &&
           std::isalnum(static_cast<unsigned char>(text[i])) == 0) {
      ++i;
    }
    const std::size_t start = i;
    while (i < text.size() &&
           std::isalnum(static_cast<unsigned char>(text[i])) != 0) {
      ++i;
    }
    if (start < i) {
      const std::string token = ToLowerAscii(text.substr(start, i - start));
      if (token == "windows" || token == "win" || token == "win10" ||
          token == "win11" || token == "win32" || token == "win64") {
        return "windows";
      }
      if (token == "macos" || token == "mac" || token == "osx" ||
          token == "darwin") {
        return "macos";
      }
      if (token == "linux" || token == "ubuntu" || token == "debian" ||
          token == "fedora") {
        return "linux";
      }
      if (token == "android") {
        return "android";
      }
      if (token == "ios" || token == "ipados") {
        return "ios";
      }
    }
  }
  return "";
}

std::string InferProfileOs(const ProfileRecord& profile) {
  std::string os = InferOsFamilyFromText(profile.name);
  if (!os.empty()) {
    return os;
  }
  return InferOsFamilyFromText(profile.anchor_id);
}

std::string JoinPeerIds(const std::vector<const ProfileRecord*>& group,
                        std::string_view self_sanitized_id) {
  std::string out;
  bool first = true;
  for (const ProfileRecord* rec : group) {
    if (rec == nullptr) {
      continue;
    }
    const std::string peer_id = SanitizeControlBytes(rec->id);
    if (peer_id.empty() || peer_id == self_sanitized_id) {
      continue;
    }
    if (!first) {
      out.append(", ");
    }
    first = false;
    out.append(peer_id);
  }
  return out;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHex[] = "0123456789abcdef";
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (uch) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (uch < 0x20U) {
          out.append("\\u00");
          out.push_back(kHex[(uch >> 4U) & 0x0FU]);
          out.push_back(kHex[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

}  // namespace

ProfileDriftReport AnalyzeProfileDrift(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<HardwareAnchor>& anchors) {
  ProfileDriftReport report;
  if (profiles.empty()) {
    return report;
  }

  std::vector<const ProfileRecord*> active_profiles;
  active_profiles.reserve(profiles.size());
  for (const ProfileRecord& profile : profiles) {
    if (!profile.deleted) {
      active_profiles.push_back(&profile);
    }
  }

  if (active_profiles.empty()) {
    return report;
  }

  std::map<std::string, const HardwareAnchor*> anchor_index;
  for (const HardwareAnchor& anchor : anchors) {
    if (!anchor.anchor_id.empty() && !HasControlOrNul(anchor.anchor_id) &&
        anchor_index.find(anchor.anchor_id) == anchor_index.end()) {
      anchor_index.emplace(anchor.anchor_id, &anchor);
    }
  }

  report.total_profiles = active_profiles.size();
  std::vector<bool> profile_drifted(active_profiles.size(), false);
  std::map<std::string, std::vector<std::size_t>> seed_groups;

  for (std::size_t i = 0; i < active_profiles.size(); ++i) {
    const ProfileRecord& profile = *active_profiles[i];
    if (profile.anchor_id.empty()) {
      continue;
    }

    const std::string safe_profile_id = SanitizeControlBytes(profile.id);
    const std::string safe_anchor_id = SanitizeControlBytes(profile.anchor_id);

    seed_groups[profile.anchor_id].push_back(i);

    const auto it = HasControlOrNul(profile.anchor_id)
                        ? anchor_index.end()
                        : anchor_index.find(profile.anchor_id);
    if (it == anchor_index.end()) {
      DriftFinding finding;
      finding.profile_id = safe_profile_id;
      finding.profile_name = profile.name;
      finding.severity = "error";
      finding.code = "UNKNOWN_ANCHOR";
      finding.detail = "Hardware anchor '" + safe_anchor_id +
                       "' is not present in the anchor catalog.";
      report.findings.push_back(std::move(finding));
      ++report.unknown_anchor_count;
      profile_drifted[i] = true;
      continue;
    }

    const HardwareAnchor& matched_anchor = *it->second;
    const std::string anchor_os = NormalizeOsFamily(matched_anchor.os_family);
    const std::string profile_os = InferProfileOs(profile);
    if (!anchor_os.empty() && !profile_os.empty() && profile_os != anchor_os) {
      DriftFinding finding;
      finding.profile_id = safe_profile_id;
      finding.profile_name = profile.name;
      finding.severity = "warning";
      finding.code = "OS_MISMATCH";
      finding.detail = "Profile OS '" + profile_os +
                       "' differs from matched anchor '" +
                       SanitizeControlBytes(matched_anchor.anchor_id) +
                       "' OS '" + anchor_os + "'.";
      report.findings.push_back(std::move(finding));
      ++report.os_mismatch_count;
      profile_drifted[i] = true;
    }
  }

  for (const auto& [anchor_id, indices] : seed_groups) {
    if (indices.size() < 2) {
      continue;
    }

    const std::string safe_anchor_id = SanitizeControlBytes(anchor_id);

    std::vector<const ProfileRecord*> group_records;
    group_records.reserve(indices.size());
    for (const std::size_t idx : indices) {
      group_records.push_back(active_profiles[idx]);
    }

    for (const std::size_t idx : indices) {
      const ProfileRecord& profile = *active_profiles[idx];
      const std::string safe_profile_id = SanitizeControlBytes(profile.id);
      const std::string peers = JoinPeerIds(group_records, safe_profile_id);
      DriftFinding finding;
      finding.profile_id = safe_profile_id;
      finding.profile_name = profile.name;
      finding.severity = "warning";
      finding.code = "DUPLICATE_HARDWARE_SEED";
      finding.detail = "Hardware anchor/seed '" + safe_anchor_id +
                       "' is shared across " +
                       std::to_string(indices.size()) + " profiles";
      if (!peers.empty()) {
        finding.detail.append(" (peers: ");
        finding.detail.append(peers);
        finding.detail.push_back(')');
      }
      finding.detail.push_back('.');
      report.findings.push_back(std::move(finding));
      ++report.duplicate_seed_count;
      profile_drifted[idx] = true;
    }
  }

  for (const bool drifted : profile_drifted) {
    if (drifted) {
      ++report.drifted_profiles;
    }
  }
  report.clean_profiles = (report.drifted_profiles <= report.total_profiles)
                              ? (report.total_profiles - report.drifted_profiles)
                              : 0;

  return report;
}

std::string ProfileDriftReportToJson(const ProfileDriftReport& report) {
  std::string out;
  out.reserve(256 + report.findings.size() * 192);
  out.append("{\"total_profiles\":");
  out.append(std::to_string(report.total_profiles));
  out.append(",\"clean_profiles\":");
  out.append(std::to_string(report.clean_profiles));
  out.append(",\"drifted_profiles\":");
  out.append(std::to_string(report.drifted_profiles));
  out.append(",\"unknown_anchor_count\":");
  out.append(std::to_string(report.unknown_anchor_count));
  out.append(",\"os_mismatch_count\":");
  out.append(std::to_string(report.os_mismatch_count));
  out.append(",\"duplicate_seed_count\":");
  out.append(std::to_string(report.duplicate_seed_count));
  out.append(",\"findings\":[");

  for (std::size_t i = 0; i < report.findings.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const DriftFinding& f = report.findings[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, f.profile_id);
    out.append(",\"profile_name\":");
    AppendJsonEscaped(out, f.profile_name);
    out.append(",\"severity\":");
    AppendJsonEscaped(out, f.severity);
    out.append(",\"code\":");
    AppendJsonEscaped(out, f.code);
    out.append(",\"detail\":");
    AppendJsonEscaped(out, f.detail);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
