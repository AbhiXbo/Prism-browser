// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile search and engine filtering helpers

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

inline constexpr std::size_t kMaxProfileSearchQueryBytes = 256;

std::vector<ProfileRecord> FilterProfiles(const std::vector<ProfileRecord>& input,
                                          const std::string& search_query,
                                          const std::string& engine_filter);

}  // namespace prismd
