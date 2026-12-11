// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Launch Readiness Matrix Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct FleetReadinessMatrix {
  std::size_t total_active_profiles = 0;
  std::size_t ready_profiles = 0;
  std::size_t blocked_profiles = 0;
  double readiness_pct = 100.0;
  std::map<std::string, std::size_t> blocker_counts;
  std::map<std::string, std::size_t> warning_counts;
  std::vector<std::string> blocked_profile_ids;
};

FleetReadinessMatrix BuildFleetReadinessMatrix(
    const ProfileStore& store,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors);

std::string FleetReadinessMatrixToJson(const FleetReadinessMatrix& matrix);

}  // namespace prismd
