// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile First-Party Isolation Tokens & Web Locks Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct FpiTokensLocksAuditReport {
  bool private_state_tokens_partitioned = true;
  bool topics_api_epoch_isolated = true;
  bool web_locks_storage_keyed = true;
  bool fedcm_signin_status_partitioned = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;

  std::string ToJson() const;
};

FpiTokensLocksAuditReport BuildFpiTokensLocksAudit(const ProfileStore& store);

std::string FpiTokensLocksAuditToJson(const FpiTokensLocksAuditReport& report);

}  // namespace prismd
