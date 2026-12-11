// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Cryptographic Vault (OpenSSL PBKDF2-HMAC-SHA256 + AES-256-GCM + SHA-256)

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace prismd {

inline constexpr std::size_t kAes256GcmSaltBytes = 16;
inline constexpr std::size_t kAes256GcmIvBytes = 12;
inline constexpr std::size_t kAes256GcmKeyBytes = 32;
inline constexpr std::size_t kAes256GcmTagBytes = 16;

inline constexpr std::size_t kMaxVaultPassphraseBytes = 4096;
inline constexpr std::size_t kMaxVaultPlaintextBytes =
    std::size_t{64} * 1024 * 1024;
inline constexpr std::size_t kMaxVaultCiphertextHexBytes =
    kMaxVaultPlaintextBytes * 2;
inline constexpr std::size_t kMaxBase64InputBytes =
    std::size_t{64} * 1024 * 1024;

struct EncryptedEnvelope {
  std::string salt_hex;
  std::string iv_hex;
  std::string tag_hex;
  std::string ciphertext_hex;
};

std::string Sha256Hex(std::string_view data);
std::string Sha256FileHex(const std::string& path);
std::string Base64Encode(std::string_view input);

std::optional<EncryptedEnvelope> EncryptAes256Gcm(std::string_view plaintext,
                                                  std::string_view passphrase);

std::optional<std::string> DecryptAes256Gcm(const EncryptedEnvelope& env,
                                            std::string_view passphrase);

}  // namespace prismd
