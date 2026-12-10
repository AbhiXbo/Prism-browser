// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Tests for TOTP RFC 6238 and CryptoVault Hardening

#include "crypto_vault.h"
#include "totp_rfc6238.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

bool IsValidHex(const std::string& hex) {
  if (hex.size() % 2 != 0) {
    return false;
  }
  for (unsigned char ch : hex) {
    if (std::isxdigit(ch) == 0) {
      return false;
    }
  }
  return true;
}

std::string FlipHexNibble(std::string hex, std::size_t index) {
  PRISM_REQUIRE(index < hex.size());
  hex[index] = (hex[index] == '0') ? '1' : '0';
  return hex;
}

void TestTotpRfc6238StandardVectors() {
  // RFC 6238 Appendix B SHA-1 test secret ("12345678901234567890" in Base32).
  constexpr const char* kRfcSecret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";

  struct RfcVector {
    int64_t timestamp;
    const char* expected_8;
    const char* expected_6;
    uint64_t expected_remaining;
  };
  constexpr RfcVector kVectors[] = {
      {59, "94287082", "287082", 1},
      {1111111109, "07081804", "081804", 1},
      {1111111111, "14050471", "050471", 29},
      {1234567890, "89005924", "005924", 30},
      {2000000000, "69279037", "279037", 10},
      {20000000000LL, "65353130", "353130", 10},
  };

  for (const auto& vec : kVectors) {
    const prismd::TotpResult r8 =
        prismd::GenerateTotpRfc6238(kRfcSecret, vec.timestamp, 30, 8);
    PRISM_REQUIRE(r8.ok);
    PRISM_REQUIRE(r8.code == vec.expected_8);
    PRISM_REQUIRE(r8.code.size() == 8);
    PRISM_REQUIRE(r8.remaining_seconds == vec.expected_remaining);
    PRISM_REQUIRE(r8.error.empty());

    const prismd::TotpResult r6 =
        prismd::GenerateTotpRfc6238(kRfcSecret, vec.timestamp, 30, 6);
    PRISM_REQUIRE(r6.ok);
    PRISM_REQUIRE(r6.code == vec.expected_6);
    PRISM_REQUIRE(r6.code.size() == 6);
    PRISM_REQUIRE(r6.remaining_seconds == vec.expected_remaining);
    PRISM_REQUIRE(r6.error.empty());
  }

  // Case-insensitive Base32 with whitespace, hyphens, and '=' padding.
  {
    const prismd::TotpResult normalized = prismd::GenerateTotpRfc6238(
        "  gezd-gnbv\tgy3t qojq\r\ngezd-gnbv-gy3t-qojq====  ", 1234567890, 30,
        6);
    PRISM_REQUIRE(normalized.ok);
    PRISM_REQUIRE(normalized.code == "005924");
    PRISM_REQUIRE(normalized.remaining_seconds == 30);
    PRISM_REQUIRE(normalized.error.empty());
  }

  // Counter window transitions cleanly at period boundaries.
  {
    const auto win_start = prismd::GenerateTotpRfc6238(kRfcSecret, 30, 30, 6);
    const auto win_end = prismd::GenerateTotpRfc6238(kRfcSecret, 59, 30, 6);
    const auto next_win = prismd::GenerateTotpRfc6238(kRfcSecret, 60, 30, 6);
    PRISM_REQUIRE(win_start.ok && win_end.ok && next_win.ok);
    PRISM_REQUIRE(win_start.code == win_end.code);
    PRISM_REQUIRE(win_start.remaining_seconds == 30);
    PRISM_REQUIRE(win_end.remaining_seconds == 1);
    PRISM_REQUIRE(next_win.remaining_seconds == 30);
    PRISM_REQUIRE(next_win.code != win_end.code);
  }
}

