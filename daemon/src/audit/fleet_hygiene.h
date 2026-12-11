// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Hygiene Score Calculator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct FleetHygieneReport {
  int score = 100;
  std::string grade = "A";
  std::size_t total_profiles = 0;
  std::size_t valid_anchor_profiles = 0;
  std::size_t proxied_profiles = 0;
  bool audit_chain_valid = true;
  std::vector<std::string> recommendations;
};

FleetHygieneReport ComputeFleetHygieneScore(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    bool audit_chain_valid);

std::string FleetHygieneToJson(const FleetHygieneReport& report);

}  // namespace prismd
