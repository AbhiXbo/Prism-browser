// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QUIC ACK Delay & FPI Coherence Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct QuicAckFpiAuditReport {
  bool quic_ack_delay_exponent_clamped = true;
  bool tls_delegated_credentials_anchored = true;
  bool fenced_frame_urn_partitioned = true;
  bool soft_navigation_timing_coarsened = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

QuicAckFpiAuditReport BuildQuicAckFpiAudit(const ProfileStore& store);

std::string QuicAckFpiAuditToJson(const QuicAckFpiAuditReport& report);

}  // namespace prismd
