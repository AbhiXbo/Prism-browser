// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile Sync Readiness Status Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct ProfileSyncStatusEntry {
  std::string profile_id;
  std::string name;
  std::size_t snapshot_count = 0;
  bool has_snapshot = false;
  bool has_proxy = false;
  bool sync_ready = false;
  std::string reason;
};

struct FleetSyncStatus {
  std::size_t total_profiles = 0;
  std::size_t sync_ready_count = 0;
  std::size_t needs_snapshot_count = 0;
  std::size_t total_snapshots = 0;
  std::size_t recent_sync_audit_events = 0;
  double sync_readiness_pct = 0.0;
  std::vector<ProfileSyncStatusEntry> profiles;
};

FleetSyncStatus BuildFleetSyncStatus(const ProfileStore& store,
                                     const SnapshotStore& snapshots,
                                     const AuditLedger& ledger);

std::string FleetSyncStatusToJson(const FleetSyncStatus& status);

}  // namespace prismd
