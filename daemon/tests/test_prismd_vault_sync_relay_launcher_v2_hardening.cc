// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Adversarial Hardening Unit Test Suite v2 for:
//   - crypto_vault.{h,cc}
//   - sync_bundle.{h,cc}
//   - bundled_font_registry.{h,cc}
//   - profile_store.{h,cc}

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "bundled_font_registry.h"
#include "crypto_vault.h"
#include "profile_store.h"
#include "sync_bundle.h"

namespace {

std::size_t g_tests_passed = 0;
std::size_t g_assertions_passed = 0;

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
  ++g_assertions_passed;
}

bool HasRawControlOrDel(std::string_view text) {
  for (const char ch : text) {
    const auto u = static_cast<unsigned char>(ch);
    if (u < 0x20U || u == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool IsLowerHex(std::string_view s) {
  for (const char ch : s) {
    const bool ok = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    if (!ok) {
      return false;
    }
  }
  return true;
}

char FlipHexChar(char c) {
  return (c == '0') ? '1' : '0';
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& tag) {
    const auto ticks =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_sub6_v2_harden_" + tag + "_" + std::to_string(ticks));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;
};

// ============================================================================
// 1. crypto_vault.{h,cc} Adversarial Hardening Tests
// ============================================================================

void Test01_CryptoVaultEmptyAndBinaryRoundtrip() {
  const std::string passphrase = "sub6-vault-strong-passphrase-2026!";

  // Empty payload roundtrip.
  const auto empty_env = prismd::EncryptAes256Gcm("", passphrase);
  Require(empty_env.has_value(), "empty payload encryption must succeed");
  Require(empty_env->salt_hex.size() == prismd::kAes256GcmSaltBytes * 2,
          "empty payload salt_hex must be 32 hex chars");
  Require(empty_env->iv_hex.size() == prismd::kAes256GcmIvBytes * 2,
          "empty payload iv_hex must be 24 hex chars");
  Require(empty_env->tag_hex.size() == prismd::kAes256GcmTagBytes * 2,
          "empty payload tag_hex must be 32 hex chars");
  Require(empty_env->ciphertext_hex.empty(),
          "empty payload ciphertext_hex must be empty");
  Require(IsLowerHex(empty_env->salt_hex) && IsLowerHex(empty_env->iv_hex) &&
              IsLowerHex(empty_env->tag_hex),
          "empty payload envelope hex fields must be lowercase hex");

  const auto empty_dec = prismd::DecryptAes256Gcm(*empty_env, passphrase);
  Require(empty_dec.has_value(), "empty payload decryption must succeed");
  Require(empty_dec->empty(), "decrypted empty payload must be empty");

  // Binary payload with embedded NULs, control chars, high bytes, and UTF-8.
  std::string binary_payload;
  binary_payload.push_back('\0');
  binary_payload.append("prism-binary-\x01\x7f");
  binary_payload.push_back('\0');
  binary_payload.push_back(static_cast<char>(0x80));
  binary_payload.push_back(static_cast<char>(0xFF));
  binary_payload.append("\xE2\x9C\x93");
  binary_payload.push_back('\0');

  const auto bin_env = prismd::EncryptAes256Gcm(binary_payload, passphrase);
  Require(bin_env.has_value(), "binary payload encryption must succeed");
  Require(bin_env->ciphertext_hex.size() == binary_payload.size() * 2,
          "binary ciphertext hex length must equal 2x plaintext bytes");

  const auto bin_dec = prismd::DecryptAes256Gcm(*bin_env, passphrase);
  Require(bin_dec.has_value(), "binary payload decryption must succeed");
  Require(*bin_dec == binary_payload,
          "decrypted binary payload must match byte-for-byte");

  // SHA-256 and Base64 vectors + Sha256FileHex edge cases.
  Require(prismd::Sha256Hex("") ==
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "SHA-256 of empty string must match NIST vector");
  Require(prismd::Sha256Hex("abc") ==
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256 of 'abc' must match NIST vector");
  Require(prismd::Base64Encode("").empty(),
          "Base64Encode of empty string must be empty");
  Require(prismd::Base64Encode("f") == "Zg==", "Base64Encode('f') mismatch");
  Require(prismd::Base64Encode("fo") == "Zm8=", "Base64Encode('fo') mismatch");
  Require(prismd::Base64Encode("foo") == "Zm9v",
          "Base64Encode('foo') mismatch");
  Require(prismd::Base64Encode("foobar") == "Zm9vYmFy",
          "Base64Encode('foobar') mismatch");

  ScopedTempDir tmp("sha256file");
  const std::filesystem::path fpath = tmp.path / "sample.bin";
  {
    std::ofstream ofs(fpath, std::ios::binary);
    ofs.write(binary_payload.data(),
              static_cast<std::streamsize>(binary_payload.size()));
  }
  Require(prismd::Sha256FileHex(fpath.string()) ==
              prismd::Sha256Hex(binary_payload),
          "Sha256FileHex must match Sha256Hex on binary file");
  Require(prismd::Sha256FileHex("").empty(),
          "Sha256FileHex of empty path must return empty");
  Require(prismd::Sha256FileHex((tmp.path / "nonexistent.bin").string()).empty(),
          "Sha256FileHex of missing file must return empty");
  std::string nul_path = fpath.string();
  nul_path.push_back('\0');
  nul_path.append(".bak");
  Require(prismd::Sha256FileHex(nul_path).empty(),
          "Sha256FileHex with embedded NUL path must return empty");

  ++g_tests_passed;
}

void Test02_CryptoVaultUniqueNoncesAndSalts() {
  const std::string passphrase = "nonce-uniqueness-passphrase";
  const std::string plaintext = "identical-secret-payload-across-encryptions";

  std::set<std::string> salts;
  std::set<std::string> ivs;
  std::set<std::string> tags;
  std::set<std::string> ciphertexts;

  constexpr std::size_t kIterations = 4;
  for (std::size_t i = 0; i < kIterations; ++i) {
    const auto env = prismd::EncryptAes256Gcm(plaintext, passphrase);
    Require(env.has_value(), "repeated encryption must succeed");
    salts.insert(env->salt_hex);
    ivs.insert(env->iv_hex);
    tags.insert(env->tag_hex);
    ciphertexts.insert(env->ciphertext_hex);

    const auto dec = prismd::DecryptAes256Gcm(*env, passphrase);
    Require(dec.has_value() && *dec == plaintext,
            "each unique encryption must decrypt back to original plaintext");
  }

  Require(salts.size() == kIterations,
          "every encryption must generate a unique salt");
  Require(ivs.size() == kIterations,
          "every encryption must generate a unique IV/nonce");
  Require(tags.size() == kIterations,
          "every encryption must generate a unique authentication tag");
  Require(ciphertexts.size() == kIterations,
          "every encryption must produce distinct ciphertext");

  ++g_tests_passed;
}

void Test03_CryptoVaultWrongPassphraseAndBounds() {
  const std::string passphrase = "Correct-Passphrase#42";
  const std::string plaintext = "vault-secret-data";

  const auto env = prismd::EncryptAes256Gcm(plaintext, passphrase);
  Require(env.has_value(), "baseline encryption must succeed");

  // Wrong passphrases: single char flip, case change, prefix, suffix.
  Require(!prismd::DecryptAes256Gcm(*env, "Correct-Passphrase#43").has_value(),
          "wrong passphrase (last char) must fail decryption");
  Require(!prismd::DecryptAes256Gcm(*env, "correct-passphrase#42").has_value(),
          "wrong passphrase (case change) must fail decryption");
  Require(!prismd::DecryptAes256Gcm(*env, "Correct-Passphrase#4").has_value(),
          "wrong passphrase (truncated) must fail decryption");
  Require(!prismd::DecryptAes256Gcm(*env, "Correct-Passphrase#42 ").has_value(),
          "wrong passphrase (trailing space) must fail decryption");

  // Empty passphrase rejected.
  Require(!prismd::EncryptAes256Gcm(plaintext, "").has_value(),
          "empty passphrase must be rejected on encrypt");
  Require(!prismd::DecryptAes256Gcm(*env, "").has_value(),
          "empty passphrase must be rejected on decrypt");

  // Oversized passphrase rejected; exact maximum accepted.
  const std::string overlong_pass(prismd::kMaxVaultPassphraseBytes + 1, 'P');
  Require(!prismd::EncryptAes256Gcm(plaintext, overlong_pass).has_value(),
          "oversized passphrase must be rejected on encrypt");
  Require(!prismd::DecryptAes256Gcm(*env, overlong_pass).has_value(),
          "oversized passphrase must be rejected on decrypt");

  const std::string max_pass(prismd::kMaxVaultPassphraseBytes, 'M');
  const auto max_env = prismd::EncryptAes256Gcm(plaintext, max_pass);
  Require(max_env.has_value(), "max-length passphrase encrypt must succeed");
  const auto max_dec = prismd::DecryptAes256Gcm(*max_env, max_pass);
  Require(max_dec.has_value() && *max_dec == plaintext,
          "max-length passphrase decrypt must succeed");

  ++g_tests_passed;
}

void Test04_CryptoVaultTamperedAndTruncatedRejection() {
  const std::string passphrase = "tamper-detection-passphrase";
  const std::string plaintext = "authenticated-gcm-payload-integrity-check";

  const auto base_opt = prismd::EncryptAes256Gcm(plaintext, passphrase);
  Require(base_opt.has_value(), "baseline encrypt for tamper test must work");
  const prismd::EncryptedEnvelope base = *base_opt;

  // 1) Tampered ciphertext (first, middle, last hex char).
  for (std::size_t pos :
       {std::size_t{0}, base.ciphertext_hex.size() / 2,
        base.ciphertext_hex.size() - 1}) {
    prismd::EncryptedEnvelope tampered = base;
    tampered.ciphertext_hex[pos] = FlipHexChar(tampered.ciphertext_hex[pos]);
    Require(!prismd::DecryptAes256Gcm(tampered, passphrase).has_value(),
            "tampered ciphertext must fail GCM tag verification");
  }

  // 2) Tampered authentication tag (first and last hex char).
  for (std::size_t pos : {std::size_t{0}, base.tag_hex.size() - 1}) {
    prismd::EncryptedEnvelope tampered = base;
    tampered.tag_hex[pos] = FlipHexChar(tampered.tag_hex[pos]);
    Require(!prismd::DecryptAes256Gcm(tampered, passphrase).has_value(),
            "tampered GCM tag must be rejected");
  }

  // 3) Tampered IV and tampered salt.
  {
    prismd::EncryptedEnvelope bad_iv = base;
    bad_iv.iv_hex[0] = FlipHexChar(bad_iv.iv_hex[0]);
    Require(!prismd::DecryptAes256Gcm(bad_iv, passphrase).has_value(),
            "tampered IV must be rejected");

    prismd::EncryptedEnvelope bad_salt = base;
    bad_salt.salt_hex[0] = FlipHexChar(bad_salt.salt_hex[0]);
    Require(!prismd::DecryptAes256Gcm(bad_salt, passphrase).has_value(),
            "tampered salt must be rejected");
  }

  // 4) Truncated and extended ciphertext.
  {
    prismd::EncryptedEnvelope trunc_even = base;
    trunc_even.ciphertext_hex.resize(trunc_even.ciphertext_hex.size() - 2);
    Require(!prismd::DecryptAes256Gcm(trunc_even, passphrase).has_value(),
            "even-truncated ciphertext must be rejected");

    prismd::EncryptedEnvelope trunc_odd = base;
    trunc_odd.ciphertext_hex.pop_back();
    Require(!prismd::DecryptAes256Gcm(trunc_odd, passphrase).has_value(),
            "odd-length ciphertext hex must be rejected");

    prismd::EncryptedEnvelope emptied_ct = base;
    emptied_ct.ciphertext_hex.clear();
    Require(!prismd::DecryptAes256Gcm(emptied_ct, passphrase).has_value(),
            "emptied ciphertext with non-empty tag must be rejected");

    prismd::EncryptedEnvelope extended_ct = base;
    extended_ct.ciphertext_hex += "00";
    Require(!prismd::DecryptAes256Gcm(extended_ct, passphrase).has_value(),
            "extended ciphertext must be rejected");
  }

  // 5) Truncated / overlong metadata fields (salt, iv, tag).
  {
    prismd::EncryptedEnvelope bad = base;
    bad.salt_hex.pop_back();
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "truncated salt_hex must be rejected");

    bad = base;
    bad.salt_hex += "aa";
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "overlong salt_hex must be rejected");

    bad = base;
    bad.iv_hex.resize(bad.iv_hex.size() - 2);
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "truncated iv_hex must be rejected");

    bad = base;
    bad.tag_hex.resize(bad.tag_hex.size() - 2);
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "truncated tag_hex must be rejected");
  }

  // 6) Non-hex characters in any field.
  {
    prismd::EncryptedEnvelope bad = base;
    bad.salt_hex[4] = 'g';
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "non-hex salt_hex must be rejected");

    bad = base;
    bad.iv_hex[4] = 'Z';
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "non-hex iv_hex must be rejected");

    bad = base;
    bad.tag_hex[4] = '!';
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "non-hex tag_hex must be rejected");

    bad = base;
    bad.ciphertext_hex[4] = ' ';
    Require(!prismd::DecryptAes256Gcm(bad, passphrase).has_value(),
            "non-hex ciphertext_hex must be rejected");
  }

  // 7) Uppercase hex encoding of a valid envelope should still decrypt cleanly.
  {
    prismd::EncryptedEnvelope upper = base;
    auto to_upper = [](std::string& s) {
      for (char& c : s) {
        if (c >= 'a' && c <= 'f') {
          c = static_cast<char>(c - 'a' + 'A');
        }
      }
    };
    to_upper(upper.salt_hex);
    to_upper(upper.iv_hex);
    to_upper(upper.tag_hex);
    to_upper(upper.ciphertext_hex);
    const auto dec = prismd::DecryptAes256Gcm(upper, passphrase);
    Require(dec.has_value() && *dec == plaintext,
            "uppercase hex encoding of valid envelope must decrypt");
  }

  ++g_tests_passed;
}

