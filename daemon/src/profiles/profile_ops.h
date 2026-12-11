// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Operations (Isolated Profile Cloning)

#pragma once

#include <optional>
#include <string>

#include "profile_store.h"

namespace prismd {

std::optional<ProfileRecord> CloneProfileRecord(ProfileStore& store,
                                                const std::string& source_id,
                                                const std::string& new_name = "");

}  // namespace prismd
