// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Shader, Canvas & WebAudio Coherence Status Inspector

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

struct ShaderCoherenceStatus {
  bool webgl2_precision_anchored = true;
  bool canvas_warmup_deterministic = true;
  bool webaudio_fft_floor_enforced = true;
  std::size_t total_anchors = 0;
  std::size_t d3d11_anchors = 0;
  std::size_t metal_anchors = 0;
  std::size_t vulkan_anchors = 0;
  std::size_t opengl_anchors = 0;
  std::size_t total_profiles = 0;
};

ShaderCoherenceStatus BuildShaderCoherenceStatus(
    const ProfileStore& store,
    const std::vector<AnchorSummary>& anchors);

std::string ShaderCoherenceStatusToJson(const ShaderCoherenceStatus& status);

}  // namespace prismd