// ============================================================================
// 2. sync_bundle.{h,cc} Adversarial Hardening Tests
// ============================================================================

void Test05_SyncBundleRoundtripAndEmptyStore() {
  const std::string passphrase = "sync-bundle-roundtrip-pass!";

  // Empty store export/import roundtrip.
  {
    ScopedTempDir src_dir("sync_empty_src");
    ScopedTempDir dst_dir("sync_empty_dst");
    prismd::ProfileStore src(src_dir.path);
    prismd::ProfileStore dst(dst_dir.path);

    const auto exp = prismd::ExportEncryptedProfiles(src, passphrase);
    Require(exp.ok, "exporting empty store must succeed");
    Require(exp.profile_count == 0, "empty store export count must be 0");

    const auto imp =
        prismd::ImportEncryptedProfiles(dst, exp.envelope, passphrase);
    Require(imp.ok, "importing empty bundle must succeed");
    Require(imp.imported_count == 0, "empty bundle import count must be 0");
    Require(dst.ListProfiles().empty(),
            "destination store must stay empty after empty bundle import");
  }

  // Multi-profile export/import roundtrip including pipe/control sanitization.
  {
    ScopedTempDir src_dir("sync_full_src");
    ScopedTempDir dst_dir("sync_full_dst");
    prismd::ProfileStore src(src_dir.path);
    prismd::ProfileStore dst(dst_dir.path);

    src.CreateProfile("Alpha Work", "windows-11-rtx3060", "chromium");
    src.CreateProfile("Beta Gecko", "macos-15-m3", "gecko");
    src.CreateProfile("Pipe|Name\tTab", "linux-ubuntu-mesa", "chromium");
    const auto deleted_prof =
        src.CreateProfile("Deleted One", "android-15-pixel9", "gecko");
    Require(src.DeleteProfile(deleted_prof.id),
            "deleting profile before export must succeed");

    const auto exp = prismd::ExportEncryptedProfiles(src, passphrase);
    Require(exp.ok, "exporting populated store must succeed");
    Require(exp.profile_count == 3,
            "deleted profile must not be included in sync export");

    const auto imp =
        prismd::ImportEncryptedProfiles(dst, exp.envelope, passphrase);
    Require(imp.ok, "importing valid bundle must succeed");
    Require(imp.imported_count == 3, "must import exactly 3 active profiles");

    const auto imported = dst.ListProfiles();
    Require(imported.size() == 3, "destination store must list 3 profiles");
    Require(imported[0].name == "Alpha Work" &&
                imported[0].anchor_id == "windows-11-rtx3060" &&
                imported[0].engine_flavor == "chromium",
            "first imported profile mismatch");
    Require(imported[1].name == "Beta Gecko" &&
                imported[1].anchor_id == "macos-15-m3" &&
                imported[1].engine_flavor == "gecko",
            "second imported profile mismatch");
    Require(imported[2].name == "Pipe Name Tab" &&
                imported[2].anchor_id == "linux-ubuntu-mesa" &&
                imported[2].engine_flavor == "chromium",
            "sanitized third imported profile mismatch");
  }

  ++g_tests_passed;
}

