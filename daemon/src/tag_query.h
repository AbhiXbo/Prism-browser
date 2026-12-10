// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Case-Insensitive Profile Tag & Group Query Helpers

#pragma once

#include <string>
#include <vector>

#include "profile_store.h"
#include "profile_tags.h"

namespace prismd {

std::vector<ProfileRecord> FilterProfilesByTag(const ProfileStore& profiles,
                                               const ProfileMetaStore& meta,
                                               const std::string& tag);

std::vector<ProfileRecord> FilterProfilesByGroup(const ProfileStore& profiles,
                                                 const ProfileMetaStore& meta,
                                                 const std::string& group);

}  // namespace prismd
