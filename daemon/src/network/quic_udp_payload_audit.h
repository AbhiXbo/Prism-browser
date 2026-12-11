// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QUIC UDP Payload & Transport Coherence Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct QuicUdpPayloadAuditReport {
  bool quic_max_udp_payload_anchored = true;
  bool tls_alps_codepoint_ordered = true;
  bool webrtc_sctp_max_message_anchored = true;
  bool wasm_memory64_pages_clamped = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

QuicUdpPayloadAuditReport BuildQuicUdpPayloadAudit(const ProfileStore& store);

std::string QuicUdpPayloadAuditToJson(const QuicUdpPayloadAuditReport& report);

}  // namespace prismd
