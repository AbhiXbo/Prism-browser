// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "profile_ops.h"

namespace prismd {

std::optional<ProfileRecord> CloneProfileRecord(ProfileStore& store,
                                                const std::string& source_id,
                                                const std::string& new_name) {
  const std::optional<ProfileRecord> src = store.GetProfile(source_id);
  if (!src.has_value()) {
    return std::nullopt;
  }

  const std::string final_name =
      new_name.empty() ? (src->name + " (Clone)") : new_name;
  return store.CreateProfile(final_name, src->anchor_id, src->engine_flavor);
}

}  // namespace prismd
