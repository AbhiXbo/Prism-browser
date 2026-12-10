// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Daemon Runtime Statistics Aggregator

#pragma once

#include "audit_ledger.h"
#include "device_capture.h"
#include "process_launcher.h"
#include "profile_store.h"
#include "proxy_relay.h"

#include <cstddef>

namespace prismd {

struct DaemonStats {
  std::size_t profiles_total = 0;
  std::size_t chromium_profiles = 0;
  std::size_t gecko_profiles = 0;
  std::size_t registered_engines = 0;
  std::size_t active_relays = 0;
  std::size_t running_processes = 0;
  std::size_t stored_captures = 0;
  bool audit_chain_valid = true;
};

DaemonStats ComputeDaemonStats(const ProfileStore& store,
                               const ProxyRelayManager& relays,
                               ProcessLauncher& launcher,
                               const DeviceCaptureStore& captures,
                               const AuditLedger& ledger);

}  // namespace prismd
