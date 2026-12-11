// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Encrypted Profile Backup & Restore (PBKDF2-HMAC-SHA256 + AES-256-GCM)

#pragma once

#include <cstddef>
#include <string>

#include "crypto_vault.h"
#include "profile_store.h"

namespace prismd {

inline constexpr std::size_t kMaxSyncBundlePayloadBytes =
    std::size_t{64} * 1024 * 1024;
inline constexpr std::size_t kMaxSyncBundleCiphertextHexBytes =
    kMaxSyncBundlePayloadBytes * 2;
inline constexpr std::size_t kMaxSyncBundleProfiles = 100000;

struct SyncExportResult {
  bool ok = false;
  std::string error;
  EncryptedEnvelope envelope;
  std::size_t profile_count = 0;
};

struct SyncImportResult {
  bool ok = false;
  std::string error;
  std::size_t imported_count = 0;
};

SyncExportResult ExportEncryptedProfiles(const ProfileStore& store,
                                         const std::string& passphrase);

SyncImportResult ImportEncryptedProfiles(ProfileStore& store,
                                         const EncryptedEnvelope& env,
                                         const std::string& passphrase);

}  // namespace prismd