void Test06_SyncBundleTamperedMacAndAuthRejection() {
  ScopedTempDir src_dir("sync_tamper_src");
  ScopedTempDir dst_dir("sync_tamper_dst");
  prismd::ProfileStore src(src_dir.path);
  prismd::ProfileStore dst(dst_dir.path);

  src.CreateProfile("Sentinel", "windows-11-rtx3060", "chromium");
  dst.CreateProfile("PreExisting", "macos-15-m3", "gecko");

  const std::string passphrase = "sync-mac-integrity-pass!";
  const auto exp = prismd::ExportEncryptedProfiles(src, passphrase);
  Require(exp.ok, "baseline sync export must succeed");

  // Tamper tag_hex, ciphertext_hex, iv_hex, salt_hex.
  {
    prismd::EncryptedEnvelope bad_tag = exp.envelope;
    bad_tag.tag_hex[0] = FlipHexChar(bad_tag.tag_hex[0]);
    const auto r = prismd::ImportEncryptedProfiles(dst, bad_tag, passphrase);
    Require(!r.ok && r.imported_count == 0,
            "tampered MAC tag in sync bundle must be rejected");
  }
  {
    prismd::EncryptedEnvelope bad_ct = exp.envelope;
    bad_ct.ciphertext_hex[2] = FlipHexChar(bad_ct.ciphertext_hex[2]);
    const auto r = prismd::ImportEncryptedProfiles(dst, bad_ct, passphrase);
    Require(!r.ok && r.imported_count == 0,
            "tampered ciphertext in sync bundle must be rejected");
  }
  {
    prismd::EncryptedEnvelope bad_iv = exp.envelope;
    bad_iv.iv_hex[0] = FlipHexChar(bad_iv.iv_hex[0]);
    const auto r = prismd::ImportEncryptedProfiles(dst, bad_iv, passphrase);
    Require(!r.ok && r.imported_count == 0,
            "tampered IV in sync bundle must be rejected");
  }
  {
    prismd::EncryptedEnvelope bad_salt = exp.envelope;
    bad_salt.salt_hex[0] = FlipHexChar(bad_salt.salt_hex[0]);
    const auto r = prismd::ImportEncryptedProfiles(dst, bad_salt, passphrase);
    Require(!r.ok && r.imported_count == 0,
            "tampered salt in sync bundle must be rejected");
  }
  {
    const auto r =
        prismd::ImportEncryptedProfiles(dst, exp.envelope, "wrong-passphrase");
    Require(!r.ok && r.imported_count == 0,
            "wrong passphrase on sync import must be rejected");
  }

  // Empty & oversized passphrase checks.
  {
    const auto e1 = prismd::ExportEncryptedProfiles(src, "");
    Require(!e1.ok, "empty passphrase on sync export must fail");
    const std::string too_long(prismd::kMaxVaultPassphraseBytes + 1, 'X');
    const auto e2 = prismd::ExportEncryptedProfiles(src, too_long);
    Require(!e2.ok, "oversized passphrase on sync export must fail");
    const auto i1 = prismd::ImportEncryptedProfiles(dst, exp.envelope, "");
    Require(!i1.ok, "empty passphrase on sync import must fail");
    const auto i2 =
        prismd::ImportEncryptedProfiles(dst, exp.envelope, too_long);
    Require(!i2.ok, "oversized passphrase on sync import must fail");
  }

  // Destination store must remain completely untouched (only PreExisting).
  Require(dst.ListProfiles().size() == 1 &&
              dst.ListProfiles()[0].name == "PreExisting",
          "failed sync imports must not mutate destination store");

  ++g_tests_passed;
}

