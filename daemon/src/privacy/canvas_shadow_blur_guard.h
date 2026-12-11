// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Canvas Shadow Blur, WebGPU Texture Format, Font &
// WebGL2 Guard Inspector

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

inline constexpr double kCanvasShadowBlurMaxPxMin = 0.0;
inline constexpr double kCanvasShadowBlurMaxPxMax = 64.0;
inline constexpr double kCanvasShadowBlurMaxPxDefault = 64.0;

struct CanvasShadowBlurProfileAudit {
  std::string profile_id;
  std::string name;
  std::string os_family;
  bool anchored = false;
  bool canvas_shadow_blur_quantized = true;
  double canvas_shadow_blur_max_px = kCanvasShadowBlurMaxPxDefault;
  bool webgpu_texture_format_tier_clamped = true;
  bool font_synthesis_small_caps_anchored = true;
  bool webgl2_draw_buffers_anchored = true;
  bool guarded = false;
};

struct CanvasShadowBlurGuardReport {
  bool canvas_shadow_blur_quantized = true;
  double canvas_shadow_blur_max_px = kCanvasShadowBlurMaxPxDefault;
  bool webgpu_texture_format_tier_clamped = true;
  bool font_synthesis_small_caps_anchored = true;
  bool webgl2_draw_buffers_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
  std::vector<CanvasShadowBlurProfileAudit> profiles;

  std::string ToJson() const;
};

CanvasShadowBlurGuardReport BuildCanvasShadowBlurGuard(
    const std::vector<ProfileRecord>& profiles);

std::string CanvasShadowBlurGuardToJson(
    const CanvasShadowBlurGuardReport& report);

}  // namespace prismd