void TestTotpEmptyAndInvalidBase32Rejection() {
  // Empty and separator/padding-only secrets must fail cleanly.
  const std::vector<std::string> empty_like_secrets = {
      "",
      "   ",
      "\t\r\n",
      "----",
      "====",
      "  \t - = \r\n ",
      "A",  // Only 5 bits decoded (< 1 byte).
  };
  for (const auto& secret : empty_like_secrets) {
    const prismd::TotpResult res =
        prismd::GenerateTotpRfc6238(secret, 59, 30, 6);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(res.code.empty());
    PRISM_REQUIRE(!res.error.empty());
  }

  // Invalid Base32 characters (digits 0, 1, 8, 9, punctuation, NUL, non-ASCII).
  const std::vector<std::string> invalid_base32_secrets = {
      "GEZDGNBV0",
      "GEZDGNBV1",
      "GEZDGNBV8",
      "GEZDGNBV9",
      "GEZD!GNBV",
      "GEZD@GNBV",
      "GEZD/GNBV",
      "GEZD+GNBV",
      "GEZD_GNBV",
      std::string("GEZD\0GNBV", 9),
      std::string("GEZD\x01GNBV", 9),
      std::string("GEZD\xFFGNBV", 9),
  };
  for (const auto& secret : invalid_base32_secrets) {
    const prismd::TotpResult res =
        prismd::GenerateTotpRfc6238(secret, 59, 30, 6);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(res.code.empty());
    PRISM_REQUIRE(!res.error.empty());
  }
}

void TestTotpOversizedSecretRejection() {
  // Valid secrets within the 1024-char ceiling succeed.
  {
    const std::string within_limit(1024, 'A');
    const prismd::TotpResult res =
        prismd::GenerateTotpRfc6238(within_limit, 59, 30, 6);
    PRISM_REQUIRE(res.ok);
    PRISM_REQUIRE(res.code.size() == 6);
    PRISM_REQUIRE(res.error.empty());
  }

  // Secrets exceeding 1024 characters must be rejected.
  const std::vector<std::string> oversized_secrets = {
      std::string(1025, 'A'),
      std::string(2048, 'G'),
      std::string(4096, '2'),
      std::string(1025, ' ') + "GEZDGNBVGY3TQOJQ",
  };
  for (const auto& secret : oversized_secrets) {
    const prismd::TotpResult res =
        prismd::GenerateTotpRfc6238(secret, 59, 30, 6);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(res.code.empty());
    PRISM_REQUIRE(!res.error.empty());
  }
}

void TestTotpInvalidDigitsAndPeriodHandling() {
  constexpr const char* kRfcSecret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";

  // Zero period is invalid.
  {
    const prismd::TotpResult res =
        prismd::GenerateTotpRfc6238(kRfcSecret, 59, 0, 6);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(res.code.empty());
    PRISM_REQUIRE(!res.error.empty());
  }

  // Invalid digit counts (0 and > 10) must be rejected.
  const std::vector<uint32_t> bad_digits = {
      0, 11, 12, 100, std::numeric_limits<uint32_t>::max(),
  };
  for (uint32_t digits : bad_digits) {
    const prismd::TotpResult res =
        prismd::GenerateTotpRfc6238(kRfcSecret, 59, 30, digits);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(res.code.empty());
    PRISM_REQUIRE(!res.error.empty());
  }

  // Custom valid period (60s) computes remaining seconds accurately.
  {
    const prismd::TotpResult res =
        prismd::GenerateTotpRfc6238(kRfcSecret, 100, 60, 6);
    PRISM_REQUIRE(res.ok);
    PRISM_REQUIRE(res.code.size() == 6);
    for (unsigned char ch : res.code) {
      PRISM_REQUIRE(std::isdigit(ch) != 0);
    }
    PRISM_REQUIRE(res.remaining_seconds == 20);
    PRISM_REQUIRE(res.error.empty());
  }
}

