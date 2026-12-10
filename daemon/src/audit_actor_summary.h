// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Actor and Action Summary

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "audit_ledger.h"

namespace prismd {

struct AuditActorBucket {
  std::string name;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct AuditActorSummary {
  std::size_t total_events = 0;
  std::size_t unique_actors = 0;
  std::size_t unique_actions = 0;
  std::vector<AuditActorBucket> by_actor;
  std::vector<AuditActorBucket> by_action;
};

AuditActorSummary BuildAuditActorSummary(const AuditLedger& ledger);
std::string AuditActorSummaryToJson(const AuditActorSummary& summary);

}  // namespace prismd
