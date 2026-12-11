// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Launch Policy Engine

#pragma once

#include <string>
#include <vector>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct PolicyCheckResult {
  bool launch_allowed = false;
  bool verified_engine_present = false;
  bool proxy_relay_active = false;
  std::vector<std::string> warnings;
  std::vector<std::string> blockers;
};

PolicyCheckResult EvaluateLaunchPolicy(const ProfileRecord& profile,
                                       const ProfileStore& store,
                                       const ProxyRelayManager& relays);

}  // namespace prismd
