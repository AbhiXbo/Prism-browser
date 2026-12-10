// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Health Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct FleetHealthBucket {
  std::string status;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct FleetHealthSummary {
  std::size_t total_profiles = 0;
  std::size_t healthy_profiles = 0;
  std::size_t warning_profiles = 0;
  std::size_t critical_profiles = 0;
  double average_health_score = 0.0;
  std::string fleet_grade;
  std::vector<FleetHealthBucket> status_buckets;
};

FleetHealthSummary BuildFleetHealthSummary(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors);

std::string FleetHealthSummaryToJson(const FleetHealthSummary& summary);

}  // namespace prismd
