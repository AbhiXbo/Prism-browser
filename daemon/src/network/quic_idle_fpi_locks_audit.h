// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile QUIC Idle Timeout, TLS Session ID & FPI Locks Audit

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct QuicIdleFpiLocksProfileAudit {
  std::string profile_id;
  std::string name;
  std::string os_family = "unknown";
  bool anchored = false;
  bool deleted = false;
  bool quic_max_idle_timeout_bucketed = false;
  bool tls_session_id_echo_zeroed = false;
  bool fpi_web_locks_isolated = false;
  bool fpi_fs_access_partitioned = false;
  bool audited = false;
};

struct QuicIdleFpiLocksAuditReport {
  bool quic_max_idle_timeout_bucketed = true;
  bool tls_session_id_echo_zeroed = true;
  bool fpi_web_locks_isolated = true;
  bool fpi_fs_access_partitioned = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;
  std::vector<QuicIdleFpiLocksProfileAudit> profiles;

  std::string ToJson() const;
};

QuicIdleFpiLocksAuditReport BuildQuicIdleFpiLocksAudit(
    const std::vector<ProfileRecord>& profiles);

std::string QuicIdleFpiLocksAuditToJson(
    const QuicIdleFpiLocksAuditReport& report);

}  // namespace prismd
