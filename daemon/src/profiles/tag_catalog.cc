// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "tag_catalog.h"

#include <cctype>
#include <set>
#include <string>
#include <string_view>

namespace prismd {

namespace {

std::string NormalizeTag(std::string_view raw) {
  std::size_t start = 0;
  while (start < raw.size() &&
         std::isspace(static_cast<unsigned char>(raw[start])) != 0) {
    ++start;
  }

  std::size_t end = raw.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(raw[end - 1])) != 0) {
    --end;
  }

  std::string out;
  out.reserve(end - start);
  for (std::size_t i = start; i < end; ++i) {
    out.push_back(static_cast<char>(
        std::tolower(static_cast<unsigned char>(raw[i]))));
  }
  return out;
}

std::set<std::string> ParseNormalizedTags(std::string_view tags_csv) {
  std::set<std::string> tags;
  std::size_t pos = 0;
  while (pos <= tags_csv.size()) {
    const std::size_t comma = tags_csv.find(',', pos);
    const std::string_view token =
        (comma == std::string_view::npos)
            ? tags_csv.substr(pos)
            : tags_csv.substr(pos, comma - pos);

    std::string normalized = NormalizeTag(token);
    if (!normalized.empty()) {
      tags.insert(std::move(normalized));
    }

    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }
  return tags;
}

}  // namespace

TagCatalog BuildTagCatalog(const ProfileStore& profiles,
                           const ProfileMetaStore& meta) {
  TagCatalog catalog;

  for (const auto& profile : profiles.ListProfiles()) {
    if (profile.deleted) {
      continue;
    }
    const auto opt_meta = meta.GetMeta(profile.id);
    if (!opt_meta.has_value()) {
      continue;
    }

    const ProfileMeta& record = *opt_meta;
    const std::set<std::string> tags = ParseNormalizedTags(record.tags_csv);
    const bool has_meta = !record.group_name.empty() || !tags.empty() ||
                          !record.notes.empty();
    if (!has_meta) {
      continue;
    }

    ++catalog.total_profiles_with_meta;

    if (!record.group_name.empty()) {
      ++catalog.group_counts[record.group_name];
    }

    for (const auto& tag : tags) {
      ++catalog.tag_counts[tag];
    }
  }

  return catalog;
}

}  // namespace prismd
