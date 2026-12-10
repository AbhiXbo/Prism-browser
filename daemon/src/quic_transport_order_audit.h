// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QUIC Transport Parameter Ordering Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct QuicTransportOrderAuditReport {
  bool transport_params_canonical = true;
  bool grease_param_randomized_bounded = true;
  bool initial_max_data_quantized = true;
  bool zero_rtt_replay_disabled = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

QuicTransportOrderAuditReport BuildQuicTransportOrderAudit(
    const ProfileStore& store);

std::string QuicTransportOrderAuditToJson(
    const QuicTransportOrderAuditReport& report);

}  // namespace prismd