void Test07_SyncBundleMalformedAndAdversarialPayloads() {
  ScopedTempDir dst_dir("sync_malformed_dst");
  prismd::ProfileStore dst(dst_dir.path);
  const std::string passphrase = "sync-adversarial-payload-pass";

  // 1) Envelope-level malformed/truncated inputs (rejected before KDF).
  {
    prismd::EncryptedEnvelope empty_env{};
    Require(!prismd::ImportEncryptedProfiles(dst, empty_env, passphrase).ok,
            "empty envelope must be rejected");

    prismd::EncryptedEnvelope short_meta{
        std::string(30, 'a'), std::string(24, 'b'), std::string(32, 'c'), ""};
    Require(!prismd::ImportEncryptedProfiles(dst, short_meta, passphrase).ok,
            "short salt_hex in sync bundle must be rejected");

    prismd::EncryptedEnvelope odd_ct{
        std::string(32, 'a'), std::string(24, 'b'), std::string(32, 'c'),
        "abc"};
    Require(!prismd::ImportEncryptedProfiles(dst, odd_ct, passphrase).ok,
            "odd-length ciphertext_hex in sync bundle must be rejected");

    prismd::EncryptedEnvelope non_hex{
        std::string(32, 'a'), std::string(24, 'b'), std::string(32, 'c'),
        "zzzz"};
    Require(!prismd::ImportEncryptedProfiles(dst, non_hex, passphrase).ok,
            "non-hex ciphertext_hex in sync bundle must be rejected");
  }

  // 2) Valid-MAC encrypted envelopes carrying malformed/adversarial records.
  const std::vector<std::string> bad_payloads = {
      "only_one_field\n",
      "two|fields_only\n",
      "a|b|chromium|extra_field\n",
      "../escape|win-anchor|chromium\n",
      "SafeName|../escape|chromium\n",
      "Slash/Name|win-anchor|chromium\n",
      "SafeName|back\\slash|chromium\n",
      ".|win-anchor|chromium\n",
      "   |win-anchor|chromium\n",
      "SafeName|win-anchor|webkit\n",
      std::string("Ctrl\x07Name|win-anchor|chromium\n"),
      // Atomic batch check: valid first line, invalid second line.
      "ValidFirst|win-anchor|chromium\nBadSecond|win-anchor|invalid_engine\n",
  };

  for (const std::string& payload : bad_payloads) {
    const auto env = prismd::EncryptAes256Gcm(payload, passphrase);
    Require(env.has_value(), "encrypting adversarial test payload must work");
    const auto imp = prismd::ImportEncryptedProfiles(dst, *env, passphrase);
    Require(!imp.ok && imp.imported_count == 0,
            "malformed/adversarial decrypted sync payload must be rejected");
  }

  Require(dst.ListProfiles().empty(),
          "rejected adversarial sync payloads must leave store empty");

  // 3) Valid CRLF line endings + blank lines should import cleanly.
  const std::string crlf_payload =
      "\r\nCrlfProfile|macos-15-m3|gecko\r\n\r\nSecondCrlf|win-11|chromium\r\n";
  const auto crlf_env = prismd::EncryptAes256Gcm(crlf_payload, passphrase);
  Require(crlf_env.has_value(), "encrypting CRLF payload must succeed");
  const auto crlf_imp =
      prismd::ImportEncryptedProfiles(dst, *crlf_env, passphrase);
  Require(crlf_imp.ok && crlf_imp.imported_count == 2,
          "valid CRLF sync payload must import 2 profiles");
  Require(dst.ListProfiles().size() == 2,
          "store must contain 2 profiles after valid CRLF import");

  ++g_tests_passed;
}

