// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Capacity & Headroom Analyzer

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct FleetCapacityReport {
  std::size_t active_profiles = 0;
  std::size_t max_profiles = 250;
  std::size_t profile_headroom = 250;
  std::size_t active_relays = 0;
  std::size_t max_relays = 100;
  std::size_t relay_headroom = 100;
  std::size_t total_snapshots = 0;
  std::size_t total_anchors = 0;
  std::size_t unused_anchors = 0;
  bool saturated = false;
};

FleetCapacityReport ComputeFleetCapacity(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors,
    std::size_t max_profiles = 250,
    std::size_t max_relays = 100);

std::string FleetCapacityToJson(const FleetCapacityReport& report);

}  // namespace prismd
