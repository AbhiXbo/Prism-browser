// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Wasm Multi-Memory, TLS ALPS & FPI Scope Audit

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

inline constexpr std::uint32_t kMinWasmMultiMemoryMaxCount = 1;
inline constexpr std::uint32_t kMaxWasmMultiMemoryMaxCount = 4;
inline constexpr std::uint32_t kDefaultWasmMultiMemoryMaxCount = 4;

struct WasmMultiMemoryFpiProfileAudit {
  std::string profile_id;
  std::string name;
  std::string os_family = "unknown";
  bool anchored = false;
  bool deleted = false;
  std::uint32_t wasm_multi_memory_max_count = kDefaultWasmMultiMemoryMaxCount;
  bool tls_alps_codepoint_order_anchored = false;
  bool fpi_shared_worker_origin_isolated = false;
  bool fpi_speculation_rules_partitioned = false;
  bool audited = false;
};

struct WasmMultiMemoryFpiAuditReport {
  std::uint32_t wasm_multi_memory_max_count = kDefaultWasmMultiMemoryMaxCount;
  bool tls_alps_codepoint_order_anchored = true;
  bool fpi_shared_worker_origin_isolated = true;
  bool fpi_speculation_rules_partitioned = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;
  std::vector<WasmMultiMemoryFpiProfileAudit> profiles;

  std::string ToJson() const;
};

WasmMultiMemoryFpiAuditReport BuildWasmMultiMemoryFpiAudit(
    const std::vector<ProfileRecord>& profiles);

std::string WasmMultiMemoryFpiAuditToJson(
    const WasmMultiMemoryFpiAuditReport& report);

}  // namespace prismd
