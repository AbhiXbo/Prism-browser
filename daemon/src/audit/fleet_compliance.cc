// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Compliance Evaluator

#include "fleet_compliance.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool HasControlBytes(std::string_view sv) {
  for (const char ch : sv) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_item > 0 && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count > rem / per_item) ? rem : (count * per_item);
  }
  return total;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (ch) {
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
        if (uch < 0x20U || uch == 0x7FU) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uch));
          out.append(buf);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

void AppendJsonBool(std::string& out, bool value) {
  out.append(value ? "true" : "false");
}

void AppendCheckArray(std::string& out,
                      const std::vector<ComplianceCheckItem>& checks) {
  out.push_back('[');
  for (std::size_t i = 0; i < checks.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    out.append("{\"id\":");
    AppendJsonEscaped(out, checks[i].id);
    out.append(",\"passed\":");
    AppendJsonBool(out, checks[i].passed);
    out.append(",\"detail\":");
    AppendJsonEscaped(out, checks[i].detail);
    out.push_back('}');
  }
  out.push_back(']');
}

}  // namespace

FleetComplianceReport EvaluateFleetCompliance(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    bool audit_chain_valid) {
  FleetComplianceReport report;
  report.checks.reserve(4);

  std::unordered_set<std::string_view> valid_anchor_ids;
  valid_anchor_ids.reserve(anchors.size());
  for (const AnchorSummary& anchor : anchors) {
    if (!anchor.anchor_id.empty() && !HasControlBytes(anchor.anchor_id)) {
      valid_anchor_ids.insert(anchor.anchor_id);
    }
  }

  std::unordered_set<std::string_view> active_profile_ids;
  active_profile_ids.reserve(profiles.size());
  std::unordered_map<std::string_view, std::size_t> active_name_counts;
  active_name_counts.reserve(profiles.size());

  std::size_t active_profiles = 0;
  std::size_t unanchored_profiles = 0;

  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++active_profiles;

    if (!profile.id.empty() && !HasControlBytes(profile.id)) {
      active_profile_ids.insert(profile.id);
    }

    if (profile.anchor_id.empty() || HasControlBytes(profile.anchor_id) ||
        valid_anchor_ids.find(profile.anchor_id) == valid_anchor_ids.end()) {
      ++unanchored_profiles;
    }

    ++active_name_counts[profile.name];
  }

  std::size_t orphaned_relays = 0;
  for (const ProxyRelayInfo& relay : relays) {
    if (relay.profile_id.empty() || HasControlBytes(relay.profile_id) ||
        active_profile_ids.find(relay.profile_id) == active_profile_ids.end()) {
      ++orphaned_relays;
    }
  }

  std::size_t duplicate_name_groups = 0;
  for (const auto& entry : active_name_counts) {
    if (entry.second > 1) {
      ++duplicate_name_groups;
    }
  }

  // 1. AUDIT_CHAIN_INTACT
  report.checks.push_back(ComplianceCheckItem{
      "AUDIT_CHAIN_INTACT",
      audit_chain_valid,
      audit_chain_valid ? "Audit log hash chain verified intact."
                        : "Audit log hash chain integrity check failed."});

  // 2. ALL_PROFILES_ANCHORED
  const bool all_anchored = (unanchored_profiles == 0);
  report.checks.push_back(ComplianceCheckItem{
      "ALL_PROFILES_ANCHORED",
      all_anchored,
      all_anchored
          ? ("All " + std::to_string(active_profiles) +
             " active profile(s) reference valid hardware anchors.")
          : (std::to_string(unanchored_profiles) + " of " +
             std::to_string(active_profiles) +
             " active profile(s) missing a valid hardware anchor.")});

  // 3. ZERO_ORPHANED_RELAYS
  const bool zero_orphaned_relays = (orphaned_relays == 0);
  report.checks.push_back(ComplianceCheckItem{
      "ZERO_ORPHANED_RELAYS",
      zero_orphaned_relays,
      zero_orphaned_relays
          ? ("All " + std::to_string(relays.size()) +
             " proxy relay(s) reference active profiles.")
          : (std::to_string(orphaned_relays) + " of " +
             std::to_string(relays.size()) +
             " proxy relay(s) reference missing or deleted profiles.")});

  // 4. ZERO_DUPLICATE_NAMES
  const bool zero_duplicate_names = (duplicate_name_groups == 0);
  report.checks.push_back(ComplianceCheckItem{
      "ZERO_DUPLICATE_NAMES",
      zero_duplicate_names,
      zero_duplicate_names
          ? ("All " + std::to_string(active_profiles) +
             " active profile(s) have unique names.")
          : (std::to_string(duplicate_name_groups) +
             " duplicate profile name(s) detected across active profiles.")});

  report.total_checks = report.checks.size();
  report.passed_checks = 0;
  report.failed_checks = 0;
  for (const ComplianceCheckItem& item : report.checks) {
    if (item.passed) {
      ++report.passed_checks;
    } else {
      ++report.failed_checks;
    }
  }
  report.compliant = (report.failed_checks == 0);

  return report;
}

std::string FleetComplianceToJson(const FleetComplianceReport& report) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, report.checks.size(), 128U));

  out.append("{\"compliant\":");
  AppendJsonBool(out, report.compliant);
  out.append(",\"total_checks\":");
  out.append(std::to_string(report.total_checks));
  out.append(",\"passed_checks\":");
  out.append(std::to_string(report.passed_checks));
  out.append(",\"failed_checks\":");
  out.append(std::to_string(report.failed_checks));
  out.append(",\"checks\":");
  AppendCheckArray(out, report.checks);
  out.push_back('}');

  return out;
}

}  // namespace prismd
