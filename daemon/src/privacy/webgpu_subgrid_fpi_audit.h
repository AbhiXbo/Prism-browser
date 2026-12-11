// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU Workgroup, CSS Subgrid Blur, FPI Storage
// Interest & WebRTC ICE RTT Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebGpuSubgridFpiAuditReport {
  bool webgpu_workgroup_anchored = true;
  bool css_subgrid_blur_coherent = true;
  bool fpi_storage_interest_isolated = true;
  bool webrtc_ice_rtt_coarsened = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

WebGpuSubgridFpiAuditReport BuildWebGpuSubgridFpiAudit(
    const ProfileStore& store);

std::string WebGpuSubgridFpiAuditToJson(
    const WebGpuSubgridFpiAuditReport& report);

}  // namespace prismd
