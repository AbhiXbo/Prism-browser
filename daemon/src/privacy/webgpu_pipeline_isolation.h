// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU Pipeline Isolation Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebgpuPipelineIsolation {
  bool pipeline_cache_partitioned = true;
  bool wgsl_f32_deterministic = true;
  bool shader_warmup_isolated = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_profiles = 0;
  double isolation_pct = 100.0;
};

WebgpuPipelineIsolation BuildWebgpuPipelineIsolation(const ProfileStore& store);

std::string WebgpuPipelineIsolationToJson(
    const WebgpuPipelineIsolation& report);

}  // namespace prismd
