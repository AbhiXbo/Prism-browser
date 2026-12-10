// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Launch Preflight Checker

#pragma once

#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct PreflightCheck {
  std::string code;
  std::string severity;
  std::string message;
};

struct LaunchPreflightReport {
  std::string profile_id;
  std::string profile_name;
  std::string anchor_id;
  std::string engine_flavor;
  bool ready = true;
  bool anchor_found = false;
  bool relay_active = false;
  bool engine_registered = false;
  std::vector<PreflightCheck> blockers;
  std::vector<PreflightCheck> warnings;
};

LaunchPreflightReport RunLaunchPreflight(
    const ProfileRecord& profile,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    bool engine_registered);

std::string LaunchPreflightToJson(const LaunchPreflightReport& report);

}  // namespace prismd
