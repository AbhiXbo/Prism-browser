// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Policy Audit Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

struct ProfilePolicyAuditEntry {
  std::string profile_id;
  std::string name;
  bool compliant = true;
  std::size_t finding_count = 0;
  std::vector<std::string> findings;
};

struct FleetPolicyAudit {
  std::size_t total_profiles = 0;
  std::size_t compliant_profiles = 0;
  std::size_t non_compliant_profiles = 0;
  double compliance_pct = 0.0;
  std::size_t total_findings = 0;
  std::vector<ProfilePolicyAuditEntry> profiles;
};

FleetPolicyAudit BuildFleetPolicyAudit(
    const ProfileStore& store,
    const std::vector<AnchorSummary>& anchors);

std::string FleetPolicyAuditToJson(const FleetPolicyAudit& audit);

}  // namespace prismd
