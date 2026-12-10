// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Vault KDF Integrity Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct VaultKdfIntegrityReport {
  bool aes_256_gcm_enforced = true;
  bool portable_profile_key_isolated = true;
  bool zero_plaintext_leakage = true;
  int kdf_min_iterations = 200000;
  std::size_t total_profiles = 0;
  std::size_t encrypted_profiles = 0;
  double integrity_coverage_pct = 100.0;
};

VaultKdfIntegrityReport BuildVaultKdfIntegrityReport(const ProfileStore& store);

std::string VaultKdfIntegrityReportToJson(const VaultKdfIntegrityReport& report);

}  // namespace prismd
