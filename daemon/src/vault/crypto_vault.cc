// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "crypto_vault.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <memory>
#include <vector>

namespace prismd {

namespace {

constexpr int kPbkdf2Iterations = 200000;

static_assert(kAes256GcmSaltBytes <=
                  static_cast<std::size_t>(std::numeric_limits<int>::max()),
              "kAes256GcmSaltBytes must fit in int");
static_assert(kAes256GcmIvBytes <=
                  static_cast<std::size_t>(std::numeric_limits<int>::max()),
              "kAes256GcmIvBytes must fit in int");
static_assert(kAes256GcmKeyBytes <=
                  static_cast<std::size_t>(std::numeric_limits<int>::max()),
              "kAes256GcmKeyBytes must fit in int");
static_assert(kAes256GcmTagBytes <=
                  static_cast<std::size_t>(std::numeric_limits<int>::max()),
              "kAes256GcmTagBytes must fit in int");
static_assert(kMaxVaultPassphraseBytes <=
                  static_cast<std::size_t>(std::numeric_limits<int>::max()),
              "kMaxVaultPassphraseBytes must fit in int");
static_assert(
    kMaxVaultPlaintextBytes <=
        static_cast<std::size_t>(std::numeric_limits<int>::max()) -
            kAes256GcmTagBytes,
    "kMaxVaultPlaintextBytes + tag must fit in int");
static_assert(kMaxVaultPlaintextBytes <=
                  std::numeric_limits<std::size_t>::max() / 2,
              "kMaxVaultPlaintextBytes * 2 must not overflow size_t");
static_assert(kMaxVaultCiphertextHexBytes == kMaxVaultPlaintextBytes * 2,
              "kMaxVaultCiphertextHexBytes must equal 2x plaintext max");
static_assert(
    kMaxBase64InputBytes <=
        (std::numeric_limits<std::size_t>::max() / 4) * 3 - 2,
    "Base64 output size must not overflow size_t");

struct EvpCipherCtxDeleter {
  void operator()(EVP_CIPHER_CTX* ctx) const noexcept {
    if (ctx != nullptr) {
      EVP_CIPHER_CTX_free(ctx);
    }
  }
};

struct EvpMdCtxDeleter {
  void operator()(EVP_MD_CTX* ctx) const noexcept {
    if (ctx != nullptr) {
      EVP_MD_CTX_free(ctx);
    }
  }
};

using EvpCipherCtxPtr = std::unique_ptr<EVP_CIPHER_CTX, EvpCipherCtxDeleter>;
using EvpMdCtxPtr = std::unique_ptr<EVP_MD_CTX, EvpMdCtxDeleter>;

struct ScopedCleanse {
  void* ptr = nullptr;
  std::size_t len = 0;

  ScopedCleanse(void* p, std::size_t n) noexcept : ptr(p), len(n) {}

  ~ScopedCleanse() noexcept {
    if (ptr != nullptr && len > 0) {
      OPENSSL_cleanse(ptr, len);
    }
  }

  ScopedCleanse(const ScopedCleanse&) = delete;
  ScopedCleanse& operator=(const ScopedCleanse&) = delete;
  ScopedCleanse(ScopedCleanse&&) = delete;
  ScopedCleanse& operator=(ScopedCleanse&&) = delete;
};

std::string BytesToHex(const unsigned char* data, std::size_t len) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  if (data == nullptr || len == 0 ||
      len > std::numeric_limits<std::size_t>::max() / 2) {
    return out;
  }
  out.reserve(len * 2);
  for (std::size_t i = 0; i < len; ++i) {
    out.push_back(kHex[(data[i] >> 4) & 0x0F]);
    out.push_back(kHex[data[i] & 0x0F]);
  }
  return out;
}

std::optional<std::vector<unsigned char>> HexToBytes(std::string_view hex,
                                                     std::size_t max_bytes) {
  if ((hex.size() % 2) != 0) {
    return std::nullopt;
  }
  if (!hex.empty() && hex.data() == nullptr) {
    return std::nullopt;
  }
  const std::size_t byte_len = hex.size() / 2;
  if (byte_len > max_bytes) {
    return std::nullopt;
  }
  std::vector<unsigned char> out;
  out.reserve(byte_len);
  auto nibble = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  for (std::size_t i = 0; i < hex.size(); i += 2) {
    const int hi = nibble(hex[i]);
    const int lo = nibble(hex[i + 1]);
    if (hi < 0 || lo < 0) {
      return std::nullopt;
    }
    out.push_back(static_cast<unsigned char>((hi << 4) | lo));
  }
  return out;
}

}  // namespace

std::string Sha256Hex(std::string_view data) {
  try {
    if (!data.empty() && data.data() == nullptr) {
      return "";
    }
    EvpMdCtxPtr ctx(EVP_MD_CTX_new());
    if (!ctx) {
      return "";
    }
    if (EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1) {
      return "";
    }
    if (!data.empty()) {
      if (EVP_DigestUpdate(ctx.get(), data.data(), data.size()) != 1) {
        return "";
      }
    }
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int dlen = 0;
    if (EVP_DigestFinal_ex(ctx.get(), digest.data(), &dlen) != 1 ||
        dlen > digest.size()) {
      return "";
    }
    return BytesToHex(digest.data(), dlen);
  } catch (...) {
    return "";
  }
}

