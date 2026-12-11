// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Security Posture Evaluator

#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct SecurityControlStatus {
  std::string id;
  bool passed = true;
  std::string detail;
};

struct SecurityPostureReport {
  int score = 100;
  std::string grade = "A";
  bool loopback_only = true;
  bool anti_dns_rebinding = true;
  bool anti_csrf = true;
  bool audit_chain_valid = true;
  bool vault_encrypted = true;
  std::size_t orphaned_relays = 0;
  std::vector<SecurityControlStatus> controls;
};

SecurityPostureReport EvaluateSecurityPosture(
    const ProfileStore& store,
    const ProxyRelayManager& relays,
    const AuditLedger& ledger,
    const std::filesystem::path& data_dir);

std::string SecurityPostureToJson(const SecurityPostureReport& report);

}  // namespace prismd
