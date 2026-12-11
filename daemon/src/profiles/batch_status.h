// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Batch Profile Status Aggregator

#pragma once

#include "process_launcher.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "proxy_relay.h"

#include <string>
#include <vector>

namespace prismd {

struct ProfileStatusRow {
  std::string profile_id;
  std::string name;
  std::string anchor_id;
  std::string engine_flavor;
  bool running = false;
  bool relay_active = false;
  std::string group_name;
};

std::vector<ProfileStatusRow> BuildBatchStatus(const ProfileStore& profiles,
                                               const ProcessLauncher& launcher,
                                               const ProxyRelayManager& relays,
                                               const ProfileMetaStore& meta);

}  // namespace prismd
