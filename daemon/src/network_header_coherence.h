// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Network Header Coherence Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct NetworkHeaderCoherence {
  bool accept_language_rfp_normalized = true;
  bool referer_strict_trimmed = true;
  bool client_hints_os_coherent = true;
  bool websocket_sse_fpi_isolated = true;
  std::size_t total_profiles = 0;
  std::size_t coherent_profiles = 0;
  double coherence_coverage_pct = 100.0;
};

NetworkHeaderCoherence BuildNetworkHeaderCoherence(const ProfileStore& store);

std::string NetworkHeaderCoherenceToJson(const NetworkHeaderCoherence& report);

}  // namespace prismd
