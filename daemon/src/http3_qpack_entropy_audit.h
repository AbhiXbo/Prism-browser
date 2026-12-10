// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile HTTP/3 QPACK & QUIC Transport Parameter Entropy
// Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct Http3QpackEntropyAuditReport {
  bool qpack_dynamic_table_capped = true;
  bool qpack_blocked_streams_bounded = true;
  bool quic_transport_params_canonical = true;
  bool alpn_h3_grease_coherent = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

Http3QpackEntropyAuditReport BuildHttp3QpackEntropyAudit(
    const ProfileStore& store);

std::string Http3QpackEntropyAuditToJson(
    const Http3QpackEntropyAuditReport& report);

}  // namespace prismd
