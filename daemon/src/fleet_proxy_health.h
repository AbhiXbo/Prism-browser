// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Proxy Health Evaluator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct ProfileProxyHealthEntry {
  std::string profile_id;
  std::string name;
  bool has_proxy = false;
  bool relay_active = false;
  std::string status;  // "active", "inactive", or "direct"
};

struct FleetProxyHealth {
  std::size_t total_profiles = 0;
  std::size_t profiles_with_proxy = 0;
  std::size_t profiles_with_active_relay = 0;
  std::size_t profiles_with_inactive_relay = 0;
  std::size_t direct_profiles = 0;
  double active_relay_coverage_pct = 0.0;
  std::vector<ProfileProxyHealthEntry> profiles;
};

FleetProxyHealth BuildFleetProxyHealth(const ProfileStore& store,
                                       const ProxyRelayManager& relays);

std::string FleetProxyHealthToJson(const FleetProxyHealth& health);

}  // namespace prismd
