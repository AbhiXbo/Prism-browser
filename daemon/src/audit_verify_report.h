// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Verification Report

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "audit_ledger.h"

namespace prismd {

struct AuditVerifyReport {
  bool chain_valid = true;
  std::size_t total_entries = 0;
  std::string first_timestamp;
  std::string last_timestamp;
  std::string head_hash;
  std::size_t distinct_event_types = 0;
  std::map<std::string, std::size_t> event_type_counts;
};

[[nodiscard]] AuditVerifyReport BuildAuditVerifyReport(const AuditLedger& ledger);
[[nodiscard]] std::string AuditVerifyReportToJson(const AuditVerifyReport& report);

}  // namespace prismd
