// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Capacity & Headroom Analyzer

#include "fleet_capacity.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "snapshot_ops.h"

namespace prismd {

FleetCapacityReport ComputeFleetCapacity(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors,
    std::size_t max_profiles,
    std::size_t max_relays) {
  FleetCapacityReport report;
  report.max_profiles = max_profiles;
  report.max_relays = max_relays;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  std::unordered_set<std::string_view> used_anchor_ids;
  used_anchor_ids.reserve(profiles.size());

  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++report.active_profiles;
    if (!profile.anchor_id.empty()) {
      used_anchor_ids.insert(profile.anchor_id);
    }
  }

  report.active_relays = relays.ListRelays().size();
  report.total_snapshots = CountTotalSnapshots(snapshots, store);
  report.total_anchors = anchors.size();

  for (const AnchorSummary& anchor : anchors) {
    if (anchor.anchor_id.empty() ||
        used_anchor_ids.find(anchor.anchor_id) == used_anchor_ids.end()) {
      ++report.unused_anchors;
    }
  }

  report.profile_headroom = (max_profiles > report.active_profiles)
                                ? (max_profiles - report.active_profiles)
                                : 0;
  report.relay_headroom = (max_relays > report.active_relays)
                              ? (max_relays - report.active_relays)
                              : 0;
  report.saturated = (report.active_profiles >= max_profiles ||
                      report.active_relays >= max_relays);

  return report;
}

std::string FleetCapacityToJson(const FleetCapacityReport& report) {
  std::string out;
  out.reserve(256);

  out.append("{\"active_profiles\":");
  out.append(std::to_string(report.active_profiles));
  out.append(",\"max_profiles\":");
  out.append(std::to_string(report.max_profiles));
  out.append(",\"profile_headroom\":");
  out.append(std::to_string(report.profile_headroom));
  out.append(",\"active_relays\":");
  out.append(std::to_string(report.active_relays));
  out.append(",\"max_relays\":");
  out.append(std::to_string(report.max_relays));
  out.append(",\"relay_headroom\":");
  out.append(std::to_string(report.relay_headroom));
  out.append(",\"total_snapshots\":");
  out.append(std::to_string(report.total_snapshots));
  out.append(",\"total_anchors\":");
  out.append(std::to_string(report.total_anchors));
  out.append(",\"unused_anchors\":");
  out.append(std::to_string(report.unused_anchors));
  out.append(",\"saturated\":");
  out.append(report.saturated ? "true" : "false");
  out.push_back('}');

  return out;
}

}  // namespace prismd
