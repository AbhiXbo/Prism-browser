// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QUIC Spin Bit, HTTP/2 SETTINGS Order & Early Hints FPI Guard

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct QuicSpinbitSettingsGuard {
  bool quic_spin_bit_zeroed = true;
  bool http2_settings_order_valid = true;
  bool early_hints_fpi_partitioned = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
};

QuicSpinbitSettingsGuard BuildQuicSpinbitSettingsGuard(
    const ProfileStore& store);

std::string QuicSpinbitSettingsGuardToJson(
    const QuicSpinbitSettingsGuard& report);

}  // namespace prismd