// ============================================================================
// 3. bundled_font_registry.{h,cc} Adversarial Hardening Tests
// ============================================================================

void Test08_FontRegistryUnknownOsLocaleAndFallback() {
  ScopedTempDir tmp("fonts_unknown");

  // Absent, empty, regular-file, and embedded-NUL font root paths.
  const std::filesystem::path missing_root = tmp.path / "does_not_exist";
  const std::filesystem::path file_root = tmp.path / "not_a_dir";
  {
    std::ofstream ofs(file_root);
    ofs << "regular file";
  }
  std::string nul_root = tmp.path.string();
  nul_root.push_back('\0');
  nul_root.append("ignored");

  for (const std::string& root :
       {std::string(""), missing_root.string(), file_root.string(), nul_root}) {
    const auto st = prismd::BuildBundledFontRegistryStatus(root);
    Require(!st.font_root_present,
            "absent/file/NUL font root must report font_root_present=false");
    Require(st.os_families_supported == 4,
            "os_families_supported must always be 4");
    Require(st.packs_present_on_disk == 0,
            "packs_present_on_disk must be 0 for absent/invalid root");
    Require(st.total_expected_fonts == 296,
            "total_expected_fonts must equal 296");
    Require(st.cross_os_isolation_enforced,
            "cross_os_isolation_enforced must be true");
    Require(st.registered_packs.size() == 4,
            "registered_packs must contain 4 canonical entries");
    for (const auto& pack : st.registered_packs) {
      Require(!pack.present_on_disk,
              "absent root pack must have present_on_disk=false");
      Require(pack.status == "fallback_host_filtered",
              "absent root pack must fall back to fallback_host_filtered");
    }
  }

  // Existing font root containing ONLY unknown OS/locale dirs and a regular
  // file masquerading as 'windows'.
  const std::filesystem::path custom_root = tmp.path / "unknown_os_root";
  std::filesystem::create_directories(custom_root / "freebsd");
  std::filesystem::create_directories(custom_root / "solaris");
  std::filesystem::create_directories(custom_root / "en_US.UTF-8");
  std::filesystem::create_directories(custom_root / "ja_JP");
  {
    std::ofstream fake_win(custom_root / "windows");
    fake_win << "not a directory";
  }

  const auto unknown_st =
      prismd::BuildBundledFontRegistryStatus(custom_root.string());
  Require(unknown_st.font_root_present,
          "existing font root directory must set font_root_present=true");
  Require(unknown_st.os_families_supported == 4,
          "unknown OS/locale dirs must not change os_families_supported");
  Require(unknown_st.packs_present_on_disk == 0,
          "unknown OS/locale dirs and non-dir 'windows' must not count");
  for (const auto& pack : unknown_st.registered_packs) {
    Require(!pack.present_on_disk && pack.status == "fallback_host_filtered",
            "canonical packs must stay fallback_host_filtered");
  }

  ++g_tests_passed;
}

