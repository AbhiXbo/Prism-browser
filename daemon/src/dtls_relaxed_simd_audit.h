// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile DTLS Ephemeral, Wasm Relaxed SIMD, Intersection Timing, and Speculation Rules Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct DtlsRelaxedSimdAudit {
  bool dtls_ephemeral_per_fpi = true;
  bool wasm_relaxed_simd_gated = true;
  bool intersection_timing_coarsened = true;
  bool speculation_rules_fpi_gated = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;
};

DtlsRelaxedSimdAudit BuildDtlsRelaxedSimdAudit(const ProfileStore& store);

std::string DtlsRelaxedSimdAuditToJson(const DtlsRelaxedSimdAudit& report);

}  // namespace prismd
