// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Bundle Backup Digest Verifier

#include "backup_verifier.h"

#include <cstddef>
#include <string>

#include "crypto_vault.h"

namespace prismd {
namespace {

constexpr std::size_t kSha256HexLength = 64;

unsigned char AsciiLower(char ch) {
  const auto uc = static_cast<unsigned char>(ch);
  if (uc >= static_cast<unsigned char>('A') &&
      uc <= static_cast<unsigned char>('Z')) {
    return static_cast<unsigned char>(uc - static_cast<unsigned char>('A') +
                                      static_cast<unsigned char>('a'));
  }
  return uc;
}

bool IsAsciiHex(char ch) {
  const auto uc = static_cast<unsigned char>(ch);
  return (uc >= static_cast<unsigned char>('0') &&
          uc <= static_cast<unsigned char>('9')) ||
         (uc >= static_cast<unsigned char>('a') &&
          uc <= static_cast<unsigned char>('f')) ||
         (uc >= static_cast<unsigned char>('A') &&
          uc <= static_cast<unsigned char>('F'));
}

bool ContainsNulByte(const std::string& value) {
  return value.find('\0') != std::string::npos;
}

}  // namespace

BackupVerifyResult VerifyProfileBundleDigest(const std::string& bundle_json,
                                             const std::string& expected_sha256) {
  BackupVerifyResult result;
  result.byte_length = bundle_json.size();

  if (bundle_json.empty() || bundle_json.size() > kMaxBackupBundleBytes ||
      ContainsNulByte(bundle_json) || ContainsNulByte(expected_sha256)) {
    result.valid = false;
    return result;
  }

  if (expected_sha256.size() <= kSha256HexLength) {
    result.expected_sha256 = expected_sha256;
  }

  result.computed_sha256 = Sha256Hex(bundle_json);

  if (expected_sha256.size() != kSha256HexLength ||
      result.computed_sha256.size() != kSha256HexLength) {
    result.valid = false;
    return result;
  }

  for (char ch : expected_sha256) {
    if (!IsAsciiHex(ch)) {
      result.valid = false;
      return result;
    }
  }

  unsigned char diff = 0;
  for (std::size_t i = 0; i < kSha256HexLength; ++i) {
    diff = static_cast<unsigned char>(
        diff | static_cast<unsigned char>(AsciiLower(result.computed_sha256[i]) ^
                                          AsciiLower(expected_sha256[i])));
  }
  result.valid = (diff == 0);
  return result;
}

}  // namespace prismd
