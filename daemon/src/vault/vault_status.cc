// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Cryptographic Vault Status Inspector

#include "vault_status.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>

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

std::string ToLowerAscii(std::string_view input) {
  std::string lowered;
  lowered.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (IsControlByte(uch)) {
      continue;
    }
    if (ch >= 'A' && ch <= 'Z') {
      lowered.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      lowered.push_back(ch);
    }
  }
  return lowered;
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

std::size_t SaturatingAddSize(std::size_t lhs, std::size_t rhs) {
  const std::size_t max_val = std::numeric_limits<std::size_t>::max();
  if (rhs > max_val - lhs) {
    return max_val;
  }
  return lhs + rhs;
}

std::uint64_t SaturatingAddU64(std::uint64_t lhs, std::uintmax_t rhs) {
  const std::uint64_t max_val = std::numeric_limits<std::uint64_t>::max();
  if (rhs >= static_cast<std::uintmax_t>(max_val)) {
    return max_val;
  }
  const std::uint64_t rhs_u64 = static_cast<std::uint64_t>(rhs);
  if (rhs_u64 > max_val - lhs) {
    return max_val;
  }
  return lhs + rhs_u64;
}

}  // namespace

VaultStatusReport InspectVaultStatus(const std::filesystem::path& data_dir) {
  VaultStatusReport report{};

  if (data_dir.empty() || ContainsControlByte(data_dir.string())) {
    return report;
  }

  std::error_code ec;
  const bool exists = std::filesystem::exists(data_dir, ec);
  if (ec || !exists) {
    return report;
  }

  std::error_code dir_ec;
  const bool is_dir = std::filesystem::is_directory(data_dir, dir_ec);
  if (dir_ec || !is_dir) {
    return report;
  }

  report.data_dir_exists = true;
  report.status = "ready";

  std::filesystem::recursive_directory_iterator it(
      data_dir, std::filesystem::directory_options::skip_permission_denied, ec);
  const std::filesystem::recursive_directory_iterator end;

  while (!ec && it != end) {
    std::error_code sym_ec;
    const bool is_symlink = it->is_symlink(sym_ec);
    if (!sym_ec && !is_symlink) {
      std::error_code entry_ec;
      const bool is_reg = it->is_regular_file(entry_ec);
      if (!entry_ec && is_reg) {
        report.encrypted_file_count =
            SaturatingAddSize(report.encrypted_file_count, 1U);

        std::error_code size_ec;
        const std::uintmax_t raw_size = it->file_size(size_ec);
        if (!size_ec) {
          report.total_vault_bytes =
              SaturatingAddU64(report.total_vault_bytes, raw_size);
        }

        const std::string filename_lower =
            ToLowerAscii(it->path().filename().string());
        if (filename_lower.find("profile") != std::string::npos) {
          report.profiles_db_present = true;
        }
        if (filename_lower.find("audit") != std::string::npos) {
          report.audit_log_present = true;
        }
      }
    }

    it.increment(ec);
  }

  return report;
}

std::string VaultStatusToJson(const VaultStatusReport& report) {
  std::string out;
  const std::size_t estimated =
      256U + report.status.size() + report.cipher.size() + report.kdf.size();
  out.reserve(std::min(estimated, kMaxJsonReserveBytes));

  out.append("{\"status\":");
  AppendJsonEscaped(out, report.status);
  out.append(",\"cipher\":");
  AppendJsonEscaped(out, report.cipher);
  out.append(",\"kdf\":");
  AppendJsonEscaped(out, report.kdf);
  out.append(",\"key_bits\":");
  out.append(std::to_string(report.key_bits));
  out.append(",\"data_dir_exists\":");
  out.append(report.data_dir_exists ? "true" : "false");
  out.append(",\"profiles_db_present\":");
  out.append(report.profiles_db_present ? "true" : "false");
  out.append(",\"audit_log_present\":");
  out.append(report.audit_log_present ? "true" : "false");
  out.append(",\"encrypted_file_count\":");
  out.append(std::to_string(report.encrypted_file_count));
  out.append(",\"total_vault_bytes\":");
  out.append(std::to_string(report.total_vault_bytes));
  out.push_back('}');
  return out;
}

}  // namespace prismd
