// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU, ICE Jitter & Font Anchoring Guard Inspector

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "profile_store.h"

namespace prismd {

inline constexpr std::uint32_t kWebGpuBindGroupsVertexBuffersTierLow = 24U;
inline constexpr std::uint32_t kWebGpuBindGroupsVertexBuffersTierHigh = 32U;
inline constexpr double kWebRtcIceJitterQuantumMs = 2.0;

struct WebGpuIceJitterGuardReport {
  bool webgpu_bind_groups_vertex_buffers_clamped = true;
  std::uint32_t webgpu_bind_groups_vertex_buffers_tier =
      kWebGpuBindGroupsVertexBuffersTierLow;
  bool webrtc_ice_rtt_jitter_coarsened = true;
  double webrtc_ice_jitter_quantum_ms = kWebRtcIceJitterQuantumMs;
  bool canvas_image_smoothing_quality_normalized = true;
  bool bundled_font_stretch_optical_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

WebGpuIceJitterGuardReport BuildWebGpuIceJitterGuard(const ProfileStore& store);

std::string WebGpuIceJitterGuardToJson(
    const WebGpuIceJitterGuardReport& report);

}  // namespace prismd
