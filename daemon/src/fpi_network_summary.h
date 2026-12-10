// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 First-Party Isolation Network Summary Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct FpiNetworkSummary {
  bool dns_prefetch_isolated = true;
  bool http3_grease_coherent = true;
  bool csp_reporting_partitioned = true;
  bool ad_topics_suppressed = true;
  bool storage_access_strict = true;
  std::size_t total_profiles = 0;
  std::size_t active_relays = 0;
  double fpi_compliance_pct = 100.0;
};

FpiNetworkSummary BuildFpiNetworkSummary(const ProfileStore& store,
                                         const ProxyRelayManager& relays);

std::string FpiNetworkSummaryToJson(const FpiNetworkSummary& summary);

}  // namespace prismd
