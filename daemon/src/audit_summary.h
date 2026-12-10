// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Summary Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "audit_ledger.h"

namespace prismd {

struct AuditSummary {
  std::size_t total_entries = 0;
  bool chain_valid = true;
  std::string latest_hash;
  std::map<std::string, std::size_t> event_counts;
};

AuditSummary SummarizeAuditLedger(const AuditLedger& ledger);

std::string AuditSummaryToJson(const AuditSummary& summary);

}  // namespace prismd
