// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Anchor Coverage Aggregator

#include "fleet_anchor_coverage.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iomanip>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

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
        if (uch < 0x20U) {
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

std::string FormatFixedDouble(double value) {
  const double safe_value = std::isfinite(value) ? value : 0.0;
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

FleetAnchorCoverage BuildFleetAnchorCoverage(
    const ProfileStore& store, const std::vector<AnchorSummary>& anchors) {
  FleetAnchorCoverage coverage{};

  std::set<std::string> catalog_anchor_ids;
  for (const AnchorSummary& anchor : anchors) {
    if (!anchor.anchor_id.empty()) {
      catalog_anchor_ids.insert(anchor.anchor_id);
    }
  }
  coverage.catalog_anchor_count = catalog_anchor_ids.size();

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  std::map<std::string, std::size_t> anchor_counts;

  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++coverage.total_profiles;

    if (!profile.anchor_id.empty() &&
        catalog_anchor_ids.find(profile.anchor_id) !=
            catalog_anchor_ids.end()) {
      ++coverage.profiles_with_valid_anchor;
      ++anchor_counts[profile.anchor_id];
    } else {
      ++coverage.profiles_with_missing_anchor;
    }
  }

  coverage.unique_anchors_used = anchor_counts.size();
  coverage.valid_coverage_pct =
      (coverage.total_profiles == 0)
          ? 0.0
          : (100.0 * static_cast<double>(coverage.profiles_with_valid_anchor) /
             static_cast<double>(coverage.total_profiles));

  coverage.top_anchors.reserve(anchor_counts.size());
  for (const auto& [anchor_id, count] : anchor_counts) {
    FleetAnchorBucket bucket{};
    bucket.anchor_id = anchor_id;
    bucket.count = count;
    bucket.percentage =
        (coverage.total_profiles == 0)
            ? 0.0
            : (100.0 * static_cast<double>(count) /
               static_cast<double>(coverage.total_profiles));
    coverage.top_anchors.push_back(std::move(bucket));
  }

  std::sort(coverage.top_anchors.begin(), coverage.top_anchors.end(),
            [](const FleetAnchorBucket& lhs, const FleetAnchorBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.anchor_id < rhs.anchor_id;
            });

  return coverage;
}

std::string FleetAnchorCoverageToJson(const FleetAnchorCoverage& coverage) {
  std::string out;
  out.reserve(256 + coverage.top_anchors.size() * 64);

  out.append("{\"total_profiles\":");
  out.append(std::to_string(coverage.total_profiles));
  out.append(",\"profiles_with_valid_anchor\":");
  out.append(std::to_string(coverage.profiles_with_valid_anchor));
  out.append(",\"profiles_with_missing_anchor\":");
  out.append(std::to_string(coverage.profiles_with_missing_anchor));
  out.append(",\"unique_anchors_used\":");
  out.append(std::to_string(coverage.unique_anchors_used));
  out.append(",\"catalog_anchor_count\":");
  out.append(std::to_string(coverage.catalog_anchor_count));
  out.append(",\"valid_coverage_pct\":");
  out.append(FormatFixedDouble(coverage.valid_coverage_pct));
  out.append(",\"top_anchors\":[");

  for (std::size_t i = 0; i < coverage.top_anchors.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const FleetAnchorBucket& bucket = coverage.top_anchors[i];
    out.append("{\"anchor_id\":");
    AppendJsonEscaped(out, bucket.anchor_id);
    out.append(",\"count\":");
    out.append(std::to_string(bucket.count));
    out.append(",\"percentage\":");
    out.append(FormatFixedDouble(bucket.percentage));
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
