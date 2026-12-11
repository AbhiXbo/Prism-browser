// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Summary Aggregation

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "process_launcher.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct FleetSummary {
  std::size_t total_profiles = 0;
  std::size_t running_profiles = 0;
  std::size_t active_relays = 0;
  std::size_t total_snapshots = 0;
  std::map<std::string, std::size_t> by_engine_flavor;
  std::map<std::string, std::size_t> by_anchor_id;
};

FleetSummary SummarizeFleet(const ProfileStore& profiles,
                            const SnapshotStore& snapshots,
                            const ProxyRelayManager& relays,
                            const ProcessLauncher& launcher);

}  // namespace prismd
