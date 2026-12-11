// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Daemon Readiness Report Builder

#include "readiness_report.h"

#include <string>

#include "engine_summary.h"

namespace prismd {

ReadinessReport BuildReadinessReport(const ProfileStore& profiles,
                                     const AuditLedger& ledger,
                                     const DeviceCaptureStore& captures,
                                     const std::vector<AnchorSummary>& anchors) {
  ReadinessReport report{};

  report.audit_chain_valid = ledger.VerifyChain();
  if (!report.audit_chain_valid) {
    report.issues.emplace_back("Audit ledger hash chain verification failed.");
  }

  const EngineSummary engine_summary = SummarizeEngines(profiles);
  report.engine_count = engine_summary.total_registered;
  report.valid_engine_count = engine_summary.valid_count;
  if (engine_summary.invalid_count > 0) {
    report.issues.push_back(
        "Engine integrity verification failed for " +
        std::to_string(engine_summary.invalid_count) +
        " registered engine(s).");
  }

  report.profile_count = profiles.ListProfiles().size();
  report.capture_count = captures.ListCaptures().size();
  report.anchor_count = anchors.size();
  report.ready = report.issues.empty();

  return report;
}

}  // namespace prismd
