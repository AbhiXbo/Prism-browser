// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "health_diagnostics.h"

#include "engine_manifest.h"
#include "platform_compat.h"

namespace prismd {

DiagnosticsReport RunDaemonDiagnostics(const ProfileStore& store,
                                       const AuditLedger& ledger,
                                       int cpp20_modules) {
  DiagnosticsReport report;
  report.engine_modules = cpp20_modules;

  const EngineVerifySummary engine_summary = VerifyAllRegisteredEngines(store);
  report.verified_engines = engine_summary.valid;
  report.tampered_engines = engine_summary.tampered;

  report.audit_chain_valid = ledger.VerifyChain();
  report.platform = platform::PlatformName();
  report.overall_ok = (report.tampered_engines == 0 &&
                       report.audit_chain_valid &&
                       cpp20_modules == 35);

  return report;
}

}  // namespace prismd
