// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Summary Aggregation

#include "fleet_summary.h"

#include <vector>

#include "snapshot_ops.h"

namespace prismd {

FleetSummary SummarizeFleet(const ProfileStore& profiles,
                            const SnapshotStore& snapshots,
                            const ProxyRelayManager& relays,
                            const ProcessLauncher& launcher) {
  FleetSummary summary;

  const std::vector<ProfileRecord> all_profiles = profiles.ListProfiles();
  summary.total_profiles = all_profiles.size();

  for (const auto& profile : all_profiles) {
    ++summary.by_engine_flavor[profile.engine_flavor];
    ++summary.by_anchor_id[profile.anchor_id];
  }

  // ProcessLauncher::ListRunning() is non-const because it reaps exited
  // children before returning the active process list.
  summary.running_profiles =
      const_cast<ProcessLauncher&>(launcher).ListRunning().size();
  summary.active_relays = relays.ListRelays().size();
  summary.total_snapshots = CountTotalSnapshots(snapshots, profiles);

  return summary;
}

}  // namespace prismd
