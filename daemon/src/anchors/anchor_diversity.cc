// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Diversity & Collision Analyzer

#include "anchor_diversity.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool HasControlBytes(std::string_view value) noexcept {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::string JsonEscape(std::string_view s) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(s.size() + 8);
  for (const char c : s) {
    const unsigned char uc = static_cast<unsigned char>(c);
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
        if (uc < 0x20U || uc == 0x7FU) {
          out += "\\u00";
          out.push_back(kHex[(uc >> 4U) & 0x0FU]);
          out.push_back(kHex[uc & 0x0FU]);
        } else {
          out.push_back(c);
        }
        break;
    }
  }
  return out;
}

double SanitizeRatio(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double clamped = std::clamp(value, 0.0, 1.0);
  return (clamped == 0.0) ? 0.0 : clamped;
}

}  // namespace

AnchorDiversityReport ComputeAnchorDiversity(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<AnchorSummary>& anchors) {
  AnchorDiversityReport report{};
  if (profiles.empty()) {
    return report;
  }

  std::unordered_map<std::string, std::string> anchor_to_os;
  anchor_to_os.reserve(anchors.size());
  for (const auto& anchor : anchors) {
    if (!anchor.anchor_id.empty() && !HasControlBytes(anchor.anchor_id) &&
        !anchor.os_family.empty() && !HasControlBytes(anchor.os_family)) {
      anchor_to_os.emplace(anchor.anchor_id, anchor.os_family);
    }
  }

  std::unordered_map<std::string, std::size_t> anchor_counts;
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++report.active_profiles;
    if (!profile.anchor_id.empty() && !HasControlBytes(profile.anchor_id)) {
      ++anchor_counts[profile.anchor_id];
    }
  }

  if (report.active_profiles == 0) {
    return report;
  }

  report.distinct_anchors_used = anchor_counts.size();

  std::unordered_set<std::string> os_families_used;
  for (const auto& [anchor_id, count] : anchor_counts) {
    if (count > report.max_profiles_on_same_anchor) {
      report.max_profiles_on_same_anchor = count;
    }
    if (count > 1) {
      report.overused_anchors.push_back(OverusedAnchor{anchor_id, count});
    }
    const auto it = anchor_to_os.find(anchor_id);
    if (it != anchor_to_os.end() && !it->second.empty()) {
      os_families_used.insert(it->second);
    }
  }

  report.distinct_os_families_used = os_families_used.size();
  report.collisions_detected = (report.max_profiles_on_same_anchor > 1);
  report.diversity_ratio =
      SanitizeRatio(static_cast<double>(report.distinct_anchors_used) /
                    static_cast<double>(report.active_profiles));

  std::sort(report.overused_anchors.begin(), report.overused_anchors.end(),
            [](const OverusedAnchor& lhs, const OverusedAnchor& rhs) {
              if (lhs.profile_count != rhs.profile_count) {
                return lhs.profile_count > rhs.profile_count;
              }
              return lhs.anchor_id < rhs.anchor_id;
            });

  return report;
}

std::string AnchorDiversityToJson(const AnchorDiversityReport& report) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  const double safe_ratio = SanitizeRatio(report.diversity_ratio);

  out << "{\"active_profiles\":" << report.active_profiles
      << ",\"distinct_anchors_used\":" << report.distinct_anchors_used
      << ",\"distinct_os_families_used\":" << report.distinct_os_families_used
      << ",\"max_profiles_on_same_anchor\":" << report.max_profiles_on_same_anchor
      << ",\"diversity_ratio\":" << std::fixed << std::setprecision(6) << safe_ratio
      << ",\"collisions_detected\":" << (report.collisions_detected ? "true" : "false")
      << ",\"overused_anchors\":[";

  for (std::size_t i = 0; i < report.overused_anchors.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& entry = report.overused_anchors[i];
    out << "{\"anchor_id\":\"" << JsonEscape(entry.anchor_id)
        << "\",\"profile_count\":" << entry.profile_count << '}';
  }

  out << "]}";
  return out.str();
}

}  // namespace prismd
