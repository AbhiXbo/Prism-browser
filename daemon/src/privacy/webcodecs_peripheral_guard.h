// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebCodecs and Peripheral API Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebCodecsPeripheralGuard {
  bool webcodecs_concurrency_clamped = true;
  int max_concurrent_decoders = 4;
  bool peripheral_apis_blocked_by_default = true;
  bool bluetooth_discovery_suppressed = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_coverage_pct = 100.0;
};

WebCodecsPeripheralGuard BuildWebCodecsPeripheralGuard(
    const ProfileStore& store);

std::string WebCodecsPeripheralGuardToJson(
    const WebCodecsPeripheralGuard& report);

}  // namespace prismd
