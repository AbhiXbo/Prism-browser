// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Portable Key Readiness & Cross-Device Sync Status Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct PortableKeyStatus {
  std::string portable_key_version = "prism-pk-v1";
  std::string key_derivation = "HKDF-SHA256+PBKDF2";
  std::string cipher = "AES-256-GCM";
  bool machine_binding_disabled = true;
  bool cross_device_sync_compatible = true;
  std::size_t total_profiles = 0;
  std::size_t portable_ready_profiles = 0;
  double portable_readiness_pct = 0.0;
};

PortableKeyStatus BuildPortableKeyStatus(const ProfileStore& store,
                                         const SnapshotStore& snapshots);

std::string PortableKeyStatusToJson(const PortableKeyStatus& status);

}  // namespace prismd