void TestCryptoVaultRoundTripAndEmptyPlaintext() {
  const std::string passphrase = "prism-vault-hardening-passphrase-2026!";

  // Standard structured JSON plaintext round-trip.
  {
    const std::string plaintext =
        R"({"vault":"v1","profile":"ops-eu","secret":"s3cr3t-token-99"})";
    const auto env = prismd::EncryptAes256Gcm(plaintext, passphrase);
    PRISM_REQUIRE(env.has_value());
    PRISM_REQUIRE(env->salt_hex.size() == 32);
    PRISM_REQUIRE(env->iv_hex.size() == 24);
    PRISM_REQUIRE(env->tag_hex.size() == 32);
    PRISM_REQUIRE(env->ciphertext_hex.size() == plaintext.size() * 2);
    PRISM_REQUIRE(IsValidHex(env->salt_hex));
    PRISM_REQUIRE(IsValidHex(env->iv_hex));
    PRISM_REQUIRE(IsValidHex(env->tag_hex));
    PRISM_REQUIRE(IsValidHex(env->ciphertext_hex));

    const auto decrypted = prismd::DecryptAes256Gcm(*env, passphrase);
    PRISM_REQUIRE(decrypted.has_value());
    PRISM_REQUIRE(*decrypted == plaintext);
  }

  // Binary plaintext with embedded NUL bytes and full 0x00..0xFF byte range.
  {
    std::string binary_plaintext;
    binary_plaintext.reserve(256);
    for (int i = 0; i < 256; ++i) {
      binary_plaintext.push_back(static_cast<char>(i));
    }
    const auto env = prismd::EncryptAes256Gcm(binary_plaintext, passphrase);
    PRISM_REQUIRE(env.has_value());
    PRISM_REQUIRE(env->ciphertext_hex.size() == binary_plaintext.size() * 2);

    const auto decrypted = prismd::DecryptAes256Gcm(*env, passphrase);
    PRISM_REQUIRE(decrypted.has_value());
    PRISM_REQUIRE(decrypted->size() == binary_plaintext.size());
    PRISM_REQUIRE(*decrypted == binary_plaintext);
  }

  // Empty plaintext encrypts with a valid GCM authentication tag and round-trips to "".
  {
    const auto env = prismd::EncryptAes256Gcm("", passphrase);
    PRISM_REQUIRE(env.has_value());
    PRISM_REQUIRE(env->salt_hex.size() == 32);
    PRISM_REQUIRE(env->iv_hex.size() == 24);
    PRISM_REQUIRE(env->tag_hex.size() == 32);
    PRISM_REQUIRE(env->ciphertext_hex.empty());

    const auto decrypted = prismd::DecryptAes256Gcm(*env, passphrase);
    PRISM_REQUIRE(decrypted.has_value());
    PRISM_REQUIRE(decrypted->empty());

    // Tampering with the authentication tag of an empty plaintext must fail.
    prismd::EncryptedEnvelope tampered_empty = *env;
    tampered_empty.tag_hex = FlipHexNibble(tampered_empty.tag_hex, 0);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(tampered_empty, passphrase).has_value());
  }

  // Empty passphrase is rejected for encryption.
  {
    PRISM_REQUIRE(!prismd::EncryptAes256Gcm("secret", "").has_value());
    PRISM_REQUIRE(!prismd::EncryptAes256Gcm("", "").has_value());
  }
}

void TestCryptoVaultTamperedCiphertextAndEnvelopeRejection() {
  const std::string passphrase = "integrity-check-passphrase-42";
  const std::string plaintext = "sensitive-profile-session-state-payload";

  const auto env_opt = prismd::EncryptAes256Gcm(plaintext, passphrase);
  PRISM_REQUIRE(env_opt.has_value());
  const prismd::EncryptedEnvelope& env = *env_opt;

  // Flipping ciphertext nibbles at start, middle, and end fails GCM tag check.
  for (std::size_t idx :
       {std::size_t{0}, env.ciphertext_hex.size() / 2,
        env.ciphertext_hex.size() - 1}) {
    prismd::EncryptedEnvelope mutated = env;
    mutated.ciphertext_hex = FlipHexNibble(mutated.ciphertext_hex, idx);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(mutated, passphrase).has_value());
  }

  // Truncated and extended ciphertext rejected.
  {
    prismd::EncryptedEnvelope truncated = env;
    truncated.ciphertext_hex.resize(truncated.ciphertext_hex.size() - 2);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(truncated, passphrase).has_value());

    prismd::EncryptedEnvelope extended = env;
    extended.ciphertext_hex += "00";
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(extended, passphrase).has_value());
  }

  // Tampered tag, IV, or salt rejected.
  {
    prismd::EncryptedEnvelope bad_tag = env;
    bad_tag.tag_hex = FlipHexNibble(bad_tag.tag_hex, 15);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_tag, passphrase).has_value());

    prismd::EncryptedEnvelope bad_iv = env;
    bad_iv.iv_hex = FlipHexNibble(bad_iv.iv_hex, 7);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_iv, passphrase).has_value());

    prismd::EncryptedEnvelope bad_salt = env;
    bad_salt.salt_hex = FlipHexNibble(bad_salt.salt_hex, 3);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_salt, passphrase).has_value());
  }

  // Malformed hex and wrong field lengths rejected cleanly.
  {
    prismd::EncryptedEnvelope odd_hex = env;
    odd_hex.ciphertext_hex.pop_back();
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(odd_hex, passphrase).has_value());

    prismd::EncryptedEnvelope non_hex = env;
    non_hex.ciphertext_hex[0] = 'z';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex, passphrase).has_value());

    prismd::EncryptedEnvelope short_iv = env;
    short_iv.iv_hex.resize(22);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_iv, passphrase).has_value());

    prismd::EncryptedEnvelope short_salt = env;
    short_salt.salt_hex.resize(30);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_salt, passphrase).has_value());

    prismd::EncryptedEnvelope short_tag = env;
    short_tag.tag_hex.resize(30);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_tag, passphrase).has_value());
  }
}

