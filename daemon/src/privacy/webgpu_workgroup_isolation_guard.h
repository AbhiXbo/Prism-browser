// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU Workgroup Isolation Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebGpuWorkgroupIsolationGuardReport {
  bool workgroup_storage_bucketed = true;
  bool buffer_map_async_coarsened = true;
  bool adapter_feature_tier_masked = true;
  bool shader_uniform_vectors_clamped = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

WebGpuWorkgroupIsolationGuardReport BuildWebGpuWorkgroupIsolationGuard(
    const ProfileStore& store);

std::string WebGpuWorkgroupIsolationGuardToJson(
    const WebGpuWorkgroupIsolationGuardReport& report);

}  // namespace prismd
