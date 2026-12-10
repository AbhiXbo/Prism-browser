// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile TLS Partition & QUIC Isolation Status

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct TlsPartitionStatus {
  bool session_ticket_fpi_isolated = true;
  bool ocsp_cache_isolated = true;
  bool client_cert_cache_isolated = true;
  bool quic_coalescing_isolated = true;
  std::size_t total_profiles = 0;
  std::size_t active_relays = 0;
  double tls_isolation_coverage_pct = 100.0;
};

TlsPartitionStatus BuildTlsPartitionStatus(const ProfileStore& store,
                                           const ProxyRelayManager& relays);

std::string TlsPartitionStatusToJson(const TlsPartitionStatus& status);

}  // namespace prismd
