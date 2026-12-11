// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Daemon Release Manifest Builder & Deterministic JSON Serializer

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

struct DaemonReleaseManifest {
  std::string version;
  std::string architecture = "2-layer-native-cpp20-flutter";
  std::string license = "MIT OR Apache-2.0";
  std::string cpp_standard = "C++20";
  bool python_runtime_dependency = false;
  bool js_injection_enabled = false;
  std::size_t active_profiles = 0;
  std::size_t total_snapshots = 0;
  std::size_t active_relays = 0;
  std::size_t builtin_anchors = 0;
  bool audit_chain_valid = true;
};

DaemonReleaseManifest BuildDaemonReleaseManifest(
    const std::string& version,
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const AuditLedger& ledger,
    const std::vector<AnchorSummary>& anchors);

std::string DaemonReleaseManifestToJson(const DaemonReleaseManifest& manifest);

}  // namespace prismd
