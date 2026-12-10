// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Tag & Group Usage Matrix Aggregator

#include "tag_matrix.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsAsciiWhitespace(unsigned char uc) {
  return uc == ' ' || uc == '\t' || uc == '\n' || uc == '\r' || uc == '\f' ||
         uc == '\v';
}

bool HasControlBytes(std::string_view sv) {
  for (const char c : sv) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc < 0x20U || uc == 0x7FU) {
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
    if (!trimmed.empty() && !HasControlBytes(trimmed)) {
      tags.emplace(trimmed);
    }

    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }
  return tags;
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

void AppendJsonEscaped(std::string& out, std::string_view s) {
  out.push_back('"');
  for (const char c : s) {
    switch (c) {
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
      default: {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x20U || uc == 0x7FU) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uc));
          out.append(buf);
        } else {
          out.push_back(c);
        }
        break;
      }
    }
  }
  out.push_back('"');
}

}  // namespace

TagUsageMatrix BuildTagUsageMatrix(const std::vector<ProfileRecord>& profiles,
                                   const ProfileMetaStore& meta_store) {
  TagUsageMatrix matrix{};
  if (profiles.empty()) {
    return matrix;
  }

  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++matrix.total_active_profiles;

    if (profile.id.empty() || HasControlBytes(profile.id)) {
      ++matrix.untagged_profiles;
      continue;
    }

    const std::optional<ProfileMeta> meta = meta_store.GetMeta(profile.id);
    if (!meta.has_value()) {
      ++matrix.untagged_profiles;
      continue;
    }

    const std::string_view group_name = TrimAscii(meta->group_name);
    if (!group_name.empty() && !HasControlBytes(group_name)) {
      ++matrix.by_group[std::string(group_name)];
    }

    const std::set<std::string> tags = ParseTagsCsv(meta->tags_csv);
    if (!tags.empty()) {
      ++matrix.tagged_profiles;
      for (const auto& tag : tags) {
        ++matrix.by_tag[tag];
      }
    } else {
      ++matrix.untagged_profiles;
    }
  }

  matrix.group_count = matrix.by_group.size();
  matrix.tag_count = matrix.by_tag.size();
  return matrix;
}

std::string TagUsageMatrixToJson(const TagUsageMatrix& matrix) {
  const std::size_t total_entries =
      (matrix.by_group.size() >
       std::numeric_limits<std::size_t>::max() - matrix.by_tag.size())
          ? std::numeric_limits<std::size_t>::max()
          : (matrix.by_group.size() + matrix.by_tag.size());

  std::string out;
  out.reserve(ComputeSafeReserve(160U, total_entries, 48U));

  out.append("{\"total_active_profiles\":");
  out.append(std::to_string(matrix.total_active_profiles));
  out.append(",\"tagged_profiles\":");
  out.append(std::to_string(matrix.tagged_profiles));
  out.append(",\"untagged_profiles\":");
  out.append(std::to_string(matrix.untagged_profiles));
  out.append(",\"group_count\":");
  out.append(std::to_string(matrix.group_count));
  out.append(",\"tag_count\":");
  out.append(std::to_string(matrix.tag_count));
  out.append(",\"by_group\":{");

  bool first_group = true;
  for (const auto& [group, count] : matrix.by_group) {
    if (!first_group) {
      out.push_back(',');
    }
    first_group = false;
    AppendJsonEscaped(out, group);
    out.push_back(':');
    out.append(std::to_string(count));
  }

  out.append("},\"by_tag\":{");

  bool first_tag = true;
  for (const auto& [tag, count] : matrix.by_tag) {
    if (!first_tag) {
      out.push_back(',');
    }
    first_tag = false;
    AppendJsonEscaped(out, tag);
    out.push_back(':');
    out.append(std::to_string(count));
  }

  out.append("}}");
  return out;
}

}  // namespace prismd
