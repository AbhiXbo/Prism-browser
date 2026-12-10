// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Audit Digest & Chain Integrity Summary

#pragma once

#include <cstddef>
#include <string>

#include "audit_ledger.h"
#include "profile_store.h"

namespace prismd {

struct FleetAuditDigest {
  std::size_t total_events = 0;
  bool chain_valid = true;
  std::string latest_hash;
  std::size_t unique_actions = 0;
  std::size_t unique_profiles_referenced = 0;
  double events_per_profile_avg = 0.0;
};

FleetAuditDigest BuildFleetAuditDigest(const AuditLedger& ledger,
                                       const ProfileStore& store);
std::string FleetAuditDigestToJson(const FleetAuditDigest& digest);

}  // namespace prismd
