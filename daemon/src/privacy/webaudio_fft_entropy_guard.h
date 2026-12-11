// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebAudio FFT Entropy Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct WebAudioFftEntropyGuardReport {
  bool fft_bin_db_clamped = true;
  bool biquad_response_deterministic = true;
  bool offline_context_noise_seeded = true;
  bool sample_rate_os_coherent = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

WebAudioFftEntropyGuardReport BuildWebAudioFftEntropyGuard(
    const ProfileStore& store);

std::string WebAudioFftEntropyGuardToJson(
    const WebAudioFftEntropyGuardReport& report);

}  // namespace prismd