void Test09_FontRegistryDeterministicManifestAndPartialPresence() {
  ScopedTempDir tmp("fonts_det");
  const std::filesystem::path font_root = tmp.path / "fonts";
  std::filesystem::create_directories(font_root / "windows");
  std::filesystem::create_directories(font_root / "linux");

  const auto st_partial_1 =
      prismd::BuildBundledFontRegistryStatus(font_root.string());
  const auto st_partial_2 =
      prismd::BuildBundledFontRegistryStatus(font_root.string());
  const std::string json_partial_1 =
      prismd::BundledFontRegistryStatusToJson(st_partial_1);
  const std::string json_partial_2 =
      prismd::BundledFontRegistryStatusToJson(st_partial_2);

  Require(json_partial_1 == json_partial_2,
          "font registry JSON manifest must be deterministic across calls");
  Require(st_partial_1.font_root_present, "font_root_present must be true");
  Require(st_partial_1.packs_present_on_disk == 2,
          "partial font root must report 2 packs present");
  Require(st_partial_1.registered_packs[0].os_family == "windows" &&
              st_partial_1.registered_packs[0].present_on_disk &&
              st_partial_1.registered_packs[0].status == "ready",
          "windows pack must be ready");
  Require(st_partial_1.registered_packs[1].os_family == "macos" &&
              !st_partial_1.registered_packs[1].present_on_disk &&
              st_partial_1.registered_packs[1].status ==
                  "fallback_host_filtered",
          "macos pack must be fallback_host_filtered");
  Require(st_partial_1.registered_packs[2].os_family == "linux" &&
              st_partial_1.registered_packs[2].present_on_disk &&
              st_partial_1.registered_packs[2].status == "ready",
          "linux pack must be ready");
  Require(st_partial_1.registered_packs[3].os_family == "android" &&
              !st_partial_1.registered_packs[3].present_on_disk &&
              st_partial_1.registered_packs[3].status ==
                  "fallback_host_filtered",
          "android pack must be fallback_host_filtered");

  // Add remaining canonical packs and verify full presence.
  std::filesystem::create_directories(font_root / "macos");
  std::filesystem::create_directories(font_root / "android");
  const auto st_full =
      prismd::BuildBundledFontRegistryStatus(font_root.string());
  Require(st_full.packs_present_on_disk == 4,
          "full font root must report all 4 packs present");
  Require(st_full.total_expected_fonts == 296,
          "total_expected_fonts must equal 81+114+54+47=296");
  const std::string json_full =
      prismd::BundledFontRegistryStatusToJson(st_full);
  Require(json_full.find("\"packs_present_on_disk\":4") != std::string::npos,
          "full manifest JSON must report packs_present_on_disk:4");
  Require(json_full.find("\"fallback_host_filtered\"") == std::string::npos,
          "full manifest JSON must have no fallback_host_filtered entries");

  ++g_tests_passed;
}

void Test10_FontRegistryJsonEscapingAdversarial() {
  prismd::BundledFontRegistryStatus custom{};
  custom.font_root_present = true;
  custom.os_families_supported = 1000000;
  custom.packs_present_on_disk = 1;
  custom.total_expected_fonts = 1234567;
  custom.cross_os_isolation_enforced = true;

  prismd::OsFontPackEntry adversarial{};
  adversarial.os_family = "win\"\\\b\f\n\r\t";
  adversarial.pack_name = "pack\",\"injected\":true,\"x\":\"";
  adversarial.pack_name.push_back('\0');
  adversarial.pack_name.push_back('\x01');
  adversarial.pack_name.push_back('\x1f');
  adversarial.pack_name.push_back('\x7f');
  adversarial.expected_core_fonts = 42;
  adversarial.present_on_disk = true;
  adversarial.status = "ready\n\x02\"end\"";
  custom.registered_packs.push_back(adversarial);

  const std::string json = prismd::BundledFontRegistryStatusToJson(custom);
  Require(!HasRawControlOrDel(json),
          "font registry JSON must never emit raw control or DEL bytes");
  Require(json.find("\\\"\\\\\\b\\f\\n\\r\\t") != std::string::npos,
          "font registry JSON must escape quotes, backslash, and whitespace");
  Require(json.find("\\u0000") != std::string::npos,
          "font registry JSON must escape NUL as \\u0000");
  Require(json.find("\\u0001") != std::string::npos,
          "font registry JSON must escape 0x01 as \\u0001");
  Require(json.find("\\u001f") != std::string::npos,
          "font registry JSON must escape 0x1f as \\u001f");
  Require(json.find("\\u007f") != std::string::npos,
          "font registry JSON must escape DEL 0x7f as \\u007f");
  Require(json.find("\",\"injected\":true") == std::string::npos,
          "unescaped JSON injection payload must not appear in output");
  Require(json.find("\"os_families_supported\":1000000") != std::string::npos,
          "numeric JSON fields must use classic locale without separators");
  Require(json.find("\"total_expected_fonts\":1234567") != std::string::npos,
          "total_expected_fonts must serialize cleanly in classic locale");

  ++g_tests_passed;
}

// ============================================================================
// 4. profile_store.{h,cc} Adversarial Hardening Tests
// ============================================================================

