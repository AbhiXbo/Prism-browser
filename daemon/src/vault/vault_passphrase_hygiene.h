// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Vault Passphrase Hygiene Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct VaultPassphraseHygieneReport {
  bool argon2id_or_pbkdf2_enforced = true;
  bool aes256_gcm_nonce_unique = true;
  bool portable_bundle_zero_plaintext = true;
  bool key_zeroize_on_drop = true;
  std::size_t total_profiles = 0;
  std::size_t hygienic_profiles = 0;
  double hygiene_pct = 100.0;

  std::string ToJson() const;
};

VaultPassphraseHygieneReport BuildVaultPassphraseHygiene(
    const ProfileStore& store);

std::string VaultPassphraseHygieneToJson(
    const VaultPassphraseHygieneReport& report);

}  // namespace prismd
