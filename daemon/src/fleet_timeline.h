// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Audit Timeline Report

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "audit_ledger.h"

namespace prismd {

struct TimelineEvent {
  std::size_t index = 0;
  std::string timestamp;
  std::string event_type;
  std::string detail;
  std::string hash_prefix;
};

struct FleetTimelineReport {
  std::size_t total_events = 0;
  std::size_t returned_events = 0;
  std::size_t limit = 50;
  bool chain_valid = true;
  std::vector<TimelineEvent> events;
};

FleetTimelineReport BuildFleetTimeline(const AuditLedger& ledger,
                                       std::size_t limit = 50);
std::string FleetTimelineToJson(const FleetTimelineReport& report);

}  // namespace prismd
