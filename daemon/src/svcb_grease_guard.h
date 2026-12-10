// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile SVCB/ECH Retry & HTTP/3 GREASE Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct SvcbGreaseGuard {
  bool svcb_ech_retry_partitioned = true;
  bool http3_grease_seeded = true;
  bool periodic_bg_sync_gated = true;
  std::size_t total_profiles = 0;
  std::size_t protected_profiles = 0;
  double protection_pct = 100.0;
};

SvcbGreaseGuard BuildSvcbGreaseGuard(const ProfileStore& store);

std::string SvcbGreaseGuardToJson(const SvcbGreaseGuard& report);

}  // namespace prismd
