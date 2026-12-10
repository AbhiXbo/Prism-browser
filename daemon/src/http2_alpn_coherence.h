// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile HTTP/2 Window, TLS ALPN Order & SW Navigation Preload Coherence Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct Http2AlpnCoherence {
  bool http2_window_anchored = true;
  bool tls_alpn_order_valid = true;
  bool sw_nav_preload_fpi_gated = true;
  std::size_t total_profiles = 0;
  std::size_t coherent_profiles = 0;
  double coherence_pct = 100.0;
};

Http2AlpnCoherence BuildHttp2AlpnCoherence(const ProfileStore& store);

std::string Http2AlpnCoherenceToJson(const Http2AlpnCoherence& report);

}  // namespace prismd
