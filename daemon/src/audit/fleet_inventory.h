// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Inventory Report Builder & JSON Serializer

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "proxy_relay.h"

namespace prismd {

struct FleetInventoryItem {
  std::string profile_id;
  std::string name;
  std::string anchor_id;
  bool anchor_valid = false;
  std::string engine_flavor;
  std::string group_name;
  std::size_t snapshot_count = 0;
  bool relay_active = false;
};

struct FleetInventoryReport {
  std::size_t total_active_profiles = 0;
  std::size_t total_snapshots = 0;
  std::size_t total_active_relays = 0;
  std::size_t total_anchors = 0;
  std::vector<FleetInventoryItem> items;
};

FleetInventoryReport BuildFleetInventory(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const ProfileMetaStore& meta_store,
    const std::vector<AnchorSummary>& anchors);

std::string FleetInventoryToJson(const FleetInventoryReport& report);

}  // namespace prismd
