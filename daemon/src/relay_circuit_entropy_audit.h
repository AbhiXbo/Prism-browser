// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Relay Circuit Entropy & SOCKS5 Remote DNS Audit
// Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct RelayCircuitEntropyAuditReport {
  bool socks5_remote_dns_enforced = true;
  bool circuit_per_profile_isolated = true;
  bool relay_ephemeral_port_randomized = true;
  bool no_plaintext_proxy_leak = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

RelayCircuitEntropyAuditReport BuildRelayCircuitEntropyAudit(
    const ProfileStore& store);

std::string RelayCircuitEntropyAuditToJson(
    const RelayCircuitEntropyAuditReport& report);

}  // namespace prismd
