// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Zero-Knowledge Vault Key Metadata & Status Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct VaultKeyStatus {
  std::string cipher_suite = "AES-256-GCM";
  std::string kdf = "PBKDF2-HMAC-SHA256";
  std::size_t key_bits = 256;
  std::size_t nonce_bits = 96;
  std::size_t tag_bits = 128;
  std::size_t profile_count = 0;
  std::size_t snapshot_count = 0;
  bool data_dir_ready = false;
  bool zero_knowledge_enforced = true;
};

VaultKeyStatus BuildVaultKeyStatus(const ProfileStore& store,
                                   const SnapshotStore& snapshots,
                                   const std::string& data_dir);

std::string VaultKeyStatusToJson(const VaultKeyStatus& status);

}  // namespace prismd
