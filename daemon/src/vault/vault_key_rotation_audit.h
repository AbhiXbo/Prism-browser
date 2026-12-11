// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Vault Key Rotation, AEAD & Argon2 KDF Audit

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct VaultKeyRotationAudit {
  bool aead_cipher_aes256_gcm = true;
  bool argon2_kdf_hardened = true;
  bool zero_knowledge_passphrase_isolated = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;
};

VaultKeyRotationAudit BuildVaultKeyRotationAudit(const ProfileStore& store);

std::string VaultKeyRotationAuditToJson(const VaultKeyRotationAudit& report);

}  // namespace prismd
