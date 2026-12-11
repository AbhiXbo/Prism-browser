// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Export Planner

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct ProfileExportPlan {
  std::string profile_id;
  std::string profile_name;
  std::string anchor_id;
  std::string engine_flavor;
  bool include_snapshots = true;
  std::size_t snapshot_count = 0;
  std::size_t tag_count = 0;
  bool has_active_relay = false;
  std::uint64_t estimated_payload_bytes = 0;
  std::string encryption_cipher = "AES-256-GCM";
  std::string kdf = "PBKDF2-HMAC-SHA256";
  std::vector<std::string> warnings;
};

// Builds a deterministic export plan. Guards against missing/empty profile IDs,
// overflow in payload size estimation, and ASCII control bytes (< 0x20 or 0x7F).
ProfileExportPlan BuildProfileExportPlan(
    const ProfileRecord& profile,
    const std::vector<SnapshotRecord>& snapshots,
    const std::vector<std::string>& tags,
    bool has_active_relay,
    bool include_snapshots = true);

// Serializes a ProfileExportPlan to canonical JSON, escaping quotes,
// backslashes, and ASCII control bytes (< 0x20 or 0x7F).
std::string ProfileExportPlanToJson(const ProfileExportPlan& plan);

}  // namespace prismd
