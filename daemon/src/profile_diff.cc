// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Record Comparison Utilities

#include "profile_diff.h"

namespace prismd {

ProfileDiff CompareProfiles(const ProfileRecord& a, const ProfileRecord& b) {
  ProfileDiff diff;
  diff.profile_a_id = a.id;
  diff.profile_b_id = b.id;

  if (a.name != b.name) {
    diff.changed_fields.emplace_back("name");
  }
  if (a.anchor_id != b.anchor_id) {
    diff.changed_fields.emplace_back("anchor_id");
  }
  if (a.engine_flavor != b.engine_flavor) {
    diff.changed_fields.emplace_back("engine_flavor");
  }

  diff.identical = diff.changed_fields.empty();
  return diff;
}

}  // namespace prismd
