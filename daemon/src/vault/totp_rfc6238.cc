// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// RFC 6238 Time-Based One-Time Password (TOTP) Generator (HMAC-SHA1)

#include "totp_rfc6238.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace prismd {
namespace {

constexpr std::size_t kMaxEncodedSecretBytes = 1024;
constexpr uint32_t kMaxTotpPeriodSeconds = 3600;

bool DecodeBase32Rfc4648(const std::string& input,
                         std::vector<uint8_t>& out,
                         std::string& error) {
  out.clear();
  if (input.size() > kMaxEncodedSecretBytes) {
    error = "Base32 TOTP secret exceeds maximum allowed length (1024 bytes)";
    return false;
  }
  uint32_t buffer = 0;
  int bits_left = 0;

  for (char raw_ch : input) {
    const unsigned char ch = static_cast<unsigned char>(raw_ch);
    if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '-' ||
        ch == '=') {
      continue;
    }

    uint32_t val = 0;
    if (ch >= 'A' && ch <= 'Z') {
      val = static_cast<uint32_t>(ch - 'A');
    } else if (ch >= 'a' && ch <= 'z') {
      val = static_cast<uint32_t>(ch - 'a');
    } else if (ch >= '2' && ch <= '7') {
      val = static_cast<uint32_t>(ch - '2' + 26);
    } else {
      error = "Invalid Base32 character in TOTP secret";
      out.clear();
      return false;
    }

    buffer = (buffer << 5) | val;
    bits_left += 5;
    if (bits_left >= 8) {
      bits_left -= 8;
      out.push_back(static_cast<uint8_t>((buffer >> bits_left) & 0xFFu));
    }
  }

  if (out.empty()) {
    error = "Base32 TOTP secret is empty or too short";
    return false;
  }

  return true;
}

}  // namespace

TotpResult GenerateTotpRfc6238(const std::string& base32_secret,
                               int64_t unix_time,
                               uint32_t period,
                               uint32_t digits) {
  TotpResult result;

  if (period == 0 || period > kMaxTotpPeriodSeconds) {
    result.error = "TOTP period must be between 1 and 3600 seconds";
    return result;
  }
  if (digits == 0 || digits > 10) {
    result.error = "TOTP digits must be between 1 and 10";
    return result;
  }

  std::vector<uint8_t> key;
  if (!DecodeBase32Rfc4648(base32_secret, key, result.error)) {
    return result;
  }

  if (key.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
    OPENSSL_cleanse(key.data(), key.size());
    result.error = "Decoded TOTP secret exceeds supported key length";
    return result;
  }

  if (unix_time <= 0) {
    const auto now = std::chrono::system_clock::now();
    unix_time = std::chrono::duration_cast<std::chrono::seconds>(
                    now.time_since_epoch())
                    .count();
  }
  if (unix_time < 0) {
    OPENSSL_cleanse(key.data(), key.size());
    result.error = "System clock returned negative Unix timestamp";
    return result;
  }

  const uint64_t effective_time = static_cast<uint64_t>(unix_time);
  uint64_t counter = effective_time / static_cast<uint64_t>(period);
  const uint64_t remaining =
      static_cast<uint64_t>(period) -
      (effective_time % static_cast<uint64_t>(period));

  uint8_t counter_be[8];
  for (int i = 7; i >= 0; --i) {
    counter_be[i] = static_cast<uint8_t>(counter & 0xFFu);
    counter >>= 8;
  }

  unsigned char digest[EVP_MAX_MD_SIZE];
  unsigned int digest_len = 0;
  unsigned char* hmac_ptr =
      HMAC(EVP_sha1(), key.data(), static_cast<int>(key.size()), counter_be,
           sizeof(counter_be), digest, &digest_len);

  OPENSSL_cleanse(key.data(), key.size());

  if (hmac_ptr == nullptr || digest_len < 20) {
    OPENSSL_cleanse(digest, sizeof(digest));
    result.error = "OpenSSL HMAC-SHA1 computation failed";
    return result;
  }

  const std::size_t offset = static_cast<std::size_t>(digest[digest_len - 1] & 0x0Fu);
  const uint32_t binary_code =
      ((static_cast<uint32_t>(digest[offset] & 0x7Fu)) << 24) |
      ((static_cast<uint32_t>(digest[offset + 1] & 0xFFu)) << 16) |
      ((static_cast<uint32_t>(digest[offset + 2] & 0xFFu)) << 8) |
      (static_cast<uint32_t>(digest[offset + 3] & 0xFFu));

  uint64_t modulus = 1;
  for (uint32_t i = 0; i < digits; ++i) {
    modulus *= 10;
  }

  OPENSSL_cleanse(digest, sizeof(digest));
  const uint64_t otp_value = static_cast<uint64_t>(binary_code) % modulus;
  std::string code = std::to_string(otp_value);
  if (code.size() < digits) {
    code.insert(0, digits - code.size(), '0');
  }

  result.ok = true;
  result.code = std::move(code);
  result.remaining_seconds = remaining;
  result.error.clear();
  return result;
}

}  // namespace prismd
