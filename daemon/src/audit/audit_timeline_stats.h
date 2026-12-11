// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Timeline Statistics

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "audit_ledger.h"

namespace prismd {

struct AuditTimelineStats {
  std::size_t total_entries = 0;
  bool chain_valid = true;
  std::size_t distinct_days = 0;
  std::size_t distinct_event_types = 0;
  std::string most_frequent_event;
  std::map<std::string, std::size_t> by_day;
  std::map<std::string, std::size_t> by_event_type;
};

AuditTimelineStats ComputeAuditTimelineStats(const AuditLedger& ledger);
std::string AuditTimelineStatsToJson(const AuditTimelineStats& stats);

}  // namespace prismd
