// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Relay Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "proxy_relay.h"

namespace prismd {

struct RelaySummary {
  std::size_t total_active = 0;
  std::size_t http_count = 0;
  std::size_t socks5_count = 0;
  std::vector<std::string> profile_ids;
};

RelaySummary SummarizeRelays(const ProxyRelayManager& relays);

std::string RelaySummaryToJson(const RelaySummary& summary);

}  // namespace prismd