std::string Sha256FileHex(const std::string& path) {
  try {
    if (path.empty() || path.find('\0') != std::string::npos) {
      return "";
    }
    std::ifstream fh(path, std::ios::binary);
    if (!fh) {
      return "";
    }
    EvpMdCtxPtr ctx(EVP_MD_CTX_new());
    if (!ctx) {
      return "";
    }
    if (EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1) {
      return "";
    }
    std::array<char, 16384> buf{};
    ScopedCleanse buf_guard(buf.data(), buf.size());
    while (fh.good()) {
      fh.read(buf.data(), static_cast<std::streamsize>(buf.size()));
      const auto got = fh.gcount();
      if (got > 0) {
        if (EVP_DigestUpdate(ctx.get(), buf.data(),
                             static_cast<std::size_t>(got)) != 1) {
          return "";
        }
      }
    }
    if (fh.bad()) {
      return "";
    }
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int dlen = 0;
    if (EVP_DigestFinal_ex(ctx.get(), digest.data(), &dlen) != 1 ||
        dlen > digest.size()) {
      return "";
    }
    return BytesToHex(digest.data(), dlen);
  } catch (...) {
    return "";
  }
}

std::string Base64Encode(std::string_view input) {
  try {
    if (input.empty() || input.data() == nullptr ||
        input.size() > kMaxBase64InputBytes) {
      return "";
    }
    static constexpr char kB64[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((input.size() + 2) / 3) * 4);
    std::size_t i = 0;
    while (i < input.size()) {
      const uint32_t a = static_cast<unsigned char>(input[i++]);
      const uint32_t b =
          (i < input.size()) ? static_cast<unsigned char>(input[i++]) : 0;
      const uint32_t c =
          (i < input.size()) ? static_cast<unsigned char>(input[i++]) : 0;
      const uint32_t triple = (a << 16) | (b << 8) | c;
      out.push_back(kB64[(triple >> 18) & 0x3F]);
      out.push_back(kB64[(triple >> 12) & 0x3F]);
      out.push_back(kB64[(triple >> 6) & 0x3F]);
      out.push_back(kB64[triple & 0x3F]);
    }
    const std::size_t mod = input.size() % 3;
    if (mod == 1) {
      out[out.size() - 1] = '=';
      out[out.size() - 2] = '=';
    } else if (mod == 2) {
      out[out.size() - 1] = '=';
    }
    return out;
  } catch (...) {
    return "";
  }
}

std::optional<EncryptedEnvelope> EncryptAes256Gcm(std::string_view plaintext,
                                                  std::string_view passphrase) {
  try {
    if (passphrase.empty() || passphrase.data() == nullptr ||
        passphrase.size() > kMaxVaultPassphraseBytes ||
        passphrase.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max())) {
      return std::nullopt;
    }
    if (plaintext.size() > kMaxVaultPlaintextBytes ||
        plaintext.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max()) -
                kAes256GcmTagBytes ||
        plaintext.size() >
            std::numeric_limits<std::size_t>::max() - kAes256GcmTagBytes) {
      return std::nullopt;
    }
    if (!plaintext.empty() && plaintext.data() == nullptr) {
      return std::nullopt;
    }

    std::array<unsigned char, kAes256GcmSaltBytes> salt{};
    std::array<unsigned char, kAes256GcmIvBytes> iv{};
    std::array<unsigned char, kAes256GcmKeyBytes> key{};
    std::array<unsigned char, kAes256GcmTagBytes> tag{};
    ScopedCleanse key_guard(key.data(), key.size());

    if (RAND_bytes(salt.data(), static_cast<int>(salt.size())) != 1) {
      return std::nullopt;
    }
    if (RAND_bytes(iv.data(), static_cast<int>(iv.size())) != 1) {
      return std::nullopt;
    }

    if (PKCS5_PBKDF2_HMAC(passphrase.data(), static_cast<int>(passphrase.size()),
                          salt.data(), static_cast<int>(salt.size()),
                          kPbkdf2Iterations, EVP_sha256(),
                          static_cast<int>(key.size()), key.data()) != 1) {
      return std::nullopt;
    }

    EvpCipherCtxPtr ctx(EVP_CIPHER_CTX_new());
    if (!ctx) {
      return std::nullopt;
    }

    std::vector<unsigned char> ct(plaintext.size() + kAes256GcmTagBytes);
    int len = 0;
    std::size_t total = 0;
    bool ok = (EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr,
                                  nullptr) == 1) &&
              (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN,
                                   static_cast<int>(iv.size()), nullptr) == 1) &&
              (EVP_EncryptInit_ex(ctx.get(), nullptr, nullptr, key.data(),
                                  iv.data()) == 1);
    if (ok && !plaintext.empty()) {
      ok = (EVP_EncryptUpdate(
                ctx.get(), ct.data(), &len,
                reinterpret_cast<const unsigned char*>(plaintext.data()),
                static_cast<int>(plaintext.size())) == 1) &&
           (len >= 0) && (static_cast<std::size_t>(len) <= ct.size());
      if (ok) {
        total += static_cast<std::size_t>(len);
      }
    }
    if (ok) {
      len = 0;
      ok = (EVP_EncryptFinal_ex(ctx.get(), ct.data() + total, &len) == 1) &&
           (len >= 0) && (static_cast<std::size_t>(len) <= ct.size() - total);
      if (ok) {
        total += static_cast<std::size_t>(len);
      }
    }
    if (ok) {
      ok = (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG,
                                static_cast<int>(tag.size()), tag.data()) == 1);
    }
    if (!ok || total != plaintext.size()) {
      return std::nullopt;
    }

    EncryptedEnvelope env;
    env.salt_hex = BytesToHex(salt.data(), salt.size());
    env.iv_hex = BytesToHex(iv.data(), iv.size());
    env.tag_hex = BytesToHex(tag.data(), tag.size());
    env.ciphertext_hex = BytesToHex(ct.data(), total);
    return env;
  } catch (...) {
    return std::nullopt;
  }
}

