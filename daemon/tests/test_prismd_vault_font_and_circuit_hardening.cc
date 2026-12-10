// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Cryptographic Vault, Zero-Knowledge
// Vault Compliance Audit, Bundled Cross-OS Font Registry, and Per-Profile
// Relay Circuit Isolation Auditor.

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bundled_font_registry.h"
#include "crypto_vault.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "relay_circuit_isolation.h"
#include "vault_zero_knowledge_audit.h"

namespace {

std::size_t g_assertions_passed = 0;

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
  ++g_assertions_passed;
}

bool HasRawControlChar(std::string_view json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

bool HasRawControlOrDelChar(std::string_view json) {
  for (const char ch : json) {
    const unsigned char u = static_cast<unsigned char>(ch);
    if (u < 0x20U || u == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool IsLowerHex(std::string_view s) {
  for (const char c : s) {
    const bool is_digit = (c >= '0' && c <= '9');
    const bool is_lower = (c >= 'a' && c <= 'f');
    if (!is_digit && !is_lower) {
      return false;
    }
  }
  return true;
}

char FlipHexNibble(char c) {
  if (c == '0') {
    return '1';
  }
  return '0';
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_vault_font_circuit_harden_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

// ============================================================================
// 1. Cryptographic Vault (AES-256-GCM + SHA-256 + Base64) Hardening
// ============================================================================

void TestCryptoVaultRoundTripAndNonDeterminism() {
  const std::string passphrase = "prism-vault-hardening-passphrase-2026!";
  const std::string plaintext =
      "{\"profile\":\"alpha\",\"cookies\":[{\"name\":\"sid\",\"val\":\"xyz\"}]}";

  const std::optional<prismd::EncryptedEnvelope> env1 =
      prismd::EncryptAes256Gcm(plaintext, passphrase);
  Require(env1.has_value(), "AES-256-GCM encryption must succeed");
  Require(env1->salt_hex.size() == prismd::kAes256GcmSaltBytes * 2,
          "salt_hex must be 32 hex chars (16 bytes)");
  Require(env1->iv_hex.size() == prismd::kAes256GcmIvBytes * 2,
          "iv_hex must be 24 hex chars (12 bytes)");
  Require(env1->tag_hex.size() == prismd::kAes256GcmTagBytes * 2,
          "tag_hex must be 32 hex chars (16 bytes)");
  Require(env1->ciphertext_hex.size() == plaintext.size() * 2,
          "ciphertext_hex length must be 2x plaintext length");
  Require(IsLowerHex(env1->salt_hex), "salt_hex must be lowercase hex");
  Require(IsLowerHex(env1->iv_hex), "iv_hex must be lowercase hex");
  Require(IsLowerHex(env1->tag_hex), "tag_hex must be lowercase hex");
  Require(IsLowerHex(env1->ciphertext_hex),
          "ciphertext_hex must be lowercase hex");

  const std::optional<std::string> decrypted1 =
      prismd::DecryptAes256Gcm(*env1, passphrase);
  Require(decrypted1.has_value(), "AES-256-GCM decryption must succeed");
  Require(*decrypted1 == plaintext,
          "decrypted plaintext must match original exactly");

  // Encrypt identical plaintext with identical passphrase again: salt, IV,
  // tag, and ciphertext must differ (semantic security / fresh randomness).
  const std::optional<prismd::EncryptedEnvelope> env2 =
      prismd::EncryptAes256Gcm(plaintext, passphrase);
  Require(env2.has_value(), "second AES-256-GCM encryption must succeed");
  Require(env1->salt_hex != env2->salt_hex,
          "fresh encryption must generate distinct random salt");
  Require(env1->iv_hex != env2->iv_hex,
          "fresh encryption must generate distinct random IV");
  Require(env1->tag_hex != env2->tag_hex,
          "fresh encryption must produce distinct auth tag");
  Require(env1->ciphertext_hex != env2->ciphertext_hex,
          "fresh encryption must produce distinct ciphertext");

  const std::optional<std::string> decrypted2 =
      prismd::DecryptAes256Gcm(*env2, passphrase);
  Require(decrypted2.has_value() && *decrypted2 == plaintext,
          "second envelope must also decrypt to original plaintext");

  // Uppercase hex envelope must also be accepted cleanly.
  prismd::EncryptedEnvelope upper_env = *env1;
  auto to_upper = [](std::string& s) {
    for (char& c : s) {
      c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
  };
  to_upper(upper_env.salt_hex);
  to_upper(upper_env.iv_hex);
  to_upper(upper_env.tag_hex);
  to_upper(upper_env.ciphertext_hex);
  const std::optional<std::string> upper_pt =
      prismd::DecryptAes256Gcm(upper_env, passphrase);
  Require(upper_pt.has_value() && *upper_pt == plaintext,
          "uppercase hex envelope must decrypt identically");

  // Binary payload containing embedded NUL bytes and high bytes (0x80..0xFF).
  std::string binary_pt;
  binary_pt.push_back('\0');
  binary_pt.push_back('\x01');
  binary_pt.push_back('\x7F');
  binary_pt.push_back(static_cast<char>(0x80));
  binary_pt.push_back(static_cast<char>(0xFF));
  binary_pt.append("prism\0binary", 12);
  const std::optional<prismd::EncryptedEnvelope> bin_env =
      prismd::EncryptAes256Gcm(binary_pt, passphrase);
  Require(bin_env.has_value(), "binary plaintext encryption must succeed");
  Require(bin_env->ciphertext_hex.size() == binary_pt.size() * 2,
          "binary ciphertext_hex length must be 2x binary payload length");
  const std::optional<std::string> bin_dec =
      prismd::DecryptAes256Gcm(*bin_env, passphrase);
  Require(bin_dec.has_value() && *bin_dec == binary_pt,
          "binary plaintext with NUL bytes must round-trip intact");
}

void TestCryptoVaultEmptyPlaintextAndPassphraseRejection() {
  const std::string passphrase = "empty-plaintext-test-passphrase";

  // Empty plaintext must encrypt and decrypt cleanly.
  const std::optional<prismd::EncryptedEnvelope> empty_env =
      prismd::EncryptAes256Gcm("", passphrase);
  Require(empty_env.has_value(), "empty plaintext encryption must succeed");
  Require(empty_env->salt_hex.size() == prismd::kAes256GcmSaltBytes * 2,
          "empty plaintext envelope must have valid salt");
  Require(empty_env->iv_hex.size() == prismd::kAes256GcmIvBytes * 2,
          "empty plaintext envelope must have valid IV");
  Require(empty_env->tag_hex.size() == prismd::kAes256GcmTagBytes * 2,
          "empty plaintext envelope must have valid tag");
  Require(empty_env->ciphertext_hex.empty(),
          "empty plaintext must yield empty ciphertext_hex");

  const std::optional<std::string> empty_dec =
      prismd::DecryptAes256Gcm(*empty_env, passphrase);
  Require(empty_dec.has_value(), "empty plaintext decryption must succeed");
  Require(empty_dec->empty(),
          "decrypted empty plaintext must be empty string");

  // Wrong passphrase on empty plaintext must be rejected.
  Require(!prismd::DecryptAes256Gcm(*empty_env, "wrong-passphrase").has_value(),
          "wrong passphrase on empty plaintext envelope must be rejected");

  // Tampered tag on empty plaintext must be rejected.
  prismd::EncryptedEnvelope bad_empty_tag = *empty_env;
  bad_empty_tag.tag_hex[0] = FlipHexNibble(bad_empty_tag.tag_hex[0]);
  Require(!prismd::DecryptAes256Gcm(bad_empty_tag, passphrase).has_value(),
          "tampered tag on empty plaintext envelope must be rejected");

  // Empty passphrase and oversized passphrase must be rejected immediately.
  Require(!prismd::EncryptAes256Gcm("secret", "").has_value(),
          "empty passphrase on encrypt must be rejected");
  Require(!prismd::DecryptAes256Gcm(*empty_env, "").has_value(),
          "empty passphrase on decrypt must be rejected");

  const std::string oversized_pass(prismd::kMaxVaultPassphraseBytes + 1, 'k');
  Require(!prismd::EncryptAes256Gcm("secret", oversized_pass).has_value(),
          "oversized passphrase on encrypt must be rejected");
  Require(!prismd::DecryptAes256Gcm(*empty_env, oversized_pass).has_value(),
          "oversized passphrase on decrypt must be rejected");
}

void TestCryptoVaultTamperingAndMalformedEnvelopes() {
  const std::string passphrase = "TamperTestPassphrase#42";
  const std::string plaintext = "sensitive-vault-record-payload-0123456789";

  const std::optional<prismd::EncryptedEnvelope> env =
      prismd::EncryptAes256Gcm(plaintext, passphrase);
  Require(env.has_value(), "baseline encryption for tamper tests must succeed");

  // Wrong passphrase (completely different + single-char case flip).
  Require(!prismd::DecryptAes256Gcm(*env, "WrongPassphrase#42").has_value(),
          "wrong passphrase must be rejected");
  Require(!prismd::DecryptAes256Gcm(*env, "tamperTestPassphrase#42").has_value(),
          "case-flipped passphrase must be rejected");

  // Tampered ciphertext (first byte, middle byte, last byte).
  {
    prismd::EncryptedEnvelope tampered = *env;
    tampered.ciphertext_hex.front() =
        FlipHexNibble(tampered.ciphertext_hex.front());
    Require(!prismd::DecryptAes256Gcm(tampered, passphrase).has_value(),
            "tampered first ciphertext nibble must be rejected");
  }
  {
    prismd::EncryptedEnvelope tampered = *env;
    const std::size_t mid = tampered.ciphertext_hex.size() / 2;
    tampered.ciphertext_hex[mid] = FlipHexNibble(tampered.ciphertext_hex[mid]);
    Require(!prismd::DecryptAes256Gcm(tampered, passphrase).has_value(),
            "tampered middle ciphertext nibble must be rejected");
  }
  {
    prismd::EncryptedEnvelope tampered = *env;
    tampered.ciphertext_hex.back() =
        FlipHexNibble(tampered.ciphertext_hex.back());
    Require(!prismd::DecryptAes256Gcm(tampered, passphrase).has_value(),
            "tampered last ciphertext nibble must be rejected");
  }

  // Truncated and extended ciphertext.
  {
    prismd::EncryptedEnvelope truncated = *env;
    truncated.ciphertext_hex.resize(truncated.ciphertext_hex.size() - 2);
    Require(!prismd::DecryptAes256Gcm(truncated, passphrase).has_value(),
            "truncated ciphertext must be rejected");
  }
  {
    prismd::EncryptedEnvelope extended = *env;
    extended.ciphertext_hex += "00";
    Require(!prismd::DecryptAes256Gcm(extended, passphrase).has_value(),
            "extended ciphertext must be rejected");
  }

  // Tampered GCM authentication tag.
  {
    prismd::EncryptedEnvelope bad_tag = *env;
    bad_tag.tag_hex[bad_tag.tag_hex.size() - 1] =
        FlipHexNibble(bad_tag.tag_hex.back());
    Require(!prismd::DecryptAes256Gcm(bad_tag, passphrase).has_value(),
            "tampered GCM tag must be rejected");
  }

  // Tampered IV and tampered salt.
  {
    prismd::EncryptedEnvelope bad_iv = *env;
    bad_iv.iv_hex[0] = FlipHexNibble(bad_iv.iv_hex[0]);
    Require(!prismd::DecryptAes256Gcm(bad_iv, passphrase).has_value(),
            "tampered IV must be rejected");
  }
  {
    prismd::EncryptedEnvelope bad_salt = *env;
    bad_salt.salt_hex[0] = FlipHexNibble(bad_salt.salt_hex[0]);
    Require(!prismd::DecryptAes256Gcm(bad_salt, passphrase).has_value(),
            "tampered salt must be rejected");
  }

  // Malformed hex & wrong field sizes (fast-fail before PBKDF2).
  {
    prismd::EncryptedEnvelope odd_ct = *env;
    odd_ct.ciphertext_hex.push_back('a');
    Require(!prismd::DecryptAes256Gcm(odd_ct, passphrase).has_value(),
            "odd-length ciphertext_hex must be rejected");
  }
  {
    prismd::EncryptedEnvelope bad_hex = *env;
    bad_hex.tag_hex[0] = 'g';
    Require(!prismd::DecryptAes256Gcm(bad_hex, passphrase).has_value(),
            "non-hex character in tag_hex must be rejected");
  }
  {
    prismd::EncryptedEnvelope short_salt = *env;
    short_salt.salt_hex.resize(short_salt.salt_hex.size() - 2);
    Require(!prismd::DecryptAes256Gcm(short_salt, passphrase).has_value(),
            "short salt_hex must be rejected");
  }
  {
    prismd::EncryptedEnvelope short_iv = *env;
    short_iv.iv_hex.resize(short_iv.iv_hex.size() - 2);
    Require(!prismd::DecryptAes256Gcm(short_iv, passphrase).has_value(),
            "short iv_hex must be rejected");
  }
  {
    prismd::EncryptedEnvelope short_tag = *env;
    short_tag.tag_hex.resize(short_tag.tag_hex.size() - 2);
    Require(!prismd::DecryptAes256Gcm(short_tag, passphrase).has_value(),
            "short tag_hex must be rejected");
  }
}

void TestCryptoVaultPrimitives() {
  Require(prismd::Sha256Hex("") ==
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "SHA-256 of empty string must match NIST vector");
  Require(prismd::Sha256Hex("abc") ==
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256 of 'abc' must match NIST vector");

  ScopedTempDir temp_dir("sha256_file");
  const std::filesystem::path sample = temp_dir.path / "sample.bin";
  {
    std::ofstream ofs(sample, std::ios::binary);
    ofs << "abc";
  }
  Require(prismd::Sha256FileHex(sample.string()) == prismd::Sha256Hex("abc"),
          "Sha256FileHex must match Sha256Hex for identical bytes");
  Require(prismd::Sha256FileHex((temp_dir.path / "missing.bin").string()).empty(),
          "Sha256FileHex on missing file must return empty string");
  Require(prismd::Sha256FileHex("").empty(),
          "Sha256FileHex on empty path must return empty string");
  std::string nul_path = sample.string();
  nul_path.push_back('\0');
  nul_path += "extra";
  Require(prismd::Sha256FileHex(nul_path).empty(),
          "Sha256FileHex with embedded NUL must return empty string");

  Require(prismd::Base64Encode("").empty(),
          "Base64Encode of empty string must be empty");
  Require(prismd::Base64Encode("f") == "Zg==",
          "Base64Encode('f') must match RFC 4648");
  Require(prismd::Base64Encode("fo") == "Zm8=",
          "Base64Encode('fo') must match RFC 4648");
  Require(prismd::Base64Encode("foo") == "Zm9v",
          "Base64Encode('foo') must match RFC 4648");
  Require(prismd::Base64Encode("foobar") == "Zm9vYmFy",
          "Base64Encode('foobar') must match RFC 4648");
}

// ============================================================================
// 2. Zero-Knowledge Vault Compliance Audit Hardening
// ============================================================================

void TestVaultZeroKnowledgeAuditEmptyAndPopulated() {
  ScopedTempDir temp_dir("zk_audit");
  prismd::ProfileStore store(temp_dir.path / "store");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  // Empty store + empty snapshots.
  const prismd::VaultZeroKnowledgeAudit empty_audit =
      prismd::BuildVaultZeroKnowledgeAudit(store, snapshots);
  Require(empty_audit.cipher == "AES-256-GCM",
          "default ZK audit cipher must be AES-256-GCM");
  Require(empty_audit.kdf == "HKDF-SHA256+PBKDF2",
          "default ZK audit KDF must be HKDF-SHA256+PBKDF2");
  Require(empty_audit.zero_plaintext_at_rest,
          "empty ZK audit must affirm zero_plaintext_at_rest");
  Require(empty_audit.local_key_custody_only,
          "empty ZK audit must affirm local_key_custody_only");
  Require(empty_audit.aead_tag_verified,
          "empty ZK audit must affirm aead_tag_verified");
  Require(empty_audit.audited_profiles == 0,
          "empty store must yield 0 audited_profiles");
  Require(empty_audit.audited_snapshots == 0,
          "empty store must yield 0 audited_snapshots");
  Require(std::fabs(empty_audit.compliance_score_pct - 100.0) < 1e-9,
          "empty ZK audit compliance_score_pct must be 100.0");

  const std::string empty_json =
      prismd::VaultZeroKnowledgeAuditToJson(empty_audit);
  Require(!HasRawControlChar(empty_json),
          "empty ZK audit JSON must have no raw control chars");
  Require(empty_json.front() == '{' && empty_json.back() == '}',
          "empty ZK audit JSON must be a JSON object");
  Require(empty_json.find("\"cipher\":\"AES-256-GCM\"") != std::string::npos,
          "empty ZK audit JSON must contain cipher");
  Require(empty_json.find("\"kdf\":\"HKDF-SHA256+PBKDF2\"") != std::string::npos,
          "empty ZK audit JSON must contain kdf");
  Require(empty_json.find("\"audited_profiles\":0") != std::string::npos,
          "empty ZK audit JSON must contain audited_profiles:0");
  Require(empty_json.find("\"audited_snapshots\":0") != std::string::npos,
          "empty ZK audit JSON must contain audited_snapshots:0");
  Require(empty_json.find("\"compliance_score_pct\":100.00") !=
              std::string::npos,
          "empty ZK audit JSON must format compliance_score_pct as 100.00");

  // Populate 3 profiles and 3 snapshots across them (2 + 1 + 0).
  const prismd::ProfileRecord p1 =
      store.CreateProfile("Work", "win11-desktop-rtx4070", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Research", "macos15-m3-pro", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("Staging", "ubuntu24-intel-xe", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profiles must have non-empty IDs");

  Require(snapshots.CreateSnapshot(p1, "snap-1").has_value(),
          "first snapshot for p1 must succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-2").has_value(),
          "second snapshot for p1 must succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-1").has_value(),
          "first snapshot for p2 must succeed");

  const prismd::VaultZeroKnowledgeAudit pop_audit =
      prismd::BuildVaultZeroKnowledgeAudit(store, snapshots);
  Require(pop_audit.audited_profiles == 3,
          "populated ZK audit must count 3 profiles");
  Require(pop_audit.audited_snapshots == 3,
          "populated ZK audit must count 3 snapshots across profiles");
  Require(std::fabs(pop_audit.compliance_score_pct - 100.0) < 1e-9,
          "populated ZK audit compliance_score_pct must be 100.0");

  const std::string pop_json = prismd::VaultZeroKnowledgeAuditToJson(pop_audit);
  const std::string pop_json_repeat = prismd::VaultZeroKnowledgeAuditToJson(
      prismd::BuildVaultZeroKnowledgeAudit(store, snapshots));
  Require(pop_json == pop_json_repeat,
          "ZK audit JSON must be deterministic across repeated calls");
  Require(pop_json.find("\"audited_profiles\":3") != std::string::npos,
          "populated ZK audit JSON must contain audited_profiles:3");
  Require(pop_json.find("\"audited_snapshots\":3") != std::string::npos,
          "populated ZK audit JSON must contain audited_snapshots:3");
}

void TestVaultZeroKnowledgeAuditJsonControlSafety() {
  prismd::VaultZeroKnowledgeAudit hostile;
  hostile.cipher = "AES-\"256\"\\GCM\b\f\n\r\t";
  hostile.cipher.push_back('\0');
  hostile.cipher.push_back('\x01');
  hostile.cipher.push_back('\x1F');
  hostile.kdf = "PBKDF2\n\"quote\"\\slash\x07";
  hostile.zero_plaintext_at_rest = false;
  hostile.local_key_custody_only = false;
  hostile.aead_tag_verified = false;
  hostile.audited_profiles = 7;
  hostile.audited_snapshots = 11;
  hostile.compliance_score_pct = std::numeric_limits<double>::quiet_NaN();

  const std::string json_nan = prismd::VaultZeroKnowledgeAuditToJson(hostile);
  Require(!HasRawControlChar(json_nan),
          "ZK audit JSON must never emit raw control characters (< 0x20)");
  Require(json_nan.find("\\\"256\\\"") != std::string::npos,
          "ZK audit JSON must escape double quotes");
  Require(json_nan.find("\\\\GCM") != std::string::npos,
          "ZK audit JSON must escape backslashes");
  Require(json_nan.find("\\b\\f\\n\\r\\t") != std::string::npos,
          "ZK audit JSON must escape standard control chars");
  Require(json_nan.find("\\u0000\\u0001\\u001f") != std::string::npos,
          "ZK audit JSON must escape NUL and other C0 control chars as \\u00xx");
  Require(json_nan.find("\\u0007") != std::string::npos,
          "ZK audit JSON must escape BEL (0x07) in kdf");
  Require(json_nan.find("\"zero_plaintext_at_rest\":false") !=
              std::string::npos,
          "ZK audit JSON must serialize false zero_plaintext_at_rest");
  Require(json_nan.find("\"local_key_custody_only\":false") !=
              std::string::npos,
          "ZK audit JSON must serialize false local_key_custody_only");
  Require(json_nan.find("\"aead_tag_verified\":false") != std::string::npos,
          "ZK audit JSON must serialize false aead_tag_verified");
  Require(json_nan.find("\"compliance_score_pct\":0.00") != std::string::npos,
          "ZK audit JSON must sanitize NaN compliance_score_pct to 0.00");

  hostile.compliance_score_pct = std::numeric_limits<double>::infinity();
  const std::string json_inf = prismd::VaultZeroKnowledgeAuditToJson(hostile);
  Require(json_inf.find("\"compliance_score_pct\":0.00") != std::string::npos,
          "ZK audit JSON must sanitize +inf compliance_score_pct to 0.00");

  hostile.compliance_score_pct = -std::numeric_limits<double>::infinity();
  const std::string json_ninf = prismd::VaultZeroKnowledgeAuditToJson(hostile);
  Require(json_ninf.find("\"compliance_score_pct\":0.00") != std::string::npos,
          "ZK audit JSON must sanitize -inf compliance_score_pct to 0.00");
}

// ============================================================================
// 3. Bundled Cross-OS Font Registry Hardening
// ============================================================================

void TestBundledFontRegistryAllowlistsAndDeterminism() {
  ScopedTempDir temp_dir("font_registry");
  const std::filesystem::path missing_root = temp_dir.path / "does_not_exist";
  const std::filesystem::path file_root = temp_dir.path / "not_a_dir";
  {
    std::ofstream ofs(file_root);
    ofs << "regular file";
  }

  std::string nul_root = temp_dir.path.string();
  nul_root.push_back('\0');
  nul_root += "injected";

  // Missing, empty, regular-file, and NUL-containing roots must all report
  // font_root_present == false with the exact 4-OS canonical allowlist.
  const std::vector<std::string> invalid_roots = {
      "", missing_root.string(), file_root.string(), nul_root};
  for (const std::string& root : invalid_roots) {
    const prismd::BundledFontRegistryStatus st =
        prismd::BuildBundledFontRegistryStatus(root);
    Require(!st.font_root_present,
            "invalid/missing font root must report font_root_present == false");
    Require(st.os_families_supported == 4,
            "font registry must support exactly 4 canonical OS families");
    Require(st.packs_present_on_disk == 0,
            "invalid/missing font root must report 0 packs_present_on_disk");
    Require(st.total_expected_fonts == 296,
            "total_expected_fonts must equal 81 + 114 + 54 + 47 = 296");
    Require(st.cross_os_isolation_enforced,
            "cross_os_isolation_enforced must always be true");
    Require(st.registered_packs.size() == 4,
            "registered_packs must contain 4 canonical entries");

    Require(st.registered_packs[0].os_family == "windows" &&
                st.registered_packs[0].pack_name == "windows11-core-fonts" &&
                st.registered_packs[0].expected_core_fonts == 81 &&
                !st.registered_packs[0].present_on_disk &&
                st.registered_packs[0].status == "fallback_host_filtered",
            "windows canonical font pack spec mismatch");
    Require(st.registered_packs[1].os_family == "macos" &&
                st.registered_packs[1].pack_name ==
                    "macos15-sequoia-core-fonts" &&
                st.registered_packs[1].expected_core_fonts == 114 &&
                !st.registered_packs[1].present_on_disk &&
                st.registered_packs[1].status == "fallback_host_filtered",
            "macos canonical font pack spec mismatch");
    Require(st.registered_packs[2].os_family == "linux" &&
                st.registered_packs[2].pack_name == "ubuntu-linux-core-fonts" &&
                st.registered_packs[2].expected_core_fonts == 54 &&
                !st.registered_packs[2].present_on_disk &&
                st.registered_packs[2].status == "fallback_host_filtered",
            "linux canonical font pack spec mismatch");
    Require(st.registered_packs[3].os_family == "android" &&
                st.registered_packs[3].pack_name == "android15-core-fonts" &&
                st.registered_packs[3].expected_core_fonts == 47 &&
                !st.registered_packs[3].present_on_disk &&
                st.registered_packs[3].status == "fallback_host_filtered",
            "android canonical font pack spec mismatch");
  }

  // Partial on-disk presence: windows & linux as directories, macos as regular
  // file (must NOT count as present), plus rogue non-allowlisted OS dirs.
  const std::filesystem::path partial_root = temp_dir.path / "fonts_partial";
  std::filesystem::create_directories(partial_root / "windows");
  std::filesystem::create_directories(partial_root / "linux");
  std::filesystem::create_directories(partial_root / "freebsd");
  std::filesystem::create_directories(partial_root / "solaris");
  {
    std::ofstream ofs(partial_root / "macos");
    ofs << "file masquerading as directory";
  }

  const prismd::BundledFontRegistryStatus partial =
      prismd::BuildBundledFontRegistryStatus(partial_root.string());
  Require(partial.font_root_present,
          "partial font root directory must report font_root_present == true");
  Require(partial.os_families_supported == 4,
          "rogue OS directories must not alter os_families_supported");
  Require(partial.packs_present_on_disk == 2,
          "only windows and linux directories must count as present");
  Require(partial.registered_packs[0].present_on_disk &&
              partial.registered_packs[0].status == "ready",
          "windows pack directory must be ready");
  Require(!partial.registered_packs[1].present_on_disk &&
              partial.registered_packs[1].status == "fallback_host_filtered",
          "regular file named macos must not be treated as present pack");
  Require(partial.registered_packs[2].present_on_disk &&
              partial.registered_packs[2].status == "ready",
          "linux pack directory must be ready");
  Require(!partial.registered_packs[3].present_on_disk &&
              partial.registered_packs[3].status == "fallback_host_filtered",
          "missing android pack must remain fallback_host_filtered");

  // Determinism check across repeated invocations.
  const std::string partial_json_1 =
      prismd::BundledFontRegistryStatusToJson(partial);
  const std::string partial_json_2 = prismd::BundledFontRegistryStatusToJson(
      prismd::BuildBundledFontRegistryStatus(partial_root.string()));
  Require(partial_json_1 == partial_json_2,
          "font registry JSON must be byte-identical across repeated calls");
  Require(!HasRawControlOrDelChar(partial_json_1),
          "partial font registry JSON must have no raw control/DEL chars");
  Require(partial_json_1.find("freebsd") == std::string::npos &&
              partial_json_1.find("solaris") == std::string::npos,
          "rogue non-allowlisted OS directories must never leak into JSON");

  // Complete all 4 canonical OS directories.
  std::filesystem::remove(partial_root / "macos");
  std::filesystem::create_directories(partial_root / "macos");
  std::filesystem::create_directories(partial_root / "android");
  const prismd::BundledFontRegistryStatus full =
      prismd::BuildBundledFontRegistryStatus(partial_root.string());
  Require(full.font_root_present && full.packs_present_on_disk == 4,
          "all 4 canonical packs present must report packs_present_on_disk == 4");
  for (const prismd::OsFontPackEntry& pack : full.registered_packs) {
    Require(pack.present_on_disk && pack.status == "ready",
            "every canonical pack must be ready when all 4 dirs exist");
  }
}

void TestBundledFontRegistryJsonSafety() {
  prismd::BundledFontRegistryStatus hostile{};
  hostile.font_root_present = true;
  hostile.os_families_supported = 1;
  hostile.packs_present_on_disk = 1;
  hostile.total_expected_fonts = 81;
  hostile.cross_os_isolation_enforced = false;

  prismd::OsFontPackEntry entry{};
  entry.os_family = "win\"dow\\s\b\f\n\r\t";
  entry.os_family.push_back('\0');
  entry.os_family.push_back('\x01');
  entry.os_family.push_back('\x1F');
  entry.os_family.push_back('\x7F');
  entry.pack_name = "pack\"name\\with\nctrl\x0B";
  entry.expected_core_fonts = 81;
  entry.present_on_disk = true;
  entry.status = "ready\r\n\"ok\"";
  hostile.registered_packs.push_back(entry);

  const std::string json = prismd::BundledFontRegistryStatusToJson(hostile);
  Require(!HasRawControlOrDelChar(json),
          "font registry JSON must never emit raw control (<0x20) or DEL (0x7f)");
  Require(json.front() == '{' && json.back() == '}',
          "font registry JSON must be a JSON object");
  Require(json.find("\\\"dow\\\\s\\b\\f\\n\\r\\t\\u0000\\u0001\\u001f\\u007f") !=
              std::string::npos,
          "font registry JSON must escape quotes, slashes, C0 controls, and DEL");
  Require(json.find("\\u000b") != std::string::npos,
          "font registry JSON must escape vertical tab (0x0B)");
  Require(json.find("\"cross_os_isolation_enforced\":false") != std::string::npos,
          "font registry JSON must serialize false cross_os_isolation_enforced");
}

// ============================================================================
// 4. Per-Profile Relay Circuit Isolation Auditor Hardening
// ============================================================================

void TestRelayCircuitIsolationEmptyAndMultiProfile() {
  ScopedTempDir temp_dir("relay_circuit");
  prismd::ProfileStore store(temp_dir.path / "store");

  // Empty store posture.
  const prismd::RelayCircuitIsolationReport empty_rep =
      prismd::BuildRelayCircuitIsolationReport(store);
  Require(empty_rep.per_profile_circuit_isolation,
          "empty store must enforce per_profile_circuit_isolation");
  Require(empty_rep.credential_redaction_enforced,
          "empty store must enforce credential_redaction_enforced");
  Require(empty_rep.total_profiles == 0,
          "empty store must report 0 total_profiles");
  Require(empty_rep.relay_backed_profiles == 0,
          "empty store must report 0 relay_backed_profiles");
  Require(empty_rep.direct_profiles == 0,
          "empty store must report 0 direct_profiles");
  Require(empty_rep.isolated_circuits == 0,
          "empty store must report 0 isolated_circuits");
  Require(std::fabs(empty_rep.isolation_coverage_pct - 100.0) < 1e-9,
          "empty store must report 100.0% isolation coverage");

  const std::string empty_json =
      prismd::RelayCircuitIsolationReportToJson(empty_rep);
  Require(!HasRawControlChar(empty_json),
          "empty relay circuit JSON must have no raw control chars");
  Require(empty_json ==
              "{\"per_profile_circuit_isolation\":true,"
              "\"credential_redaction_enforced\":true,"
              "\"total_profiles\":0,\"relay_backed_profiles\":0,"
              "\"direct_profiles\":0,\"isolated_circuits\":0,"
              "\"isolation_coverage_pct\":100.00}",
          "empty relay circuit JSON must match exact canonical schema");

  // Multi-profile posture across distinct anchors and engine flavors.
  const prismd::ProfileRecord p1 =
      store.CreateProfile("Ops-1", "win11-desktop-rtx4070", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Ops-2", "macos15-m3-pro", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("Ops-3", "ubuntu24-intel-xe", "chromium");
  const prismd::ProfileRecord p4 =
      store.CreateProfile("Ops-4", "android15-pixel9", "gecko");

  const prismd::RelayCircuitIsolationReport multi_rep =
      prismd::BuildRelayCircuitIsolationReport(store);
  Require(multi_rep.per_profile_circuit_isolation,
          "multi-profile report must enforce per_profile_circuit_isolation");
  Require(multi_rep.credential_redaction_enforced,
          "multi-profile report must enforce credential_redaction_enforced");
  Require(multi_rep.total_profiles == 4,
          "multi-profile report must count 4 active profiles");
  Require(multi_rep.direct_profiles == 4,
          "multi-profile report must classify 4 profiles as direct");
  Require(multi_rep.relay_backed_profiles == 0,
          "multi-profile report must report 0 relay_backed_profiles");
  Require(multi_rep.isolated_circuits == 4,
          "each active profile with safe ID must get an isolated circuit");
  Require(std::fabs(multi_rep.isolation_coverage_pct - 100.0) < 1e-9,
          "multi-profile isolation coverage must be 100.0%");

  const std::string multi_json_1 =
      prismd::RelayCircuitIsolationReportToJson(multi_rep);
  const std::string multi_json_2 = prismd::RelayCircuitIsolationReportToJson(
      prismd::BuildRelayCircuitIsolationReport(store));
  Require(multi_json_1 == multi_json_2,
          "multi-profile relay circuit JSON must be deterministic");
  Require(multi_json_1.find("\"total_profiles\":4") != std::string::npos &&
              multi_json_1.find("\"isolated_circuits\":4") !=
                  std::string::npos &&
              multi_json_1.find("\"isolation_coverage_pct\":100.00") !=
                  std::string::npos,
          "multi-profile relay circuit JSON must reflect 4 isolated circuits");

  // Deleting a profile must decrement counts cleanly.
  Require(store.DeleteProfile(p2.id), "deleting p2 must succeed");
  const prismd::RelayCircuitIsolationReport after_del =
      prismd::BuildRelayCircuitIsolationReport(store);
  Require(after_del.total_profiles == 3 && after_del.direct_profiles == 3 &&
              after_del.isolated_circuits == 3 &&
              std::fabs(after_del.isolation_coverage_pct - 100.0) < 1e-9,
          "report after deleting 1 profile must reflect 3 isolated circuits");

  // Deleting all remaining profiles must return cleanly to empty posture.
  Require(store.DeleteProfile(p1.id) && store.DeleteProfile(p3.id) &&
              store.DeleteProfile(p4.id),
          "deleting remaining profiles must succeed");
  const prismd::RelayCircuitIsolationReport all_del =
      prismd::BuildRelayCircuitIsolationReport(store);
  Require(all_del.total_profiles == 0 && all_del.isolated_circuits == 0 &&
              std::fabs(all_del.isolation_coverage_pct - 100.0) < 1e-9,
          "report after deleting all profiles must return to empty 100% posture");
}

void TestRelayCircuitIsolationJsonSafety() {
  prismd::RelayCircuitIsolationReport synthetic{};
  synthetic.per_profile_circuit_isolation = false;
  synthetic.credential_redaction_enforced = false;
  synthetic.total_profiles = 5;
  synthetic.relay_backed_profiles = 2;
  synthetic.direct_profiles = 3;
  synthetic.isolated_circuits = 4;
  synthetic.isolation_coverage_pct = 80.0;

  const std::string synth_json =
      prismd::RelayCircuitIsolationReportToJson(synthetic);
  Require(!HasRawControlChar(synth_json),
          "synthetic relay circuit JSON must have no raw control chars");
  Require(synth_json ==
              "{\"per_profile_circuit_isolation\":false,"
              "\"credential_redaction_enforced\":false,"
              "\"total_profiles\":5,\"relay_backed_profiles\":2,"
              "\"direct_profiles\":3,\"isolated_circuits\":4,"
              "\"isolation_coverage_pct\":80.00}",
          "synthetic relay circuit JSON must match exact expected output");

  // Non-finite doubles (NaN, +inf, -inf) must be sanitized to 0.00.
  synthetic.isolation_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  const std::string nan_json =
      prismd::RelayCircuitIsolationReportToJson(synthetic);
  Require(nan_json.find("\"isolation_coverage_pct\":0.00") !=
              std::string::npos,
          "NaN isolation_coverage_pct must serialize as 0.00");

  synthetic.isolation_coverage_pct = std::numeric_limits<double>::infinity();
  const std::string inf_json =
      prismd::RelayCircuitIsolationReportToJson(synthetic);
  Require(inf_json.find("\"isolation_coverage_pct\":0.00") !=
              std::string::npos,
          "+inf isolation_coverage_pct must serialize as 0.00");

  synthetic.isolation_coverage_pct = -std::numeric_limits<double>::infinity();
  const std::string ninf_json =
      prismd::RelayCircuitIsolationReportToJson(synthetic);
  Require(ninf_json.find("\"isolation_coverage_pct\":0.00") !=
              std::string::npos,
          "-inf isolation_coverage_pct must serialize as 0.00");
}

}  // namespace

int main() {
  TestCryptoVaultRoundTripAndNonDeterminism();
  TestCryptoVaultEmptyPlaintextAndPassphraseRejection();
  TestCryptoVaultTamperingAndMalformedEnvelopes();
  TestCryptoVaultPrimitives();

  TestVaultZeroKnowledgeAuditEmptyAndPopulated();
  TestVaultZeroKnowledgeAuditJsonControlSafety();

  TestBundledFontRegistryAllowlistsAndDeterminism();
  TestBundledFontRegistryJsonSafety();

  TestRelayCircuitIsolationEmptyAndMultiProfile();
  TestRelayCircuitIsolationJsonSafety();

  std::cout << "PASS: test_prismd_vault_font_and_circuit_hardening ("
            << g_assertions_passed << " assertions)\n";
  return 0;
}
