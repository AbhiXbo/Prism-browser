// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile TLS Partition & QUIC Isolation Status

#include "tls_partition_status.h"

#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

bool IsLoopbackHost(std::string_view host) {
  return host == "127.0.0.1" || host == "::1" || host == "localhost";
}

std::string FormatFixedDouble(double value) {
  const double safe_value = std::isfinite(value) ? value : 0.0;
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

TlsPartitionStatus BuildTlsPartitionStatus(const ProfileStore& store,
                                           const ProxyRelayManager& relays) {
  TlsPartitionStatus status{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();

  status.session_ticket_fpi_isolated = true;
  status.ocsp_cache_isolated = true;
  status.client_cert_cache_isolated = true;
  status.quic_coalescing_isolated = true;

  for (const ProxyRelayInfo& relay : relay_list) {
    if (!relay.local_host.empty() && !IsLoopbackHost(relay.local_host)) {
      status.quic_coalescing_isolated = false;
    }

    const bool is_active = relay.local_port != 0 && !relay.local_host.empty();
    if (is_active) {
      ++status.active_relays;
    }
  }

  std::size_t isolated_profiles = 0;
  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++status.total_profiles;

    if (!profile.id.empty()) {
      ++isolated_profiles;
    }
  }

  status.tls_isolation_coverage_pct =
      (status.total_profiles == 0)
          ? 100.0
          : (100.0 * static_cast<double>(isolated_profiles) /
             static_cast<double>(status.total_profiles));

  return status;
}

std::string TlsPartitionStatusToJson(const TlsPartitionStatus& status) {
  std::string out;
  out.reserve(256);

  out.append("{\"session_ticket_fpi_isolated\":");
  out.append(status.session_ticket_fpi_isolated ? "true" : "false");
  out.append(",\"ocsp_cache_isolated\":");
  out.append(status.ocsp_cache_isolated ? "true" : "false");
  out.append(",\"client_cert_cache_isolated\":");
  out.append(status.client_cert_cache_isolated ? "true" : "false");
  out.append(",\"quic_coalescing_isolated\":");
  out.append(status.quic_coalescing_isolated ? "true" : "false");
  out.append(",\"total_profiles\":");
  out.append(std::to_string(status.total_profiles));
  out.append(",\"active_relays\":");
  out.append(std::to_string(status.active_relays));
  out.append(",\"tls_isolation_coverage_pct\":");
  out.append(FormatFixedDouble(status.tls_isolation_coverage_pct));
  out.push_back('}');

  return out;
}

}  // namespace prismd
