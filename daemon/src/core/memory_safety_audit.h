// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Memory Safety & Bounded Capacity Auditor

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct SafetyInvariant {
  std::string id;
  bool satisfied = true;
  std::string detail;
};

struct MemorySafetyAuditReport {
  std::string status = "ok";
  std::string cpp_standard = "C++20";
  bool raii_enforced = true;
  bool werror_clean = true;
  bool bounded_limits_ok = true;
  std::size_t active_profiles = 0;
  std::size_t total_snapshots = 0;
  std::size_t active_relays = 0;
  std::vector<SafetyInvariant> invariants;
};

MemorySafetyAuditReport BuildMemorySafetyAudit(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays);

std::string MemorySafetyAuditToJson(const MemorySafetyAuditReport& report);

}  // namespace prismd
