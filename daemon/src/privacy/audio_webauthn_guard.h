// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Audio and WebAuthn Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct AudioWebAuthnGuardReport {
  bool biquad_coeff_deterministic = true;
  bool compressor_reduction_clamped = true;
  bool webauthn_prf_isolated = true;
  bool media_session_coarsened = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_coverage_pct = 100.0;
};

AudioWebAuthnGuardReport BuildAudioWebAuthnGuardReport(
    const ProfileStore& store);

std::string AudioWebAuthnGuardReportToJson(
    const AudioWebAuthnGuardReport& report);

}  // namespace prismd
