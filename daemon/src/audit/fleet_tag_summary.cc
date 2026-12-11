// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Tag Summary Aggregator

#include "fleet_tag_summary.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iomanip>
#include <locale>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool IsAsciiWhitespace(unsigned char ch) {
  return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\v' ||
         ch == '\f';
}

bool IsControlByte(unsigned char ch) {
  return ch < 0x20U || ch == 0x7FU;
}

bool ContainsControlBytes(std::string_view sv) {
  for (const char ch : sv) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::string_view TrimAscii(std::string_view sv) {
  std::size_t start = 0;
  while (start < sv.size() &&
         IsAsciiWhitespace(static_cast<unsigned char>(sv[start]))) {
    ++start;
  }
  std::size_t end = sv.size();
  while (end > start &&
         IsAsciiWhitespace(static_cast<unsigned char>(sv[end - 1]))) {
    --end;
  }
  return sv.substr(start, end - start);
}

std::set<std::string> ParseTagsCsv(std::string_view tags_csv) {
  std::set<std::string> tags;
  if (tags_csv.empty()) {
    return tags;
  }
  std::size_t pos = 0;
  while (pos <= tags_csv.size()) {
    const std::size_t comma = tags_csv.find(',', pos);
    const std::string_view token =
        (comma == std::string_view::npos)
            ? tags_csv.substr(pos)
            : tags_csv.substr(pos, comma - pos);

    const std::string_view trimmed = TrimAscii(token);
    if (!trimmed.empty() && !ContainsControlBytes(trimmed)) {
      tags.emplace(trimmed);
    }

    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }
  return tags;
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
        if (IsControlByte(uch)) {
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
  double safe_value = std::isfinite(value) ? value : 0.0;
  if (safe_value > -0.005 && safe_value <= 0.0) {
    safe_value = 0.0;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

FleetTagSummary BuildFleetTagSummary(const ProfileStore& store,
                                     const ProfileMetaStore& meta_store) {
  FleetTagSummary summary{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    return summary;
  }

  std::map<std::string, std::size_t> tag_counts;

  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++summary.total_profiles;

    if (profile.id.empty() || ContainsControlBytes(profile.id)) {
      ++summary.untagged_profiles;
      continue;
    }

    const std::optional<ProfileMeta> meta = meta_store.GetMeta(profile.id);
    if (!meta.has_value()) {
      ++summary.untagged_profiles;
      continue;
    }

    const std::set<std::string> tags = ParseTagsCsv(meta->tags_csv);
    if (!tags.empty()) {
      ++summary.tagged_profiles;
      for (const auto& tag : tags) {
        ++tag_counts[tag];
      }
    } else {
      ++summary.untagged_profiles;
    }
  }

  if (summary.total_profiles == 0) {
    return summary;
  }

  summary.unique_tags = tag_counts.size();
  summary.tag_coverage_pct =
      (summary.total_profiles == 0)
          ? 0.0
          : (100.0 * static_cast<double>(summary.tagged_profiles) /
             static_cast<double>(summary.total_profiles));

  summary.top_tags.reserve(tag_counts.size());
  for (const auto& [tag, count] : tag_counts) {
    FleetTagBucket bucket{};
    bucket.tag = tag;
    bucket.count = count;
    bucket.percentage =
        (summary.total_profiles == 0)
            ? 0.0
            : (100.0 * static_cast<double>(count) /
               static_cast<double>(summary.total_profiles));
    summary.top_tags.push_back(std::move(bucket));
  }

  std::sort(summary.top_tags.begin(), summary.top_tags.end(),
            [](const FleetTagBucket& lhs, const FleetTagBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.tag < rhs.tag;
            });

  return summary;
}

std::string FleetTagSummaryToJson(const FleetTagSummary& summary) {
  std::string out;
  out.reserve(256 + summary.top_tags.size() * 64);

  out.append("{\"total_profiles\":");
  out.append(std::to_string(summary.total_profiles));
  out.append(",\"tagged_profiles\":");
  out.append(std::to_string(summary.tagged_profiles));
  out.append(",\"untagged_profiles\":");
  out.append(std::to_string(summary.untagged_profiles));
  out.append(",\"unique_tags\":");
  out.append(std::to_string(summary.unique_tags));
  out.append(",\"tag_coverage_pct\":");
  out.append(FormatFixedDouble(summary.tag_coverage_pct));
  out.append(",\"top_tags\":[");

  for (std::size_t i = 0; i < summary.top_tags.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const FleetTagBucket& bucket = summary.top_tags[i];
    out.append("{\"tag\":");
    AppendJsonEscaped(out, bucket.tag);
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
