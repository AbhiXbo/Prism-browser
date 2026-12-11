// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "collision_audit.h"

#include <algorithm>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

std::size_t SaturatingAdd(std::size_t lhs, std::size_t rhs) noexcept {
  const std::size_t max_val = std::numeric_limits<std::size_t>::max();
  if (rhs > max_val - lhs) {
    return max_val;
  }
  return lhs + rhs;
}

std::string JoinEscapedIds(const std::vector<std::string>& ids) {
  std::ostringstream oss;
  for (std::size_t i = 0; i < ids.size(); ++i) {
    if (i > 0) oss << ", ";
    if (ids[i].empty()) {
      oss << "<empty>";
    } else {
      oss << EscapeCollisionAuditJson(ids[i]);
    }
  }
  return oss.str();
}

}  // namespace

std::string EscapeCollisionAuditJson(std::string_view input) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(input.size() + 8);
  for (char ch : input) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    switch (uc) {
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
        if (uc < 0x20u || uc == 0x7Fu) {
          out += "\\u00";
          out.push_back(kHex[(uc >> 4u) & 0x0Fu]);
          out.push_back(kHex[uc & 0x0Fu]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  return out;
}

std::string FormatCollisionAuditJson(const CollisionAuditReport& report) {
  std::ostringstream out;
  out << "{\"total_profiles\":" << report.total_profiles
      << ",\"duplicate_names\":" << report.duplicate_names
      << ",\"duplicate_anchors\":" << report.duplicate_anchors
      << ",\"uniqueness_score\":" << std::clamp(report.uniqueness_score, 0, 100)
      << ",\"findings\":[";
  for (std::size_t i = 0; i < report.findings.size(); ++i) {
    if (i > 0) out << ',';
    out << '"' << EscapeCollisionAuditJson(report.findings[i]) << '"';
  }
  out << "]}";
  return out.str();
}

CollisionAuditReport AuditProfileCollisions(const ProfileStore& store) {
  CollisionAuditReport report;
  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    report.uniqueness_score = 100;
    return report;
  }

  std::map<std::string, std::vector<std::string>> profiles_by_name;
  std::map<std::string, std::vector<std::string>> profiles_by_anchor;

  for (const auto& profile : profiles) {
    if (profile.deleted) continue;
    ++report.total_profiles;

    if (!profile.name.empty()) {
      profiles_by_name[profile.name].push_back(profile.id);
    }
    if (!profile.anchor_id.empty()) {
      profiles_by_anchor[profile.anchor_id].push_back(profile.id);
    }
  }

  // Empty or singleton active fleets cannot have collisions; return early
  // without any division or penalty calculation.
  if (report.total_profiles <= 1u) {
    report.duplicate_names = 0;
    report.duplicate_anchors = 0;
    report.uniqueness_score = 100;
    return report;
  }

  for (const auto& [name, ids] : profiles_by_name) {
    if (ids.size() > 1u) {
      report.duplicate_names =
          SaturatingAdd(report.duplicate_names, ids.size() - 1u);
      std::ostringstream oss;
      oss << "Duplicate profile name \"" << EscapeCollisionAuditJson(name)
          << "\" shared by " << ids.size() << " active profiles ("
          << JoinEscapedIds(ids) << ")";
      report.findings.push_back(oss.str());
    }
  }

  for (const auto& [anchor_id, ids] : profiles_by_anchor) {
    if (ids.size() > 1u) {
      report.duplicate_anchors =
          SaturatingAdd(report.duplicate_anchors, ids.size() - 1u);
      std::ostringstream oss;
      oss << "Duplicate anchor_id \"" << EscapeCollisionAuditJson(anchor_id)
          << "\" assigned to " << ids.size() << " active profiles ("
          << JoinEscapedIds(ids) << ")";
      report.findings.push_back(oss.str());
    }
  }

  const int name_penalty =
      static_cast<int>(std::min<std::size_t>(report.duplicate_names, 100u)) * 15;
  const int anchor_penalty =
      static_cast<int>(std::min<std::size_t>(report.duplicate_anchors, 100u)) * 10;
  report.uniqueness_score = std::clamp(100 - name_penalty - anchor_penalty, 0, 100);

  return report;
}

}  // namespace prismd
