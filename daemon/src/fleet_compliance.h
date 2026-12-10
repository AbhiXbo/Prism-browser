// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Compliance Evaluator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct ComplianceCheckItem {
  std::string id;
  bool passed = true;
  std::string detail;
};

struct FleetComplianceReport {
  bool compliant = true;
  std::size_t total_checks = 0;
  std::size_t passed_checks = 0;
  std::size_t failed_checks = 0;
  std::vector<ComplianceCheckItem> checks;
};

FleetComplianceReport EvaluateFleetCompliance(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    bool audit_chain_valid);

std::string FleetComplianceToJson(const FleetComplianceReport& report);

}  // namespace prismd
