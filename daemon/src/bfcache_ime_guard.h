// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile BFCache, Prerender FPI, IME Bounds, and Virtual Keyboard Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct BfcacheImeGuard {
  bool bfcache_cross_site_evicted = true;
  bool prerender_fpi_guarded = true;
  bool ime_bounds_letterboxed = true;
  bool virtual_keyboard_clamped = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
};

BfcacheImeGuard BuildBfcacheImeGuard(const ProfileStore& store);

std::string BfcacheImeGuardToJson(const BfcacheImeGuard& report);

}  // namespace prismd
