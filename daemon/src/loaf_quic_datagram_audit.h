// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile LoAF & QUIC Datagram Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct LoafQuicDatagramAudit {
  bool loaf_timing_coarsened = true;
  bool quic_datagram_mtu_clamped = true;
  bool tls_sigalgs_order_anchored = true;
  bool sampler_anisotropy_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;
};

LoafQuicDatagramAudit BuildLoafQuicDatagramAudit(const ProfileStore& store);

std::string LoafQuicDatagramAuditToJson(const LoafQuicDatagramAudit& report);

}  // namespace prismd
