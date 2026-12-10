// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile TLS Key Share Order, Web Locks & Shared Storage Guard

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct TlsKeyshareWeblocksGuard {
  bool tls_key_share_order_anchored = true;
  bool web_locks_fpi_partitioned = true;
  bool shared_storage_disabled = true;
  std::size_t total_profiles = 0;
  std::size_t guarded_profiles = 0;
  double guard_pct = 100.0;
};

TlsKeyshareWeblocksGuard BuildTlsKeyshareWeblocksGuard(
    const ProfileStore& store);

std::string TlsKeyshareWeblocksGuardToJson(
    const TlsKeyshareWeblocksGuard& report);

}  // namespace prismd
