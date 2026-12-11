// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile HTTP/3 Priority, TLS 0-RTT & FPI Scope Audit

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct Http3PriorityFpiProfileAudit {
  std::string profile_id;
  std::string name;
  std::string os_family = "unknown";
  bool anchored = false;
  bool deleted = false;
  bool http3_priority_update_normalized = false;
  bool tls_early_data_zero_rtt_disabled = false;
  bool fpi_service_worker_scope_isolated = false;
  bool fpi_broadcast_channel_partitioned = false;
  bool audited = false;
};

struct Http3PriorityFpiAuditReport {
  bool http3_priority_update_normalized = true;
  bool tls_early_data_zero_rtt_disabled = true;
  bool fpi_service_worker_scope_isolated = true;
  bool fpi_broadcast_channel_partitioned = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;
  std::vector<Http3PriorityFpiProfileAudit> profiles;

  std::string ToJson() const;
};

Http3PriorityFpiAuditReport BuildHttp3PriorityFpiAudit(
    const std::vector<ProfileRecord>& profiles);

std::string Http3PriorityFpiAuditToJson(
    const Http3PriorityFpiAuditReport& report);

}  // namespace prismd
