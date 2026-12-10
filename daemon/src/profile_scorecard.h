// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile Scorecard Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct ScorecardEntry {
  std::string profile_id;
  std::string name;
  int score = 100;
  std::string grade = "A";
};

struct FleetScorecard {
  std::size_t total_active_profiles = 0;
  double average_score = 100.0;
  std::map<std::string, std::size_t> grade_distribution;
  std::vector<ScorecardEntry> top_profiles;
  std::vector<ScorecardEntry> needs_attention;
};

FleetScorecard BuildFleetScorecard(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors);

std::string FleetScorecardToJson(const FleetScorecard& card);

}  // namespace prismd
