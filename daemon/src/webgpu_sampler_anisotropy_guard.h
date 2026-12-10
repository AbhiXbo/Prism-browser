// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU Sampler Anisotropy, WebGL2 & Font Guard Inspector

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

inline constexpr std::uint32_t kWebGpuMaxAnisotropyCapMin = 1U;
inline constexpr std::uint32_t kWebGpuMaxAnisotropyCapMax = 4U;
inline constexpr std::uint32_t kWebGpuMaxAnisotropyCapDefault = 4U;

struct WebGpuSamplerAnisotropyGuardReport {
  bool webgpu_sampler_anisotropy_clamped = true;
  std::uint32_t webgpu_max_anisotropy_cap = kWebGpuMaxAnisotropyCapDefault;
  bool webgl2_shader_precision_normalized = true;
  bool canvas_text_rendering_anchored = true;
  bool bundled_font_optical_sizing_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

WebGpuSamplerAnisotropyGuardReport BuildWebGpuSamplerAnisotropyGuard(
    const std::vector<ProfileRecord>& profiles);

std::string WebGpuSamplerAnisotropyGuardToJson(
    const WebGpuSamplerAnisotropyGuardReport& report);

}  // namespace prismd
