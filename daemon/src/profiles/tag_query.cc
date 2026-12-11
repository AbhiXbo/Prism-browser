// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "tag_query.h"

#include <cctype>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

std::string_view TrimAscii(std::string_view sv) {
  std::size_t start = 0;
  while (start < sv.size() &&
         std::isspace(static_cast<unsigned char>(sv[start])) != 0) {
    ++start;
  }
  std::size_t end = sv.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(sv[end - 1])) != 0) {
    --end;
  }
  return sv.substr(start, end - start);
}

bool EqualsIgnoreCaseAscii(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    const int ca = std::tolower(static_cast<unsigned char>(a[i]));
    const int cb = std::tolower(static_cast<unsigned char>(b[i]));
    if (ca != cb) {
      return false;
    }
  }
  return true;
}

bool CsvContainsTagIgnoreCase(std::string_view tags_csv,
                              std::string_view target_tag) {
  std::size_t pos = 0;
  while (pos <= tags_csv.size()) {
    const std::size_t comma = tags_csv.find(',', pos);
    const std::string_view token =
        (comma == std::string_view::npos)
            ? tags_csv.substr(pos)
            : tags_csv.substr(pos, comma - pos);

    const std::string_view trimmed = TrimAscii(token);
    if (!trimmed.empty() && EqualsIgnoreCaseAscii(trimmed, target_tag)) {
      return true;
    }

    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }
  return false;
}

}  // namespace

std::vector<ProfileRecord> FilterProfilesByTag(const ProfileStore& profiles,
                                               const ProfileMetaStore& meta,
                                               const std::string& tag) {
  std::vector<ProfileRecord> matched;
  const std::string_view target = TrimAscii(tag);
  if (target.empty()) {
    return matched;
  }

  for (auto& profile : profiles.ListProfiles()) {
    if (profile.deleted) {
      continue;
    }
    const std::optional<ProfileMeta> record_meta = meta.GetMeta(profile.id);
    if (!record_meta.has_value()) {
      continue;
    }
    if (CsvContainsTagIgnoreCase(record_meta->tags_csv, target)) {
      matched.push_back(std::move(profile));
    }
  }
  return matched;
}

std::vector<ProfileRecord> FilterProfilesByGroup(const ProfileStore& profiles,
                                                 const ProfileMetaStore& meta,
                                                 const std::string& group) {
  std::vector<ProfileRecord> matched;
  const std::string_view target = TrimAscii(group);
  if (target.empty()) {
    return matched;
  }

  for (auto& profile : profiles.ListProfiles()) {
    if (profile.deleted) {
      continue;
    }
    const std::optional<ProfileMeta> record_meta = meta.GetMeta(profile.id);
    if (!record_meta.has_value()) {
      continue;
    }
    const std::string_view group_name = TrimAscii(record_meta->group_name);
    if (!group_name.empty() && EqualsIgnoreCaseAscii(group_name, target)) {
      matched.push_back(std::move(profile));
    }
  }
  return matched;
}

}  // namespace prismd
