// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile SVG Path, TLS Record & QUIC CID Guard

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct SvgTlsRecordGuardReport {
  bool svg_path_quantized = true;
  bool tls_record_size_clamped = true;
  bool tls_cert_compression_anchored = true;
  bool quic_cid_limit_anchored = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;

  std::string ToJson() const;
};

SvgTlsRecordGuardReport BuildSvgTlsRecordGuard(const ProfileStore& store);

std::string SvgTlsRecordGuardToJson(const SvgTlsRecordGuardReport& report);

}  // namespace prismd