std::optional<std::string> DecryptAes256Gcm(const EncryptedEnvelope& env,
                                            std::string_view passphrase) {
  try {
    if (passphrase.empty() || passphrase.data() == nullptr ||
        passphrase.size() > kMaxVaultPassphraseBytes ||
        passphrase.size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max())) {
      return std::nullopt;
    }
    if (env.salt_hex.size() != kAes256GcmSaltBytes * 2 ||
        env.iv_hex.size() != kAes256GcmIvBytes * 2 ||
        env.tag_hex.size() != kAes256GcmTagBytes * 2) {
      return std::nullopt;
    }
    if (env.ciphertext_hex.size() > kMaxVaultCiphertextHexBytes ||
        (env.ciphertext_hex.size() % 2) != 0) {
      return std::nullopt;
    }

    auto salt = HexToBytes(env.salt_hex, kAes256GcmSaltBytes);
    auto iv = HexToBytes(env.iv_hex, kAes256GcmIvBytes);
    auto tag = HexToBytes(env.tag_hex, kAes256GcmTagBytes);
    auto ct = HexToBytes(env.ciphertext_hex, kMaxVaultPlaintextBytes);
    if (!salt || !iv || !tag || !ct ||
        salt->size() != kAes256GcmSaltBytes ||
        iv->size() != kAes256GcmIvBytes ||
        tag->size() != kAes256GcmTagBytes ||
        ct->size() > kMaxVaultPlaintextBytes ||
        ct->size() >
            static_cast<std::size_t>(std::numeric_limits<int>::max()) -
                kAes256GcmTagBytes ||
        ct->size() >
            std::numeric_limits<std::size_t>::max() - kAes256GcmTagBytes) {
      return std::nullopt;
    }

    std::array<unsigned char, kAes256GcmKeyBytes> key{};
    ScopedCleanse key_guard(key.data(), key.size());

    if (PKCS5_PBKDF2_HMAC(passphrase.data(), static_cast<int>(passphrase.size()),
                          salt->data(), static_cast<int>(salt->size()),
                          kPbkdf2Iterations, EVP_sha256(),
                          static_cast<int>(key.size()), key.data()) != 1) {
      return std::nullopt;
    }

    EvpCipherCtxPtr ctx(EVP_CIPHER_CTX_new());
    if (!ctx) {
      return std::nullopt;
    }

    std::vector<unsigned char> pt(ct->size() + kAes256GcmTagBytes);
    ScopedCleanse pt_guard(pt.data(), pt.size());

    int len = 0;
    std::size_t total = 0;
    bool ok = (EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr,
                                  nullptr) == 1) &&
              (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN,
                                   static_cast<int>(iv->size()), nullptr) == 1) &&
              (EVP_DecryptInit_ex(ctx.get(), nullptr, nullptr, key.data(),
                                  iv->data()) == 1);
    if (ok && !ct->empty()) {
      ok = (EVP_DecryptUpdate(ctx.get(), pt.data(), &len, ct->data(),
                              static_cast<int>(ct->size())) == 1) &&
           (len >= 0) && (static_cast<std::size_t>(len) <= pt.size());
      if (ok) {
        total += static_cast<std::size_t>(len);
      }
    }
    if (ok) {
      ok = (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG,
                                static_cast<int>(tag->size()), tag->data()) == 1);
    }
    if (ok) {
      len = 0;
      ok = (EVP_DecryptFinal_ex(ctx.get(), pt.data() + total, &len) == 1) &&
           (len >= 0) && (static_cast<std::size_t>(len) <= pt.size() - total);
      if (ok) {
        total += static_cast<std::size_t>(len);
      }
    }
    if (!ok || total != ct->size()) {
      return std::nullopt;
    }

    return std::string(reinterpret_cast<const char*>(pt.data()), total);
  } catch (...) {
    return std::nullopt;
  }
}

}  // namespace prismd
