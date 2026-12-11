// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Record Comparison Utilities

#pragma once

#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct ProfileDiff {
  std::string profile_a_id;
  std::string profile_b_id;
  bool identical = true;
  std::vector<std::string> changed_fields;
};

ProfileDiff CompareProfiles(const ProfileRecord& a, const ProfileRecord& b);

}  // namespace prismd
