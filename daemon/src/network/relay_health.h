// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Relay Health Evaluator

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

inline constexpr std::size_t kMaxRelayIdentifierLength = 256;
inline constexpr std::size_t kMaxRelayHostnameLength = 253;
inline constexpr std::size_t kMaxRelaySchemeLength = 16;

struct RelayHealthIssue {
  std::string profile_id;
  std::string code;
  std::string detail;
};

struct RelayHealthReport {
  std::string status = "healthy";
  std::size_t total_relays = 0;
  std::size_t healthy_relays = 0;
  std::size_t orphaned_relays = 0;
  std::size_t authenticated_relays = 0;
  std::size_t unauthenticated_relays = 0;
  std::size_t port_conflicts = 0;
  std::map<std::string, std::size_t> by_scheme;
  std::vector<RelayHealthIssue> issues;
};

RelayHealthReport EvaluateRelayHealth(
    const std::vector<ProxyRelayInfo>& relays,
    const std::vector<ProfileRecord>& profiles);

std::string RelayHealthToJson(const RelayHealthReport& report);

}  // namespace prismd