void Test11_ProfileStoreLifecycleAndPersistenceReload() {
  ScopedTempDir tmp("profile_lifecycle");

  std::string id_a;
  std::string id_b;
  std::string id_c;
  {
    prismd::ProfileStore store(tmp.path);
    Require(store.ListProfiles().empty(), "fresh store must start empty");

    const auto a =
        store.CreateProfile("Primary Chromium", "windows-11-rtx3060", "chromium");
    const auto b =
        store.CreateProfile("Gecko Isolation", "macos-15-m3", "gecko");
    const auto c = store.CreateProfile("", "", "unknown-engine");

    id_a = a.id;
    id_b = b.id;
    id_c = c.id;

    Require(prismd::IsSafeProfileId(id_a) && prismd::IsSafeProfileId(id_b) &&
                prismd::IsSafeProfileId(id_c),
            "generated profile IDs must be safe");
    Require(id_a != id_b && id_b != id_c && id_a != id_c,
            "generated profile IDs must be unique");
    Require(c.name == "Unnamed Profile",
            "empty profile name must default to 'Unnamed Profile'");
    Require(c.anchor_id == "windows-11-rtx3060",
            "empty anchor_id must default to 'windows-11-rtx3060'");
    Require(c.engine_flavor == "chromium",
            "unknown engine flavor must default to 'chromium'");

    Require(store.ListProfiles().size() == 3, "store must list 3 profiles");
    const auto got_b = store.GetProfile(id_b);
    Require(got_b.has_value() && got_b->name == "Gecko Isolation" &&
                got_b->engine_flavor == "gecko",
            "GetProfile must return exact created record");

    // Delete profile B; second delete must return false.
    Require(store.DeleteProfile(id_b), "DeleteProfile must succeed once");
    Require(!store.DeleteProfile(id_b),
            "second DeleteProfile of same ID must return false");
    Require(!store.GetProfile(id_b).has_value(),
            "GetProfile must return nullopt after deletion");
    Require(store.ListProfiles().size() == 2,
            "ListProfiles must exclude deleted profile");
  }

  // Reload from disk in a fresh ProfileStore instance.
  {
    prismd::ProfileStore reloaded(tmp.path);
    const auto list = reloaded.ListProfiles();
    Require(list.size() == 2, "reloaded store must contain 2 active profiles");
    Require(reloaded.GetProfile(id_a).has_value() &&
                reloaded.GetProfile(id_a)->name == "Primary Chromium",
            "profile A must persist across reload");
    Require(!reloaded.GetProfile(id_b).has_value(),
            "deleted profile B must remain deleted after reload");
    Require(reloaded.GetProfile(id_c).has_value() &&
                reloaded.GetProfile(id_c)->name == "Unnamed Profile",
            "profile C must persist across reload");

    // Creating a new profile after reload must not collide with earlier IDs.
    const auto d = reloaded.CreateProfile("Primary Chromium",
                                          "windows-11-rtx3060", "chromium");
    Require(d.id != id_a && d.id != id_b && d.id != id_c,
            "post-reload CreateProfile must generate a distinct ID");
  }

  ++g_tests_passed;
}

void Test12_ProfileStoreDuplicateMissingAndUnsafeIds() {
  ScopedTempDir tmp("profile_ids");
  prismd::ProfileStore store(tmp.path);

  // Duplicate inputs must still yield distinct profile IDs.
  const auto dup1 = store.CreateProfile("SameName", "same-anchor", "chromium");
  const auto dup2 = store.CreateProfile("SameName", "same-anchor", "chromium");
  Require(dup1.id != dup2.id,
          "identical profile inputs must receive distinct IDs");
  Require(store.ListProfiles().size() == 2,
          "both duplicate-named profiles must exist in store");

  // Missing ID handling.
  Require(!store.GetProfile("prof-000000000000").has_value(),
          "missing profile ID must return nullopt");
  Require(!store.DeleteProfile("prof-000000000000"),
          "deleting missing profile ID must return false");

  // Unsafe IDs rejected everywhere.
  const std::vector<std::string> unsafe_ids = {
      "",
      ".",
      "..",
      "../etc/passwd",
      "prof/nested",
      "prof\\nested",
      std::string("prof\x01" "ctrl"),
      std::string("prof\x7f" "del"),
      std::string("prof\0nul", 8),
      std::string(prismd::kMaxProfileIdBytes + 1, 'a'),
  };
  for (const std::string& bad_id : unsafe_ids) {
    Require(!prismd::IsSafeProfileId(bad_id),
            "unsafe profile ID must be rejected by IsSafeProfileId");
    Require(!store.GetProfile(bad_id).has_value(),
            "unsafe profile ID must be rejected by GetProfile");
    Require(!store.DeleteProfile(bad_id),
            "unsafe profile ID must be rejected by DeleteProfile");
  }

  ++g_tests_passed;
}

void Test13_ProfileStoreSpecialCharsClampingAndWalResilience() {
  ScopedTempDir tmp("profile_special");

  std::string special_id;
  {
    prismd::ProfileStore store(tmp.path);

    // Special chars: quotes, backslashes, tabs, newlines, DEL, UTF-8.
    const std::string tricky_name =
        "Q\"B\\T\tN\nR\rD\x7f-\xE2\x98\x85";
    const auto rec =
        store.CreateProfile(tricky_name, "anchor\"with\\slash", "gecko");
    special_id = rec.id;

    const std::string json = prismd::ProfileRecordToJson(rec);
    Require(!HasRawControlOrDel(json),
            "ProfileRecordToJson must escape all control and DEL bytes");
    Require(json.find("\\\"") != std::string::npos &&
                json.find("\\\\") != std::string::npos &&
                json.find("\\t") != std::string::npos &&
                json.find("\\n") != std::string::npos &&
                json.find("\\r") != std::string::npos &&
                json.find("\\u007f") != std::string::npos,
            "ProfileRecordToJson must emit valid JSON escapes");

    // Overlong name & anchor clamping.
    const std::string huge_name(prismd::kMaxProfileNameBytes + 100, 'N');
    const std::string huge_anchor(prismd::kMaxProfileAnchorIdBytes + 100, 'A');
    const auto clamped = store.CreateProfile(huge_name, huge_anchor, "chromium");
    Require(clamped.name.size() == prismd::kMaxProfileNameBytes,
            "overlong profile name must be clamped to kMaxProfileNameBytes");
    Require(clamped.anchor_id.size() == prismd::kMaxProfileAnchorIdBytes,
            "overlong anchor_id must be clamped to kMaxProfileAnchorIdBytes");
  }

  // Append adversarial/corrupted lines to profiles.wal.tsv and verify reload
  // skips bad rows while preserving valid rows.
  {
    std::ofstream wal(tmp.path / "profiles.wal.tsv", std::ios::app);
    wal << "../traversal\tBadName\tanc\tchromium\t2026-12-09T00:00:00Z\t0\n";
    wal << "truncated_row_only_two_cols\tName\n";
    wal << std::string(9000, 'Z') << "\n";
  }

  {
    prismd::ProfileStore reloaded(tmp.path);
    const auto list = reloaded.ListProfiles();
    Require(list.size() == 2,
            "reloaded store must skip corrupted/unsafe WAL rows and keep 2");
    const auto got = reloaded.GetProfile(special_id);
    Require(got.has_value(),
            "special-char profile must survive TSV WAL persistence reload");
    Require(got->name.find('\t') == std::string::npos &&
                got->name.find('\n') == std::string::npos &&
                got->name.find('\r') == std::string::npos,
            "persisted profile name must have control chars sanitized");
    Require(got->name.find('"') != std::string::npos &&
                got->name.find('\\') != std::string::npos,
            "non-control punctuation in profile name must survive reload");
  }

  ++g_tests_passed;
}

