// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile ECH, ALPS, Early Hints, and NEL Isolation Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct NetworkEchAlpsStatus {
  bool ech_config_partitioned = true;
  bool tls_alps_coherent = true;
  bool early_hints_103_isolated = true;
  bool nel_reporting_suppressed = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_profiles = 0;
  double isolation_pct = 100.0;
};

NetworkEchAlpsStatus BuildNetworkEchAlpsStatus(const ProfileStore& store);

std::string NetworkEchAlpsStatusToJson(const NetworkEchAlpsStatus& report);

}  // namespace prismd
