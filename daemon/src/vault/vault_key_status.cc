// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Zero-Knowledge Vault Key Metadata & Status Inspector

#include "vault_key_status.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

bool ContainsControlByte(std::string_view input) {
  for (const char ch : input) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::size_t SaturatingAddSize(std::size_t lhs, std::size_t rhs) {
  const std::size_t max_val = std::numeric_limits<std::size_t>::max();
  if (rhs > max_val - lhs) {
    return max_val;
  }
  return lhs + rhs;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (ch) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (IsControlByte(uch)) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uch));
          out.append(buf);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

}  // namespace

VaultKeyStatus BuildVaultKeyStatus(const ProfileStore& store,
                                   const SnapshotStore& snapshots,
                                   const std::string& data_dir) {
  VaultKeyStatus status;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  std::size_t active_profiles = 0;
  std::size_t total_snapshots = 0;
  for (const auto& profile : profiles) {
    if (profile.deleted || profile.id.empty() ||
        ContainsControlByte(profile.id)) {
      continue;
    }
    active_profiles = SaturatingAddSize(active_profiles, 1U);
    total_snapshots = SaturatingAddSize(
        total_snapshots, snapshots.ListSnapshots(profile.id).size());
  }
  status.profile_count = active_profiles;
  status.snapshot_count = total_snapshots;

  if (!data_dir.empty() && !ContainsControlByte(data_dir)) {
    std::error_code ec;
    const std::filesystem::path dir_path(data_dir);
    const bool exists = std::filesystem::exists(dir_path, ec);
    if (!ec && exists) {
      std::error_code dir_ec;
      const bool is_dir = std::filesystem::is_directory(dir_path, dir_ec);
      status.data_dir_ready = (!dir_ec && is_dir);
    }
  }

  status.zero_knowledge_enforced = true;
  return status;
}

std::string VaultKeyStatusToJson(const VaultKeyStatus& status) {
  std::string out;
  const std::size_t estimated =
      SaturatingAddSize(256U, SaturatingAddSize(status.cipher_suite.size(),
                                                status.kdf.size()));
  out.reserve(std::min(estimated, kMaxJsonReserveBytes));

  out.append("{\"cipher_suite\":");
  AppendJsonEscaped(out, status.cipher_suite);
  out.append(",\"kdf\":");
  AppendJsonEscaped(out, status.kdf);
  out.append(",\"key_bits\":");
  out.append(std::to_string(status.key_bits));
  out.append(",\"nonce_bits\":");
  out.append(std::to_string(status.nonce_bits));
  out.append(",\"tag_bits\":");
  out.append(std::to_string(status.tag_bits));
  out.append(",\"profile_count\":");
  out.append(std::to_string(status.profile_count));
  out.append(",\"snapshot_count\":");
  out.append(std::to_string(status.snapshot_count));
  out.append(",\"data_dir_ready\":");
  out.append(status.data_dir_ready ? "true" : "false");
  out.append(",\"zero_knowledge_enforced\":");
  out.append(status.zero_knowledge_enforced ? "true" : "false");
  out.push_back('}');

  return out;
}

}  // namespace prismd