void Test14_ProfileStoreEngineRegistryAndIntegrity() {
  ScopedTempDir tmp("profile_engines");
  const std::filesystem::path bin1 = tmp.path / "prism-chromium-bin";
  const std::filesystem::path bin2 = tmp.path / "prism-gecko-bin";
  {
    std::ofstream f1(bin1, std::ios::binary);
    f1 << "ELF-CHROMIUM-BINARY-V1";
    std::ofstream f2(bin2, std::ios::binary);
    f2 << "ELF-GECKO-BINARY-V1";
  }

  {
    prismd::ProfileStore store(tmp.path);

    // Invalid registrations must be rejected.
    Require(!store.RegisterEngine("webkit", "1.0", bin1.string(), 35),
            "unknown engine name must be rejected");
    Require(!store.RegisterEngine("chromium", "1.0", bin1.string(), 34),
            "cpp_modules < 35 must be rejected");
    Require(!store.RegisterEngine("chromium", "", bin1.string(), 35),
            "empty engine version must be rejected");
    Require(!store.RegisterEngine("chromium", "1.0\n", bin1.string(), 35),
            "control char in engine version must be rejected");
    Require(!store.RegisterEngine("chromium", "1.0",
                                  (tmp.path / "missing_bin").string(), 35),
            "nonexistent engine binary must be rejected");

    // Valid registrations.
    Require(store.RegisterEngine("chromium", "131.0.1", bin1.string(), 35),
            "valid chromium engine registration must succeed");
    Require(store.RegisterEngine("gecko", "133.0.0", bin2.string(), 40),
            "valid gecko engine registration must succeed");
    Require(store.ListEngines().size() == 2,
            "ListEngines must return 2 registered engines");
    Require(store.VerifyEngineIntegrity("chromium", "131.0.1"),
            "untampered chromium binary must pass integrity verification");
    Require(store.VerifyEngineIntegrity("gecko", "133.0.0"),
            "untampered gecko binary must pass integrity verification");
    Require(!store.VerifyEngineIntegrity("chromium", "999.0.0"),
            "unregistered engine version must fail integrity verification");

    // Re-register same (engine, version) updates in place without duplicating.
    Require(store.RegisterEngine("chromium", "131.0.1", bin1.string(), 42),
            "updating existing engine registration must succeed");
    Require(store.ListEngines().size() == 2,
            "updating existing engine must not create duplicate entry");
    Require(store.ListEngines()[0].cpp_modules == 42,
            "updated cpp_modules must be reflected");
  }

  // Tamper bin1 on disk and verify reload detects SHA-256 mismatch.
  {
    std::ofstream f1(bin1, std::ios::binary | std::ios::trunc);
    f1 << "ELF-CHROMIUM-BINARY-TAMPERED";
  }
  {
    prismd::ProfileStore reloaded(tmp.path);
    Require(reloaded.ListEngines().size() == 2,
            "registered engines must persist across reload");
    Require(!reloaded.VerifyEngineIntegrity("chromium", "131.0.1"),
            "tampered chromium binary must fail SHA-256 integrity check");
    Require(reloaded.VerifyEngineIntegrity("gecko", "133.0.0"),
            "untampered gecko binary must still pass after reload");
  }

  ++g_tests_passed;
}

}  // namespace

int main() {
  Test01_CryptoVaultEmptyAndBinaryRoundtrip();
  Test02_CryptoVaultUniqueNoncesAndSalts();
  Test03_CryptoVaultWrongPassphraseAndBounds();
  Test04_CryptoVaultTamperedAndTruncatedRejection();

  Test05_SyncBundleRoundtripAndEmptyStore();
  Test06_SyncBundleTamperedMacAndAuthRejection();
  Test07_SyncBundleMalformedAndAdversarialPayloads();

  Test08_FontRegistryUnknownOsLocaleAndFallback();
  Test09_FontRegistryDeterministicManifestAndPartialPresence();
  Test10_FontRegistryJsonEscapingAdversarial();

  Test11_ProfileStoreLifecycleAndPersistenceReload();
  Test12_ProfileStoreDuplicateMissingAndUnsafeIds();
  Test13_ProfileStoreSpecialCharsClampingAndWalResilience();
  Test14_ProfileStoreEngineRegistryAndIntegrity();

  std::cout << "PASS: test_prismd_vault_sync_relay_launcher_v2_hardening ("
            << g_tests_passed << " test cases, " << g_assertions_passed
            << " assertions)\n";
  return 0;
}
