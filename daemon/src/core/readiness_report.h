// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Daemon Readiness Report Builder

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "audit_ledger.h"
#include "device_capture.h"
#include "profile_store.h"

namespace prismd {

struct ReadinessReport {
  bool ready = true;
  bool audit_chain_valid = true;
  std::size_t engine_count = 0;
  std::size_t valid_engine_count = 0;
  std::size_t profile_count = 0;
  std::size_t capture_count = 0;
  std::size_t anchor_count = 0;
  std::vector<std::string> issues;
};

ReadinessReport BuildReadinessReport(const ProfileStore& profiles,
                                     const AuditLedger& ledger,
                                     const DeviceCaptureStore& captures,
                                     const std::vector<AnchorSummary>& anchors);

}  // namespace prismd
