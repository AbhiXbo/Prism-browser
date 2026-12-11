// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Alerts Evaluator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "audit_ledger.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct FleetAlertItem {
  std::string severity;
  std::string code;
  std::string message;
  std::string profile_id;
};

struct FleetAlertsReport {
  std::string status = "ok";
  std::size_t total_alerts = 0;
  std::size_t critical_count = 0;
  std::size_t warning_count = 0;
  std::size_t info_count = 0;
  std::vector<FleetAlertItem> alerts;
};

FleetAlertsReport EvaluateFleetAlerts(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const AuditLedger& ledger,
    const std::vector<AnchorSummary>& anchors);

std::string FleetAlertsToJson(const FleetAlertsReport& report);

}  // namespace prismd
