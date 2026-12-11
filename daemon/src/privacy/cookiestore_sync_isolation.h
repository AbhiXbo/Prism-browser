// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile CookieStore, Background Sync, Push, and DoH Isolation Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct CookieStoreSyncIsolationReport {
  bool cookie_store_fpi_enforced = true;
  bool background_sync_isolated = true;
  bool push_subscription_partitioned = true;
  bool doh_bootstrap_isolated = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_profiles = 0;
  double isolation_coverage_pct = 100.0;
};

CookieStoreSyncIsolationReport BuildCookieStoreSyncIsolationReport(
    const ProfileStore& store);

std::string CookieStoreSyncIsolationReportToJson(
    const CookieStoreSyncIsolationReport& report);

}  // namespace prismd
