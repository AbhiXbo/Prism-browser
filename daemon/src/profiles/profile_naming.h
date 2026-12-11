// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Naming Validation, Slug Generation & Uniqueness Checks

#pragma once

#include <string>

#include "profile_store.h"

namespace prismd {

struct NameCheckResult {
  bool valid = false;
  bool available = false;
  std::string normalized_name;
  std::string slug;
  std::string reason;
};

NameCheckResult CheckProfileName(const ProfileStore& store,
                                 const std::string& proposed_name);

}  // namespace prismd
