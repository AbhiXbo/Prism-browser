// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Relay DNS Leak Guard Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct RelayDnsLeakGuard {
  bool socks5h_remote_dns_enforced = true;
  bool doh_fpi_circuit_isolated = true;
  bool webrtc_local_ip_masked = true;
  bool dns_prefetch_disabled = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
};

RelayDnsLeakGuard BuildRelayDnsLeakGuard(const ProfileStore& store);

std::string RelayDnsLeakGuardToJson(const RelayDnsLeakGuard& report);

}  // namespace prismd
