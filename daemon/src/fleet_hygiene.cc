// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Hygiene Score Calculator

#include "fleet_hygiene.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace prismd {

namespace {

bool HasControlOrNul(std::string_view value) {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

int ComputeProportionalPenalty(std::size_t max_penalty,
                               std::size_t affected,
                               std::size_t total) {
  if (total == 0 || affected == 0 || max_penalty == 0) {
    return 0;
  }
  const std::size_t clamped_affected = std::min(affected, total);
  if (clamped_affected == total) {
    return static_cast<int>(max_penalty);
  }
  std::size_t penalty = 0;
  if (clamped_affected <=
      std::numeric_limits<std::size_t>::max() / max_penalty) {
    penalty = (max_penalty * clamped_affected) / total;
  } else {
    const long double ratio =
        static_cast<long double>(clamped_affected) /
        static_cast<long double>(total);
    penalty = static_cast<std::size_t>(
        ratio * static_cast<long double>(max_penalty));
  }
  return static_cast<int>(std::min(penalty, max_penalty));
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

void AppendJsonBool(std::string& out, bool value) {
  out.append(value ? "true" : "false");
}

void AppendStringArray(std::string& out,
                       const std::vector<std::string>& items) {
  out.push_back('[');
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    AppendJsonEscaped(out, items[i]);
  }
  out.push_back(']');
}

std::string GradeForScore(int score) {
  if (score >= 90) {
    return "A";
  }
  if (score >= 80) {
    return "B";
  }
  if (score >= 70) {
    return "C";
  }
  if (score >= 60) {
    return "D";
  }
  return "F";
}

}  // namespace

FleetHygieneReport ComputeFleetHygieneScore(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    bool audit_chain_valid) {
  FleetHygieneReport report;
  report.audit_chain_valid = audit_chain_valid;

  if (!profiles.empty()) {
    std::unordered_set<std::string_view> valid_anchor_ids;
    valid_anchor_ids.reserve(anchors.size());
    for (const AnchorSummary& anchor : anchors) {
      if (!anchor.anchor_id.empty() && !HasControlOrNul(anchor.anchor_id)) {
        valid_anchor_ids.insert(anchor.anchor_id);
      }
    }

    std::unordered_set<std::string_view> active_relay_profiles;
    active_relay_profiles.reserve(relays.size());
    for (const ProxyRelayInfo& relay : relays) {
      if (!relay.profile_id.empty() && !HasControlOrNul(relay.profile_id)) {
        active_relay_profiles.insert(relay.profile_id);
      }
    }

    for (const ProfileRecord& profile : profiles) {
      if (profile.deleted) {
        continue;
      }
      ++report.total_profiles;

      if (!profile.anchor_id.empty() && !HasControlOrNul(profile.anchor_id) &&
          valid_anchor_ids.find(profile.anchor_id) != valid_anchor_ids.end()) {
        ++report.valid_anchor_profiles;
      }
      if (!profile.id.empty() && !HasControlOrNul(profile.id) &&
          active_relay_profiles.find(profile.id) !=
              active_relay_profiles.end()) {
        ++report.proxied_profiles;
      }
    }
  }

  int score = 100;

  if (!audit_chain_valid) {
    score -= 40;
    report.recommendations.push_back(
        "Audit log hash chain integrity check failed; investigate immediately.");
  }

  if (report.total_profiles > 0) {
    const std::size_t invalid_anchors =
        (report.valid_anchor_profiles < report.total_profiles)
            ? (report.total_profiles - report.valid_anchor_profiles)
            : 0;
    if (invalid_anchors > 0) {
      score -= ComputeProportionalPenalty(40, invalid_anchors,
                                          report.total_profiles);
      report.recommendations.push_back(
          "Bind all active profiles to verified real-device hardware anchors.");
    }

    const std::size_t unproxied =
        (report.proxied_profiles < report.total_profiles)
            ? (report.total_profiles - report.proxied_profiles)
            : 0;
    if (unproxied > 0) {
      score -=
          ComputeProportionalPenalty(20, unproxied, report.total_profiles);
      report.recommendations.push_back(
          "Route active profiles through dedicated loopback proxy relays.");
    }
  }

  report.score = std::clamp(score, 0, 100);
  report.grade = GradeForScore(report.score);
  return report;
}

std::string FleetHygieneToJson(const FleetHygieneReport& report) {
  std::string out;
  out.reserve(256 + report.recommendations.size() * 96);

  out.append("{\"score\":");
  out.append(std::to_string(report.score));
  out.append(",\"grade\":");
  AppendJsonEscaped(out, report.grade);
  out.append(",\"total_profiles\":");
  out.append(std::to_string(report.total_profiles));
  out.append(",\"valid_anchor_profiles\":");
  out.append(std::to_string(report.valid_anchor_profiles));
  out.append(",\"proxied_profiles\":");
  out.append(std::to_string(report.proxied_profiles));
  out.append(",\"audit_chain_valid\":");
  AppendJsonBool(out, report.audit_chain_valid);
  out.append(",\"recommendations\":");
  AppendStringArray(out, report.recommendations);
  out.push_back('}');

  return out;
}

}  // namespace prismd
