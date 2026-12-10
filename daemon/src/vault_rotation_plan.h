// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Zero-Downtime Vault Key Rotation Planner

#pragma once

#include <cstddef>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct VaultRotationPlan {
  std::string active_cipher = "AES-256-GCM";
  std::string active_kdf = "HKDF-SHA256+PBKDF2";
  bool zero_downtime_supported = true;
  std::size_t total_profiles = 0;
  std::size_t total_snapshots = 0;
  std::size_t recommended_batch_size = 16;
  std::size_t estimated_batches = 0;
};

VaultRotationPlan BuildVaultRotationPlan(const ProfileStore& store,
                                         const SnapshotStore& snapshots);

std::string VaultRotationPlanToJson(const VaultRotationPlan& plan);

}  // namespace prismd
