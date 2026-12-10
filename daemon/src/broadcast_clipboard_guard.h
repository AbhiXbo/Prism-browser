// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile BroadcastChannel FPI, Clipboard Custom Format, Canvas ColorSpace, and Fullscreen Letterbox Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct BroadcastClipboardGuard {
  bool broadcast_channel_fpi_isolated = true;
  bool clipboard_custom_format_guarded = true;
  bool canvas_colorspace_anchored = true;
  bool fullscreen_letterbox_clamped = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_profiles = 0;
  double isolation_pct = 100.0;
};

BroadcastClipboardGuard BuildBroadcastClipboardGuard(const ProfileStore& store);

std::string BroadcastClipboardGuardToJson(const BroadcastClipboardGuard& report);

}  // namespace prismd
