// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet OS Distribution Aggregator

#include "fleet_os_distribution.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

bool HasControlBytes(std::string_view value) {
  for (const char ch : value) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::string SanitizeOsFamily(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    if (!IsControlByte(static_cast<unsigned char>(ch))) {
      clean.push_back(ch);
    }
  }
  return clean;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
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
        if (IsControlByte(uch)) {
          out.append("\\u00");
          out.push_back(kHexDigits[(uch >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

std::string FormatFixedDouble(double value) {
  double safe_value = std::isfinite(value) ? value : 0.0;
  if (safe_value == 0.0) {
    safe_value = 0.0;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

FleetOsDistribution BuildFleetOsDistribution(
    const ProfileStore& store, const std::vector<AnchorSummary>& anchors) {
  FleetOsDistribution dist{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    dist.dominant_os = "none";
    return dist;
  }

  std::map<std::string, std::string> anchor_os_map;
  for (const AnchorSummary& anchor : anchors) {
    if (anchor.anchor_id.empty() || HasControlBytes(anchor.anchor_id)) {
      continue;
    }
    std::string clean_os = SanitizeOsFamily(anchor.os_family);
    if (!clean_os.empty()) {
      anchor_os_map[anchor.anchor_id] = std::move(clean_os);
    }
  }

  std::map<std::string, std::size_t> os_counts;
  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++dist.total_profiles;

    const auto it =
        (profile.anchor_id.empty() || HasControlBytes(profile.anchor_id))
            ? anchor_os_map.end()
            : anchor_os_map.find(profile.anchor_id);
    if (it != anchor_os_map.end()) {
      ++dist.resolved_profiles;
      ++os_counts[it->second];
    } else {
      ++dist.unresolved_profiles;
      ++os_counts["unknown"];
    }
  }

  if (dist.total_profiles == 0) {
    dist.dominant_os = "none";
    return dist;
  }

  dist.unique_os_families = os_counts.size();

  dist.by_os.reserve(os_counts.size());
  for (const auto& [os_family, count] : os_counts) {
    FleetOsBucket bucket{};
    bucket.os_family = os_family;
    bucket.count = count;
    bucket.percentage =
        (dist.total_profiles == 0)
            ? 0.0
            : (100.0 * static_cast<double>(count) /
               static_cast<double>(dist.total_profiles));
    dist.by_os.push_back(std::move(bucket));
  }

  std::sort(dist.by_os.begin(), dist.by_os.end(),
            [](const FleetOsBucket& lhs, const FleetOsBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.os_family < rhs.os_family;
            });

  dist.dominant_os =
      dist.by_os.empty() ? std::string("none") : dist.by_os.front().os_family;

  return dist;
}

std::string FleetOsDistributionToJson(const FleetOsDistribution& dist) {
  std::string out;
  out.reserve(256 + dist.by_os.size() * 64);

  out.append("{\"total_profiles\":");
  out.append(std::to_string(dist.total_profiles));
  out.append(",\"resolved_profiles\":");
  out.append(std::to_string(dist.resolved_profiles));
  out.append(",\"unresolved_profiles\":");
  out.append(std::to_string(dist.unresolved_profiles));
  out.append(",\"unique_os_families\":");
  out.append(std::to_string(dist.unique_os_families));
  out.append(",\"dominant_os\":");
  AppendJsonEscaped(out, dist.dominant_os);
  out.append(",\"by_os\":[");

  for (std::size_t i = 0; i < dist.by_os.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const FleetOsBucket& bucket = dist.by_os[i];
    out.append("{\"os_family\":");
    AppendJsonEscaped(out, bucket.os_family);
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
