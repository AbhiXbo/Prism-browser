// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGL2 Uniform Block, WebGPU Compute Workgroup,
// Canvas ImageBitmap Color Space & Font Stretch Family Guard Inspector

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

inline constexpr std::uint32_t kWebGl2MaxUniformBlockSizeBytesMin = 16384U;
inline constexpr std::uint32_t kWebGl2MaxUniformBlockSizeBytesMax = 65536U;
inline constexpr std::uint32_t kWebGl2MaxUniformBlockSizeBytesDefault = 65536U;
inline constexpr std::uint32_t kWebGl2UniformBlockSizeAlignmentBytes = 16U;

struct WebGl2UniformBlockProfileAudit {
  std::string profile_id;
  std::string name;
  std::string os_family;
  bool anchored = false;
  std::uint32_t webgl2_max_uniform_block_size_bytes =
      kWebGl2MaxUniformBlockSizeBytesDefault;
  bool webgpu_compute_workgroup_invocations_clamped = true;
  bool canvas_image_bitmap_color_space_anchored = true;
  bool font_stretch_family_anchored = true;
  bool guarded = false;
};

struct WebGl2UniformBlockGuardReport {
  std::uint32_t webgl2_max_uniform_block_size_bytes =
      kWebGl2MaxUniformBlockSizeBytesDefault;
  bool webgpu_compute_workgroup_invocations_clamped = true;
  bool canvas_image_bitmap_color_space_anchored = true;
  bool font_stretch_family_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
  std::vector<WebGl2UniformBlockProfileAudit> profiles;

  std::string ToJson() const;
};

WebGl2UniformBlockGuardReport BuildWebGl2UniformBlockGuard(
    const std::vector<ProfileRecord>& profiles);

std::string WebGl2UniformBlockGuardToJson(
    const WebGl2UniformBlockGuardReport& report);

}  // namespace prismd
