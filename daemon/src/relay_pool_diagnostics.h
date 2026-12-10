// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Relay Pool Diagnostics Evaluator

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct RelayPoolDiagnostics {
  std::size_t total_profiles = 0;
  std::size_t proxy_bound_profiles = 0;
  std::size_t direct_profiles = 0;
  std::size_t active_relays = 0;
  bool loopback_only_bind = true;
  bool dns_leak_guard_enforced = true;
  double proxy_coverage_pct = 0.0;
};

RelayPoolDiagnostics BuildRelayPoolDiagnostics(const ProfileStore& store,
                                               const ProxyRelayManager& relays);

std::string RelayPoolDiagnosticsToJson(const RelayPoolDiagnostics& diag);

}  // namespace prismd
