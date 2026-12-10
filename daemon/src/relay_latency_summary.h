// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Relay Latency & Readiness Summary Evaluator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct RelayStatusItem {
  std::string profile_id;
  std::string scheme;
  bool active = false;
};

struct RelayLatencySummary {
  std::size_t total_configured_relays = 0;
  std::size_t active_relays = 0;
  std::size_t inactive_relays = 0;
  std::size_t http_relays = 0;
  std::size_t socks5_relays = 0;
  double ready_ratio_pct = 0.0;
  std::vector<RelayStatusItem> relays;
};

RelayLatencySummary BuildRelayLatencySummary(const ProfileStore& store,
                                             const ProxyRelayManager& relays);

std::string RelayLatencySummaryToJson(const RelayLatencySummary& summary);

}  // namespace prismd
