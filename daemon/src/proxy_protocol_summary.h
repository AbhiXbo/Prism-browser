// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Protocol Summary

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct ProxyProtocolBucket {
  std::string protocol;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct ProxyProtocolSummary {
  std::size_t total_profiles = 0;
  std::size_t profiles_with_proxy = 0;
  std::size_t profiles_without_proxy = 0;
  std::size_t active_relays = 0;
  double relay_coverage_pct = 0.0;
  std::vector<ProxyProtocolBucket> by_protocol;
};

ProxyProtocolSummary BuildProxyProtocolSummary(const ProfileStore& store,
                                               const ProxyRelayManager& relays);

std::string ProxyProtocolSummaryToJson(const ProxyProtocolSummary& summary);

}  // namespace prismd
