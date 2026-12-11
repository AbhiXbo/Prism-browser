// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "daemon_stats.h"

namespace prismd {

DaemonStats ComputeDaemonStats(const ProfileStore& store,
                               const ProxyRelayManager& relays,
                               ProcessLauncher& launcher,
                               const DeviceCaptureStore& captures,
                               const AuditLedger& ledger) {
  DaemonStats stats;

  const auto profiles = store.ListProfiles();
  stats.profiles_total = profiles.size();
  for (const auto& profile : profiles) {
    if (profile.engine_flavor == "chromium") {
      ++stats.chromium_profiles;
    } else if (profile.engine_flavor == "gecko") {
      ++stats.gecko_profiles;
    }
  }

  stats.registered_engines = store.ListEngines().size();
  stats.active_relays = relays.ListRelays().size();
  stats.running_processes = launcher.ListRunning().size();
  stats.stored_captures = captures.ListCaptures().size();
  stats.audit_chain_valid = ledger.VerifyChain();

  return stats;
}

}  // namespace prismd
