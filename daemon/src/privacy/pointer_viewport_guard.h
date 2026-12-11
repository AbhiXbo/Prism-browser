// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Pointer Lock, Visual Viewport, HDR Dynamic Range, and IndexedDB FPI Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct PointerViewportGuard {
  bool pointer_lock_coarsened = true;
  bool visual_viewport_letterboxed = true;
  bool hdr_dynamic_range_anchored = true;
  bool indexeddb_fpi_bucketed = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
};

PointerViewportGuard BuildPointerViewportGuard(const ProfileStore& store);

std::string PointerViewportGuardToJson(const PointerViewportGuard& report);

}  // namespace prismd
