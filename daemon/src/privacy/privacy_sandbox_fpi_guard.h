// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Privacy Sandbox & First-Party Isolation Guard

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct PrivacySandboxFpiGuard {
  bool topics_api_disabled = true;
  bool fenced_frames_fpi_gated = true;
  bool trust_tokens_disabled = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
};

PrivacySandboxFpiGuard BuildPrivacySandboxFpiGuard(
    const ProfileStore& store);

std::string PrivacySandboxFpiGuardToJson(
    const PrivacySandboxFpiGuard& report);

}  // namespace prismd
