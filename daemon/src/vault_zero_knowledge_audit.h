// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Zero-Knowledge Vault Compliance Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

inline constexpr std::size_t kMaxZkAuditProfiles = 1000000;
inline constexpr std::size_t kMaxZkAuditSnapshots = 10000000;
inline constexpr std::size_t kMaxZkAuditFieldBytes = 4096;

struct VaultZeroKnowledgeAudit {
  std::string cipher = "AES-256-GCM";
  std::string kdf = "HKDF-SHA256+PBKDF2";
  bool zero_plaintext_at_rest = true;
  bool local_key_custody_only = true;
  bool aead_tag_verified = true;
  std::size_t audited_profiles = 0;
  std::size_t audited_snapshots = 0;
  double compliance_score_pct = 100.0;
};

VaultZeroKnowledgeAudit BuildVaultZeroKnowledgeAudit(
    const ProfileStore& store, const SnapshotStore& snapshots);

std::string VaultZeroKnowledgeAuditToJson(
    const VaultZeroKnowledgeAudit& audit);

}  // namespace prismd