void TestCryptoVaultWrongPassphraseRejection() {
  const std::string correct_pass = "correct-horse-battery-staple";
  const std::string plaintext = "vault-key-verification-payload";

  const auto env = prismd::EncryptAes256Gcm(plaintext, correct_pass);
  PRISM_REQUIRE(env.has_value());

  const std::vector<std::string> wrong_passphrases = {
      "",
      "wrong-horse-battery-staple",
      "correct-horse-battery-stapl",
      "correct-horse-battery-staple ",
      " correct-horse-battery-staple",
      "Correct-horse-battery-staple",
      "correct-horse-battery-staple!",
  };
  for (const auto& wrong : wrong_passphrases) {
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(*env, wrong).has_value());
  }

  // Original passphrase still succeeds.
  const auto ok = prismd::DecryptAes256Gcm(*env, correct_pass);
  PRISM_REQUIRE(ok.has_value());
  PRISM_REQUIRE(*ok == plaintext);
}

void TestCryptoVaultDistinctNoncesAcrossRepeatedEncryptions() {
  const std::string passphrase = "nonce-uniqueness-passphrase";
  const std::string plaintext = "identical-plaintext-for-nonce-test";
  constexpr std::size_t kIterations = 5;

  std::set<std::string> seen_ivs;
  std::set<std::string> seen_salts;
  std::set<std::string> seen_ciphertexts;
  std::set<std::string> seen_tags;

  for (std::size_t i = 0; i < kIterations; ++i) {
    const auto env = prismd::EncryptAes256Gcm(plaintext, passphrase);
    PRISM_REQUIRE(env.has_value());
    PRISM_REQUIRE(env->iv_hex.size() == 24);
    PRISM_REQUIRE(env->salt_hex.size() == 32);

    seen_ivs.insert(env->iv_hex);
    seen_salts.insert(env->salt_hex);
    seen_ciphertexts.insert(env->ciphertext_hex);
    seen_tags.insert(env->tag_hex);

    const auto decrypted = prismd::DecryptAes256Gcm(*env, passphrase);
    PRISM_REQUIRE(decrypted.has_value());
    PRISM_REQUIRE(*decrypted == plaintext);
  }

  PRISM_REQUIRE(seen_ivs.size() == kIterations);
  PRISM_REQUIRE(seen_salts.size() == kIterations);
  PRISM_REQUIRE(seen_ciphertexts.size() == kIterations);
  PRISM_REQUIRE(seen_tags.size() == kIterations);
}

}  // namespace

int main() {
  TestTotpRfc6238StandardVectors();
  TestTotpEmptyAndInvalidBase32Rejection();
  TestTotpOversizedSecretRejection();
  TestTotpInvalidDigitsAndPeriodHandling();
  TestCryptoVaultRoundTripAndEmptyPlaintext();
  TestCryptoVaultTamperedCiphertextAndEnvelopeRejection();
  TestCryptoVaultWrongPassphraseRejection();
  TestCryptoVaultDistinctNoncesAcrossRepeatedEncryptions();

  std::cout << "{\"suite\":\"prismd_totp_and_vault_hardening\","
               "\"status\":\"PASS\"}\n";
  return 0;
}
