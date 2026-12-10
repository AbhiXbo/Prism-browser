// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Wasm Memory Pages, Bundled Font Visibility, Storage Texture Format, and Scrollend Timing Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WasmFontVisibilityGuard {
  bool wasm_memory_pages_clamped = true;
  bool bundled_font_visibility_enforced = true;
  bool storage_texture_format_anchored = true;
  bool scrollend_timing_coarsened = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
};

WasmFontVisibilityGuard BuildWasmFontVisibilityGuard(const ProfileStore& store);

std::string WasmFontVisibilityGuardToJson(
    const WasmFontVisibilityGuard& report);

}  // namespace prismd
