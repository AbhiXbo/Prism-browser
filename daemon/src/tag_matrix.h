// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Tag & Group Usage Matrix Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "profile_store.h"
#include "profile_tags.h"

namespace prismd {

struct TagUsageMatrix {
  std::size_t total_active_profiles = 0;
  std::size_t tagged_profiles = 0;
  std::size_t untagged_profiles = 0;
  std::size_t group_count = 0;
  std::size_t tag_count = 0;
  std::map<std::string, std::size_t> by_group;
  std::map<std::string, std::size_t> by_tag;
};

TagUsageMatrix BuildTagUsageMatrix(const std::vector<ProfileRecord>& profiles,
                                   const ProfileMetaStore& meta_store);

std::string TagUsageMatrixToJson(const TagUsageMatrix& matrix);

}  // namespace prismd
