// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Record Validation Utilities

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

using HardwareAnchor = AnchorSummary;

inline constexpr std::size_t kMaxProfileIdLength = 128;
inline constexpr std::size_t kMaxProfileNameLength = 256;
inline constexpr std::size_t kMaxAnchorIdLength = 128;

struct ProfileValidationReport {
  bool valid = true;
  std::string profile_id;
  std::vector<std::string> errors;
  std::vector<std::string> warnings;
};

ProfileValidationReport ValidateProfileRecord(const ProfileRecord& profile,
                                              const std::vector<AnchorSummary>& anchors);

}  // namespace prismd
