// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Adversarial & Boundary Unit Tests for CryptoVault and SyncBundle

#include "../src/vault/crypto_vault.h"
#include "../src/profiles/profile_store.h"
#include "../src/vault/sync_bundle.h"

#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

class ScopedTempDir {
 public:
  explicit ScopedTempDir(std::string_view prefix) {
    static std::atomic<uint64_t> counter{0};
    const auto now_ns =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream name;
    name << prefix << '_' << static_cast<long long>(::getpid()) << '_' << now_ns
         << '_' << seq;
    path_ = std::filesystem::temp_directory_path() / name.str();
    std::error_code ec;
    std::filesystem::create_directories(path_, ec);
    PRISM_REQUIRE(!ec);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

char FlipHexChar(char c) {
  return (c == '0') ? '1' : '0';
}

std::string ToUpperAscii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

void TestCryptoVaultEdgeCases() {
  constexpr std::string_view kPassphrase = "vault-edge-passphrase-2026!@#";
  constexpr std::string_view kPlaintext =
      "prism-browser-aes256-gcm-adversarial-test-payload";

  // 1. Standard AES-256-GCM round-trip and randomized salt/IV check.
  const auto env1 = prismd::EncryptAes256Gcm(kPlaintext, kPassphrase);
  PRISM_REQUIRE(env1.has_value());
  PRISM_REQUIRE(env1->salt_hex.size() == 32);
  PRISM_REQUIRE(env1->iv_hex.size() == 24);
  PRISM_REQUIRE(env1->tag_hex.size() == 32);
  PRISM_REQUIRE(env1->ciphertext_hex.size() == kPlaintext.size() * 2);

  const auto dec1 = prismd::DecryptAes256Gcm(*env1, kPassphrase);
  PRISM_REQUIRE(dec1.has_value());
  PRISM_REQUIRE(*dec1 == kPlaintext);

  // Probabilistic encryption: encrypting identical plaintext produces distinct
  // salt, IV, tag, and ciphertext.
  const auto env2 = prismd::EncryptAes256Gcm(kPlaintext, kPassphrase);
  PRISM_REQUIRE(env2.has_value());
  PRISM_REQUIRE(env2->salt_hex != env1->salt_hex);
  PRISM_REQUIRE(env2->iv_hex != env1->iv_hex);
  PRISM_REQUIRE(env2->ciphertext_hex != env1->ciphertext_hex);
  PRISM_REQUIRE(env2->tag_hex != env1->tag_hex);
  const auto dec2 = prismd::DecryptAes256Gcm(*env2, kPassphrase);
  PRISM_REQUIRE(dec2.has_value());
  PRISM_REQUIRE(*dec2 == kPlaintext);

  // Uppercase hex decoding compatibility.
  {
    prismd::EncryptedEnvelope upper_env = *env1;
    upper_env.salt_hex = ToUpperAscii(upper_env.salt_hex);
    upper_env.iv_hex = ToUpperAscii(upper_env.iv_hex);
    upper_env.tag_hex = ToUpperAscii(upper_env.tag_hex);
    upper_env.ciphertext_hex = ToUpperAscii(upper_env.ciphertext_hex);
    const auto dec_upper = prismd::DecryptAes256Gcm(upper_env, kPassphrase);
    PRISM_REQUIRE(dec_upper.has_value());
    PRISM_REQUIRE(*dec_upper == kPlaintext);
  }

  // 2. Binary plaintext with embedded NUL bytes and large payload round-trip.
  {
    const std::string binary_pt("head\0mid\x01\x7f\x80\xfftail", 16);
    const auto bin_env = prismd::EncryptAes256Gcm(binary_pt, kPassphrase);
    PRISM_REQUIRE(bin_env.has_value());
    PRISM_REQUIRE(bin_env->ciphertext_hex.size() == binary_pt.size() * 2);
    const auto bin_dec = prismd::DecryptAes256Gcm(*bin_env, kPassphrase);
    PRISM_REQUIRE(bin_dec.has_value());
    PRISM_REQUIRE(bin_dec->size() == binary_pt.size());
    PRISM_REQUIRE(*bin_dec == binary_pt);

    const std::string large_pt(65536, 'P');
    const auto large_env = prismd::EncryptAes256Gcm(large_pt, kPassphrase);
    PRISM_REQUIRE(large_env.has_value());
    const auto large_dec = prismd::DecryptAes256Gcm(*large_env, kPassphrase);
    PRISM_REQUIRE(large_dec.has_value());
    PRISM_REQUIRE(*large_dec == large_pt);
  }

  // 3. Empty plaintext handling & empty passphrase rejection.
  {
    const auto empty_env = prismd::EncryptAes256Gcm("", kPassphrase);
    PRISM_REQUIRE(empty_env.has_value());
    PRISM_REQUIRE(empty_env->salt_hex.size() == 32);
    PRISM_REQUIRE(empty_env->iv_hex.size() == 24);
    PRISM_REQUIRE(empty_env->tag_hex.size() == 32);
    PRISM_REQUIRE(empty_env->ciphertext_hex.empty());

    const auto empty_dec = prismd::DecryptAes256Gcm(*empty_env, kPassphrase);
    PRISM_REQUIRE(empty_dec.has_value());
    PRISM_REQUIRE(empty_dec->empty());

    // Empty plaintext envelope still authenticates tag and passphrase.
    prismd::EncryptedEnvelope empty_bad_tag = *empty_env;
    empty_bad_tag.tag_hex[0] = FlipHexChar(empty_bad_tag.tag_hex[0]);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(empty_bad_tag, kPassphrase).has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*empty_env, "wrong-passphrase").has_value());

    // Empty passphrase is rejected for both encrypt and decrypt.
    PRISM_REQUIRE(!prismd::EncryptAes256Gcm(kPlaintext, "").has_value());
    PRISM_REQUIRE(!prismd::EncryptAes256Gcm("", "").has_value());
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(*env1, "").has_value());
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(*empty_env, "").has_value());
  }

  // 4. Tampered ciphertext, tag, IV, and salt rejection.
  {
    // Flip first, middle, and last hex characters of ciphertext.
    for (std::size_t idx :
         {std::size_t{0}, env1->ciphertext_hex.size() / 2,
          env1->ciphertext_hex.size() - 1}) {
      prismd::EncryptedEnvelope tampered = *env1;
      tampered.ciphertext_hex[idx] = FlipHexChar(tampered.ciphertext_hex[idx]);
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(tampered, kPassphrase).has_value());
    }

    // Truncated and extended ciphertext.
    {
      prismd::EncryptedEnvelope trunc_ct = *env1;
      trunc_ct.ciphertext_hex.resize(trunc_ct.ciphertext_hex.size() - 2);
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(trunc_ct, kPassphrase).has_value());

      prismd::EncryptedEnvelope ext_ct = *env1;
      ext_ct.ciphertext_hex += "00";
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(ext_ct, kPassphrase).has_value());
    }

    // Flip first and last hex characters of authentication tag.
    for (std::size_t idx : {std::size_t{0}, env1->tag_hex.size() - 1}) {
      prismd::EncryptedEnvelope tampered = *env1;
      tampered.tag_hex[idx] = FlipHexChar(tampered.tag_hex[idx]);
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(tampered, kPassphrase).has_value());
    }

    // Flip IV and salt.
    {
      prismd::EncryptedEnvelope bad_iv = *env1;
      bad_iv.iv_hex[0] = FlipHexChar(bad_iv.iv_hex[0]);
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_iv, kPassphrase).has_value());

      prismd::EncryptedEnvelope bad_salt = *env1;
      bad_salt.salt_hex[0] = FlipHexChar(bad_salt.salt_hex[0]);
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_salt, kPassphrase).has_value());
    }
  }

  // 5. Wrong passphrase / key rejection (different, case-mismatched, padded, truncated).
  {
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(*env1, "completely-wrong").has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*env1, "Vault-edge-passphrase-2026!@#").has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*env1, "vault-edge-passphrase-2026!@# ").has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*env1, "vault-edge-passphrase-2026!@").has_value());
  }

  // 6. Malformed hex and invalid field lengths (rejected before decryption).
  {
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(prismd::EncryptedEnvelope{}, kPassphrase).has_value());

    prismd::EncryptedEnvelope short_salt = *env1;
    short_salt.salt_hex.resize(30);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_salt, kPassphrase).has_value());

    prismd::EncryptedEnvelope long_salt = *env1;
    long_salt.salt_hex += "aa";
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(long_salt, kPassphrase).has_value());

    prismd::EncryptedEnvelope short_iv = *env1;
    short_iv.iv_hex.resize(22);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_iv, kPassphrase).has_value());

    prismd::EncryptedEnvelope long_iv = *env1;
    long_iv.iv_hex += "bb";
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(long_iv, kPassphrase).has_value());

    prismd::EncryptedEnvelope short_tag = *env1;
    short_tag.tag_hex.resize(30);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_tag, kPassphrase).has_value());

    prismd::EncryptedEnvelope odd_ct = *env1;
    odd_ct.ciphertext_hex.pop_back();
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(odd_ct, kPassphrase).has_value());

    prismd::EncryptedEnvelope non_hex_salt = *env1;
    non_hex_salt.salt_hex[0] = 'z';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex_salt, kPassphrase).has_value());

    prismd::EncryptedEnvelope non_hex_tag = *env1;
    non_hex_tag.tag_hex[1] = 'g';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex_tag, kPassphrase).has_value());

    prismd::EncryptedEnvelope non_hex_ct = *env1;
    non_hex_ct.ciphertext_hex[0] = '!';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex_ct, kPassphrase).has_value());
  }

  // 7. SHA-256 & Base64 helper boundary vectors.
  {
    PRISM_REQUIRE(
        prismd::Sha256Hex("") ==
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    PRISM_REQUIRE(prismd::Base64Encode("") == "");
    PRISM_REQUIRE(prismd::Base64Encode("f") == "Zg==");
    PRISM_REQUIRE(prismd::Base64Encode("fo") == "Zm8=");
    PRISM_REQUIRE(prismd::Base64Encode("foo") == "Zm9v");
    PRISM_REQUIRE(prismd::Sha256FileHex("/nonexistent/prismd/missing_file.bin").empty());
  }
}

