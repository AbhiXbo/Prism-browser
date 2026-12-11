// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Relay Circuit Isolation Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct RelayCircuitIsolationReport {
  bool per_profile_circuit_isolation = true;
  bool credential_redaction_enforced = true;
  std::size_t total_profiles = 0;
  std::size_t relay_backed_profiles = 0;
  std::size_t direct_profiles = 0;
  std::size_t isolated_circuits = 0;
  double isolation_coverage_pct = 100.0;
};

RelayCircuitIsolationReport BuildRelayCircuitIsolationReport(
    const ProfileStore& store);

std::string RelayCircuitIsolationReportToJson(
    const RelayCircuitIsolationReport& report);

}  // namespace prismd
