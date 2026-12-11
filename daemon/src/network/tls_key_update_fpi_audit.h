// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile TLS KeyUpdate & FPI Audit Inspector

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct TlsKeyUpdateFpiAuditReport {
  bool tls_key_update_cadence_clamped = true;
  bool quic_spin_bit_zeroed = true;
  bool fpi_service_worker_scoped = true;
  bool fpi_indexeddb_bucket_padded = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

TlsKeyUpdateFpiAuditReport BuildTlsKeyUpdateFpiAudit(
    const std::vector<ProfileRecord>& profiles);

std::string TlsKeyUpdateFpiAuditToJson(
    const TlsKeyUpdateFpiAuditReport& report);

}  // namespace prismd
