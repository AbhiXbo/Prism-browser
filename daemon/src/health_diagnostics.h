// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Daemon Health & Integrity Diagnostics

#pragma once

#include <cstddef>
#include <string>

#include "audit_ledger.h"
#include "profile_store.h"

namespace prismd {

struct DiagnosticsReport {
  bool overall_ok = false;
  int engine_modules = 0;
  std::size_t verified_engines = 0;
  std::size_t tampered_engines = 0;
  bool audit_chain_valid = false;
  std::string platform;
};

DiagnosticsReport RunDaemonDiagnostics(const ProfileStore& store,
                                       const AuditLedger& ledger,
                                       int cpp20_modules);

}  // namespace prismd