void TestSyncBundleEdgeCases() {
  const std::string kPassphrase = "sync-bundle-master-passphrase-2026!";

  // 1. Encrypted bundle export/import round-trip (including deleted profile
  //    exclusion, delimiter sanitization, and engine normalization).
  {
    ScopedTempDir src_dir("prismd_sync_src");
    ScopedTempDir dst_dir("prismd_sync_dst");
    prismd::ProfileStore src_store(src_dir.path());
    prismd::ProfileStore dst_store(dst_dir.path());

    src_store.CreateProfile("Work", "anchor-win11-01", "chromium");
    src_store.CreateProfile("Research", "anchor-linux-02", "gecko");
    src_store.CreateProfile("Pipe|Name\nLine\r", "anchor|03", "unknown-engine");
    const auto deleted = src_store.CreateProfile("Temp", "anchor-del", "chromium");
    PRISM_REQUIRE(src_store.DeleteProfile(deleted.id));

    const auto exported = prismd::ExportEncryptedProfiles(src_store, kPassphrase);
    PRISM_REQUIRE(exported.ok);
    PRISM_REQUIRE(exported.error.empty());
    PRISM_REQUIRE(exported.profile_count == 3);
    PRISM_REQUIRE(!exported.envelope.salt_hex.empty());
    PRISM_REQUIRE(!exported.envelope.iv_hex.empty());
    PRISM_REQUIRE(!exported.envelope.tag_hex.empty());
    PRISM_REQUIRE(!exported.envelope.ciphertext_hex.empty());

    const auto imported =
        prismd::ImportEncryptedProfiles(dst_store, exported.envelope, kPassphrase);
    PRISM_REQUIRE(imported.ok);
    PRISM_REQUIRE(imported.error.empty());
    PRISM_REQUIRE(imported.imported_count == 3);

    const auto profiles = dst_store.ListProfiles();
    PRISM_REQUIRE(profiles.size() == 3);
    PRISM_REQUIRE(profiles[0].name == "Work");
    PRISM_REQUIRE(profiles[0].anchor_id == "anchor-win11-01");
    PRISM_REQUIRE(profiles[0].engine_flavor == "chromium");

    PRISM_REQUIRE(profiles[1].name == "Research");
    PRISM_REQUIRE(profiles[1].anchor_id == "anchor-linux-02");
    PRISM_REQUIRE(profiles[1].engine_flavor == "gecko");

    PRISM_REQUIRE(profiles[2].name == "Pipe Name Line ");
    PRISM_REQUIRE(profiles[2].anchor_id == "anchor 03");
    PRISM_REQUIRE(profiles[2].engine_flavor == "chromium");

    // 2. Wrong passphrase & empty passphrase rejection leave store untouched.
    ScopedTempDir untouched_dir("prismd_sync_untouched");
    prismd::ProfileStore untouched_store(untouched_dir.path());

    const auto wrong_pass = prismd::ImportEncryptedProfiles(
        untouched_store, exported.envelope, "wrong-sync-passphrase");
    PRISM_REQUIRE(!wrong_pass.ok);
    PRISM_REQUIRE(!wrong_pass.error.empty());
    PRISM_REQUIRE(wrong_pass.imported_count == 0);
    PRISM_REQUIRE(untouched_store.ListProfiles().empty());

    const auto empty_pass_import =
        prismd::ImportEncryptedProfiles(untouched_store, exported.envelope, "");
    PRISM_REQUIRE(!empty_pass_import.ok);
    PRISM_REQUIRE(!empty_pass_import.error.empty());
    PRISM_REQUIRE(empty_pass_import.imported_count == 0);
    PRISM_REQUIRE(untouched_store.ListProfiles().empty());

    const auto empty_pass_export = prismd::ExportEncryptedProfiles(src_store, "");
    PRISM_REQUIRE(!empty_pass_export.ok);
    PRISM_REQUIRE(!empty_pass_export.error.empty());
    PRISM_REQUIRE(empty_pass_export.profile_count == 0);

    // 3. Truncated & corrupted envelope rejection.
    {
      // Empty envelope
      const auto empty_env_res = prismd::ImportEncryptedProfiles(
          untouched_store, prismd::EncryptedEnvelope{}, kPassphrase);
      PRISM_REQUIRE(!empty_env_res.ok);
      PRISM_REQUIRE(!empty_env_res.error.empty());
      PRISM_REQUIRE(empty_env_res.imported_count == 0);

      // Truncated ciphertext (even byte boundary)
      prismd::EncryptedEnvelope trunc_ct = exported.envelope;
      trunc_ct.ciphertext_hex.resize(trunc_ct.ciphertext_hex.size() / 2 & ~std::size_t{1});
      const auto trunc_ct_res =
          prismd::ImportEncryptedProfiles(untouched_store, trunc_ct, kPassphrase);
      PRISM_REQUIRE(!trunc_ct_res.ok);
      PRISM_REQUIRE(trunc_ct_res.imported_count == 0);

      // Truncated ciphertext (odd hex nibble)
      prismd::EncryptedEnvelope odd_trunc_ct = exported.envelope;
      odd_trunc_ct.ciphertext_hex.pop_back();
      const auto odd_res =
          prismd::ImportEncryptedProfiles(untouched_store, odd_trunc_ct, kPassphrase);
      PRISM_REQUIRE(!odd_res.ok);
      PRISM_REQUIRE(odd_res.imported_count == 0);

      // Corrupted tag
      prismd::EncryptedEnvelope bad_tag = exported.envelope;
      bad_tag.tag_hex[0] = FlipHexChar(bad_tag.tag_hex[0]);
      const auto bad_tag_res =
          prismd::ImportEncryptedProfiles(untouched_store, bad_tag, kPassphrase);
      PRISM_REQUIRE(!bad_tag_res.ok);
      PRISM_REQUIRE(bad_tag_res.imported_count == 0);

      // Corrupted ciphertext byte
      prismd::EncryptedEnvelope bad_ct = exported.envelope;
      bad_ct.ciphertext_hex[0] = FlipHexChar(bad_ct.ciphertext_hex[0]);
      const auto bad_ct_res =
          prismd::ImportEncryptedProfiles(untouched_store, bad_ct, kPassphrase);
      PRISM_REQUIRE(!bad_ct_res.ok);
      PRISM_REQUIRE(bad_ct_res.imported_count == 0);

      // Truncated salt / IV / tag
      prismd::EncryptedEnvelope trunc_salt = exported.envelope;
      trunc_salt.salt_hex.resize(16);
      PRISM_REQUIRE(
          !prismd::ImportEncryptedProfiles(untouched_store, trunc_salt, kPassphrase).ok);

      prismd::EncryptedEnvelope trunc_iv = exported.envelope;
      trunc_iv.iv_hex.resize(12);
      PRISM_REQUIRE(
          !prismd::ImportEncryptedProfiles(untouched_store, trunc_iv, kPassphrase).ok);

      prismd::EncryptedEnvelope trunc_tag = exported.envelope;
      trunc_tag.tag_hex.resize(16);
      PRISM_REQUIRE(
          !prismd::ImportEncryptedProfiles(untouched_store, trunc_tag, kPassphrase).ok);

      PRISM_REQUIRE(untouched_store.ListProfiles().empty());
    }
  }

  // 4. Empty store export/import round-trip.
  {
    ScopedTempDir empty_src_dir("prismd_sync_empty_src");
    ScopedTempDir empty_dst_dir("prismd_sync_empty_dst");
    prismd::ProfileStore empty_src(empty_src_dir.path());
    prismd::ProfileStore empty_dst(empty_dst_dir.path());

    const auto exp = prismd::ExportEncryptedProfiles(empty_src, kPassphrase);
    PRISM_REQUIRE(exp.ok);
    PRISM_REQUIRE(exp.profile_count == 0);
    PRISM_REQUIRE(exp.envelope.ciphertext_hex.empty());

    const auto imp =
        prismd::ImportEncryptedProfiles(empty_dst, exp.envelope, kPassphrase);
    PRISM_REQUIRE(imp.ok);
    PRISM_REQUIRE(imp.imported_count == 0);
    PRISM_REQUIRE(empty_dst.ListProfiles().empty());
  }

  // 5. Corrupted/malformed decrypted payloads rejected atomically (zero partial commits).
  {
    ScopedTempDir corrupt_dir("prismd_sync_corrupt");
    prismd::ProfileStore corrupt_store(corrupt_dir.path());

    const char* kCorruptedPayloads[] = {
        "MalformedLineWithoutDelimiters\n",
        "OnlyOnePipe|anchor-1\n",
        "Too|Many|Pipes|chromium\n",
        "|anchor-1|chromium\n",
        "Work||chromium\n",
        "Work|anchor-1|webkit\n",
        // Valid first record followed by truncated/corrupted second record must fail atomically.
        "ValidProfile|anchor-ok|gecko\nTruncatedSecondRecord|anchor-2\n",
    };

    for (const char* bad_payload : kCorruptedPayloads) {
      const auto crafted_env = prismd::EncryptAes256Gcm(bad_payload, kPassphrase);
      PRISM_REQUIRE(crafted_env.has_value());
      const auto res =
          prismd::ImportEncryptedProfiles(corrupt_store, *crafted_env, kPassphrase);
      PRISM_REQUIRE(!res.ok);
      PRISM_REQUIRE(!res.error.empty());
      PRISM_REQUIRE(res.imported_count == 0);
      PRISM_REQUIRE(corrupt_store.ListProfiles().empty());
    }
  }
}

}  // namespace

int main() {
  TestCryptoVaultEdgeCases();
  TestSyncBundleEdgeCases();
  std::cout
      << R"({"suite":"prismd_vault_and_sync_bundle_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
