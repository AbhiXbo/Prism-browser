// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Health Score Calculator

#pragma once

#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct HealthFactor {
  std::string code;
  int delta = 0;
  std::string detail;
};

struct ProfileHealthScore {
  std::string profile_id;
  std::string profile_name;
  int score = 100;
  std::string grade = "A";
  bool anchor_valid = false;
  bool relay_active = false;
  bool has_snapshot = false;
  bool engine_registered = false;
  std::vector<HealthFactor> factors;
};

ProfileHealthScore ComputeProfileHealthScore(
    const ProfileRecord& profile,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    const std::vector<SnapshotRecord>& snapshots,
    bool engine_registered);

std::string ProfileHealthScoreToJson(const ProfileHealthScore& report);

}  // namespace prismd
