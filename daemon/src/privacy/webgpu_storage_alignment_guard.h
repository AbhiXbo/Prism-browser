// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU Storage Alignment Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebGpuStorageAlignmentGuardReport {
  bool storage_buffer_alignment_tiered = true;
  bool uniform_buffer_alignment_anchored = true;
  bool bind_group_layout_masked = true;
  bool dynamic_offset_granularity_fixed = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

WebGpuStorageAlignmentGuardReport BuildWebGpuStorageAlignmentGuard(
    const ProfileStore& store);

std::string WebGpuStorageAlignmentGuardToJson(
    const WebGpuStorageAlignmentGuardReport& report);

}  // namespace prismd
