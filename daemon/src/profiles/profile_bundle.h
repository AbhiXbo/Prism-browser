// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Deterministic Profile Bundle JSON Serializer & SHA-256 Digest

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "profile_store.h"
#include "profile_tags.h"

namespace prismd {

inline constexpr std::size_t kMaxProfileBundlePayloadBytes =
    std::size_t{64} * 1024 * 1024;
inline constexpr std::size_t kMaxBundleProfileIdBytes = 4096;

struct ProfileBundle {
  std::string json_payload;
  std::string sha256;
  bool ok = false;
  std::string error;
};

struct ProfileBundleValidationResult {
  bool ok = false;
  std::string error;
};

bool IsValidBundleProfileId(std::string_view profile_id);

bool IsValidBundlePayloadSize(std::string_view payload);

ProfileBundleValidationResult ValidateProfileBundlePayload(
    std::string_view json_payload);

ProfileBundle BuildProfileBundle(const ProfileRecord& profile,
                                 const std::optional<ProfileMeta>& meta);

}  // namespace prismd
