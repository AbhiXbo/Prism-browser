// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Cryptographic Vault Status Inspector

#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace prismd {

struct VaultStatusReport {
  std::string status = "uninitialized";
  std::string cipher = "AES-256-GCM";
  std::string kdf = "PBKDF2-HMAC-SHA256";
  int key_bits = 256;
  bool data_dir_exists = false;
  bool profiles_db_present = false;
  bool audit_log_present = false;
  std::size_t encrypted_file_count = 0;
  std::uint64_t total_vault_bytes = 0;
};

VaultStatusReport InspectVaultStatus(const std::filesystem::path& data_dir);

std::string VaultStatusToJson(const VaultStatusReport& report);

}  // namespace prismd
