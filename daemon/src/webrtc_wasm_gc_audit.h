// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebRTC Encoded Transform, Wasm GC, WebAudio HRTF &
// Intl.DisplayNames Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebRtcWasmGcAudit {
  bool webrtc_encoded_transform_coarsened = true;
  bool wasm_gc_timing_clamped = true;
  bool webaudio_hrtf_anchored = true;
  bool intl_display_names_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

WebRtcWasmGcAudit BuildWebRtcWasmGcAudit(const ProfileStore& store);

std::string WebRtcWasmGcAuditToJson(const WebRtcWasmGcAudit& report);

}  // namespace prismd
