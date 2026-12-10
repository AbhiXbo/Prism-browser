// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Activity Report

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "profile_store.h"

namespace prismd {

struct ProfileActivityEvent {
  std::string timestamp;
  std::string event_type;
  std::string detail;
  std::string hash_prefix;
};

struct ProfileActivityReport {
  std::string profile_id;
  std::string profile_name;
  std::size_t total_matching_events = 0;
  std::size_t returned_events = 0;
  std::size_t limit = 50;
  std::string last_event_at;
  std::vector<ProfileActivityEvent> events;
};

ProfileActivityReport BuildProfileActivityReport(const ProfileRecord& profile,
                                                 const AuditLedger& ledger,
                                                 std::size_t limit = 50);
std::string ProfileActivityToJson(const ProfileActivityReport& report);

}  // namespace prismd
