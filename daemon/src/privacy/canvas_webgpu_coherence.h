// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Canvas and WebGPU Coherence Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct CanvasWebGpuCoherence {
  bool color_space_anchored = true;
  bool png_filter_deterministic = true;
  bool webgpu_timestamp_coarsened = true;
  int webgpu_timestamp_bucket_us = 100;
  bool preferred_canvas_format_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t coherent_profiles = 0;
  double coherence_coverage_pct = 100.0;
};

CanvasWebGpuCoherence BuildCanvasWebGpuCoherence(const ProfileStore& store);

std::string CanvasWebGpuCoherenceToJson(const CanvasWebGpuCoherence& report);

}  // namespace prismd
