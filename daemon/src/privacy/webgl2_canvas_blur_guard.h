// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGL2 & Canvas Blur Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebGl2CanvasBlurGuardReport {
  bool canvas_blur_kernel_deterministic = true;
  bool webgpu_vertex_stride_clamped = true;
  bool variable_font_axis_anchored = true;
  bool webgl2_color_attachments_clamped = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

WebGl2CanvasBlurGuardReport BuildWebGl2CanvasBlurGuard(
    const ProfileStore& store);

std::string WebGl2CanvasBlurGuardToJson(
    const WebGl2CanvasBlurGuardReport& report);

}  // namespace prismd
