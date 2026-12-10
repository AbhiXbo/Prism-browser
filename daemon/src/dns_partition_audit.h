// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile DNS Partition & Proxy Tunnel Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct DnsPartitionAudit {
  bool per_profile_dns_cache_isolated = true;
  bool proxy_tunnel_dns_enforced = true;
  bool host_os_dns_fallback_disabled = true;
  std::size_t total_profiles = 0;
  std::size_t proxy_tunneled_profiles = 0;
  std::size_t active_relays = 0;
  double dns_isolation_coverage_pct = 100.0;
};

DnsPartitionAudit BuildDnsPartitionAudit(const ProfileStore& store,
                                         const ProxyRelayManager& relays);

std::string DnsPartitionAuditToJson(const DnsPartitionAudit& audit);

}  // namespace prismd
