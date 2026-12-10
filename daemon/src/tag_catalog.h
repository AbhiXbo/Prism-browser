// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Tag & Group Catalog Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "profile_store.h"
#include "profile_tags.h"

namespace prismd {

struct TagCatalog {
  std::size_t total_profiles_with_meta = 0;
  std::map<std::string, std::size_t> tag_counts;
  std::map<std::string, std::size_t> group_counts;
};

TagCatalog BuildTagCatalog(const ProfileStore& profiles,
                           const ProfileMetaStore& meta);

}  // namespace prismd
