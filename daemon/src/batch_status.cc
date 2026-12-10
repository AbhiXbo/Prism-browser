// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "batch_status.h"

#include <unordered_set>
#include <utility>

namespace prismd {

std::vector<ProfileStatusRow> BuildBatchStatus(const ProfileStore& profiles,
                                               const ProcessLauncher& launcher,
                                               const ProxyRelayManager& relays,
                                               const ProfileMetaStore& meta) {
  const auto profile_list = profiles.ListProfiles();

  // ProcessLauncher::ListRunning() reaps exited child PIDs before snapshotting
  // and is therefore non-const; cast away constness to query the live set.
  const auto running_list =
      const_cast<ProcessLauncher&>(launcher).ListRunning();
  std::unordered_set<std::string> running_ids;
  running_ids.reserve(running_list.size());
  for (const auto& proc : running_list) {
    running_ids.insert(proc.profile_id);
  }

  const auto relay_list = relays.ListRelays();
  std::unordered_set<std::string> relay_ids;
  relay_ids.reserve(relay_list.size());
  for (const auto& relay : relay_list) {
    relay_ids.insert(relay.profile_id);
  }

  std::vector<ProfileStatusRow> rows;
  rows.reserve(profile_list.size());
  for (const auto& rec : profile_list) {
    ProfileStatusRow row;
    row.profile_id = rec.id;
    row.name = rec.name;
    row.anchor_id = rec.anchor_id;
    row.engine_flavor = rec.engine_flavor;
    row.running = running_ids.contains(rec.id);
    row.relay_active = relay_ids.contains(rec.id);
    if (const auto profile_meta = meta.GetMeta(rec.id);
        profile_meta.has_value()) {
      row.group_name = profile_meta->group_name;
    }
    rows.push_back(std::move(row));
  }

  return rows;
}

}  // namespace prismd
