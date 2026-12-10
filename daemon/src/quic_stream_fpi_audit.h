// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QUIC Stream Data & FPI Coherence Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct QuicStreamFpiAuditReport {
  bool quic_bidi_local_stream_data_anchored = true;
  bool tls_supported_versions_grease_coherent = true;
  bool fpi_shared_worker_broadcast_partitioned = true;
  bool fpi_cache_storage_opaque_padded = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

QuicStreamFpiAuditReport BuildQuicStreamFpiAudit(const ProfileStore& store);

std::string QuicStreamFpiAuditToJson(const QuicStreamFpiAuditReport& report);

}  // namespace prismd
