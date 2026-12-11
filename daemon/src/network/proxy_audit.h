// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Coverage Auditor

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct ProxyCoverageAudit {
  std::size_t total_active_profiles = 0;
  std::size_t proxied_profiles = 0;
  std::size_t direct_profiles = 0;
  double coverage_pct = 100.0;
  std::size_t authenticated_relays = 0;
  std::size_t unauthenticated_relays = 0;
  std::vector<std::string> unprotected_profile_ids;
};

ProxyCoverageAudit AuditProxyCoverage(const ProfileStore& store,
                                      const ProxyRelayManager& relays);

std::string ProxyCoverageAuditToJson(const ProxyCoverageAudit& audit);

}  // namespace prismd
