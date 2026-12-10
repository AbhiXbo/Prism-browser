// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QUIC Initial Padding, HTTP/3 GREASE & Fetch Keepalive FPI Coherence Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct QuicGreaseCoherence {
  bool quic_initial_padded = true;
  bool http3_grease_anchored = true;
  bool fetch_keepalive_fpi_partitioned = true;
  std::size_t total_profiles = 0;
  std::size_t coherent_profiles = 0;
  double coherence_pct = 100.0;
};

QuicGreaseCoherence BuildQuicGreaseCoherence(const ProfileStore& store);

std::string QuicGreaseCoherenceToJson(const QuicGreaseCoherence& report);

}  // namespace prismd
