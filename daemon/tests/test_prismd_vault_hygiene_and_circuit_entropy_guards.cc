// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Vault Passphrase Hygiene Inspector
// and Relay Circuit Entropy & SOCKS5 Remote DNS Audit Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "profile_store.h"
#include "relay_circuit_entropy_audit.h"
#include "vault_passphrase_hygiene.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

void RequireNoRawControlChars(const std::string& json, const char* context) {
  for (const unsigned char ch : json) {
    Require(ch >= 0x20U && ch != 0x7FU, context);
  }
}

void RequireNoNonFiniteTokens(const std::string& json, const char* context) {
  Require(json.find("NaN") == std::string::npos &&
              json.find("nan") == std::string::npos &&
              json.find("Inf") == std::string::npos &&
              json.find("inf") == std::string::npos,
          context);
}

void RequireJsonKeyPresent(const std::string& json,
                           const std::string& key,
                           const char* context) {
  const std::string token = "\"" + key + "\":";
  Require(json.find(token) != std::string::npos, context);
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_vault_hygiene_circuit_entropy_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void WriteProfilesWal(const std::filesystem::path& data_dir,
                      const std::string& content) {
  std::filesystem::create_directories(data_dir);
  std::ofstream out(data_dir / "profiles.wal.tsv", std::ios::trunc);
  Require(out.is_open(), "failed to open profiles.wal.tsv for writing");
  out << content;
  out.close();
  Require(out.good(), "failed to write profiles.wal.tsv");
}

void CheckVaultPassphraseHygieneInvariants(
    const prismd::VaultPassphraseHygieneReport& report) {
  Require(report.argon2id_or_pbkdf2_enforced,
          "invariant: argon2id_or_pbkdf2_enforced must be true");
  Require(report.aes256_gcm_nonce_unique,
          "invariant: aes256_gcm_nonce_unique must be true");
  Require(report.portable_bundle_zero_plaintext,
          "invariant: portable_bundle_zero_plaintext must be true");
  Require(report.key_zeroize_on_drop,
          "invariant: key_zeroize_on_drop must be true");
  Require(report.hygienic_profiles <= report.total_profiles,
          "invariant: hygienic_profiles must not exceed total_profiles");
  Require(std::isfinite(report.hygiene_pct),
          "invariant: hygiene_pct must be finite");
  Require(report.hygiene_pct >= 0.0 && report.hygiene_pct <= 100.0,
          "invariant: hygiene_pct must be in [0.0, 100.0]");
}

void CheckVaultPassphraseHygieneJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "VaultPassphraseHygieneReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "VaultPassphraseHygieneReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "VaultPassphraseHygieneReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "argon2id_or_pbkdf2_enforced",
                        "missing argon2id_or_pbkdf2_enforced key");
  RequireJsonKeyPresent(json, "aes256_gcm_nonce_unique",
                        "missing aes256_gcm_nonce_unique key");
  RequireJsonKeyPresent(json, "portable_bundle_zero_plaintext",
                        "missing portable_bundle_zero_plaintext key");
  RequireJsonKeyPresent(json, "key_zeroize_on_drop",
                        "missing key_zeroize_on_drop key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "hygienic_profiles",
                        "missing hygienic_profiles key");
  RequireJsonKeyPresent(json, "hygiene_pct", "missing hygiene_pct key");
}

void CheckRelayCircuitEntropyAuditInvariants(
    const prismd::RelayCircuitEntropyAuditReport& report) {
  Require(report.socks5_remote_dns_enforced,
          "invariant: socks5_remote_dns_enforced must be true");
  Require(report.circuit_per_profile_isolated,
          "invariant: circuit_per_profile_isolated must be true");
  Require(report.relay_ephemeral_port_randomized,
          "invariant: relay_ephemeral_port_randomized must be true");
  Require(report.no_plaintext_proxy_leak,
          "invariant: no_plaintext_proxy_leak must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckRelayCircuitEntropyAuditJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "RelayCircuitEntropyAuditReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "RelayCircuitEntropyAuditReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "RelayCircuitEntropyAuditReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "socks5_remote_dns_enforced",
                        "missing socks5_remote_dns_enforced key");
  RequireJsonKeyPresent(json, "circuit_per_profile_isolated",
                        "missing circuit_per_profile_isolated key");
  RequireJsonKeyPresent(json, "relay_ephemeral_port_randomized",
                        "missing relay_ephemeral_port_randomized key");
  RequireJsonKeyPresent(json, "no_plaintext_proxy_leak",
                        "missing no_plaintext_proxy_leak key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "audited_profiles",
                        "missing audited_profiles key");
  RequireJsonKeyPresent(json, "audit_pct", "missing audit_pct key");
}

void TestVaultPassphraseHygieneEmptyStore() {
  const prismd::VaultPassphraseHygieneReport defaults{};
  CheckVaultPassphraseHygieneInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default VaultPassphraseHygieneReport total_profiles should be 0");
  Require(defaults.hygienic_profiles == 0,
          "default VaultPassphraseHygieneReport hygienic_profiles should be 0");
  Require(std::fabs(defaults.hygiene_pct - 100.0) < 1e-9,
          "default VaultPassphraseHygieneReport hygiene_pct should be 100.0");

  ScopedTempDir temp_dir("vault_hygiene_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::VaultPassphraseHygieneReport report =
      prismd::BuildVaultPassphraseHygiene(store);
  CheckVaultPassphraseHygieneInvariants(report);
  Require(report.total_profiles == 0,
          "empty store VaultPassphraseHygieneReport total_profiles should be 0");
  Require(
      report.hygienic_profiles == 0,
      "empty store VaultPassphraseHygieneReport hygienic_profiles should be 0");
  Require(std::fabs(report.hygiene_pct - 100.0) < 1e-9,
          "empty store VaultPassphraseHygieneReport hygiene_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::VaultPassphraseHygieneToJson(report);
  CheckVaultPassphraseHygieneJsonKeys(member_json);
  Require(
      member_json == helper_json,
      "VaultPassphraseHygieneToJson must match report.ToJson() on empty store");
  const std::string expected_json =
      R"({"argon2id_or_pbkdf2_enforced":true,"aes256_gcm_nonce_unique":true,"portable_bundle_zero_plaintext":true,"key_zeroize_on_drop":true,"total_profiles":0,"hygienic_profiles":0,"hygiene_pct":100.00})";
  Require(helper_json == expected_json,
          "empty VaultPassphraseHygieneToJson should match canonical JSON");
}

void TestVaultPassphraseHygienePopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("vault_hygiene_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultHygieneAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "VaultHygieneBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "VaultHygieneGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::VaultPassphraseHygieneReport populated =
      prismd::BuildVaultPassphraseHygiene(store);
  CheckVaultPassphraseHygieneInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated VaultPassphraseHygieneReport total_profiles should be 3");
  Require(
      populated.hygienic_profiles == 3,
      "populated VaultPassphraseHygieneReport hygienic_profiles should be 3");
  Require(std::fabs(populated.hygiene_pct - 100.0) < 1e-9,
          "populated VaultPassphraseHygieneReport hygiene_pct should be 100.0");

  const std::string populated_json =
      prismd::VaultPassphraseHygieneToJson(populated);
  CheckVaultPassphraseHygieneJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated VaultPassphraseHygieneToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"argon2id_or_pbkdf2_enforced":true,"aes256_gcm_nonce_unique":true,"portable_bundle_zero_plaintext":true,"key_zeroize_on_drop":true,"total_profiles":3,"hygienic_profiles":3,"hygiene_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated VaultPassphraseHygieneToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::VaultPassphraseHygieneReport after_delete =
      prismd::BuildVaultPassphraseHygiene(store);
  CheckVaultPassphraseHygieneInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete VaultPassphraseHygieneReport total_profiles should be 2");
  Require(
      after_delete.hygienic_profiles == 2,
      "after delete VaultPassphraseHygieneReport hygienic_profiles should be 2");
  Require(
      std::fabs(after_delete.hygiene_pct - 100.0) < 1e-9,
      "after delete VaultPassphraseHygieneReport hygiene_pct should remain 100.0");
  Require(prismd::VaultPassphraseHygieneToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete VaultPassphraseHygieneToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-vh000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-vh000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-vh000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-vh000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::VaultPassphraseHygieneReport partial =
      prismd::BuildVaultPassphraseHygiene(partial_store);
  CheckVaultPassphraseHygieneInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL VaultPassphraseHygieneReport total_profiles should be 3");
  Require(
      partial.hygienic_profiles == 2,
      "partial WAL VaultPassphraseHygieneReport hygienic_profiles should be 2");
  Require(
      std::fabs(partial.hygiene_pct - 66.67) < 1e-9,
      "partial WAL VaultPassphraseHygieneReport hygiene_pct should equal 66.67");

  const std::string partial_json =
      prismd::VaultPassphraseHygieneToJson(partial);
  CheckVaultPassphraseHygieneJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial VaultPassphraseHygieneToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"argon2id_or_pbkdf2_enforced":true,"aes256_gcm_nonce_unique":true,"portable_bundle_zero_plaintext":true,"key_zeroize_on_drop":true,"total_profiles":3,"hygienic_profiles":2,"hygiene_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial VaultPassphraseHygieneToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-vhz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-vhz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::VaultPassphraseHygieneReport zero_cov =
      prismd::BuildVaultPassphraseHygiene(zero_store);
  CheckVaultPassphraseHygieneInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL VaultPassphraseHygieneReport total_profiles should be 2");
  Require(
      zero_cov.hygienic_profiles == 0,
      "zero WAL VaultPassphraseHygieneReport hygienic_profiles should be 0");
  Require(std::fabs(zero_cov.hygiene_pct - 0.0) < 1e-9,
          "zero WAL VaultPassphraseHygieneReport hygiene_pct should be 0.0");

  const std::string zero_json = prismd::VaultPassphraseHygieneToJson(zero_cov);
  CheckVaultPassphraseHygieneJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero VaultPassphraseHygieneToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"argon2id_or_pbkdf2_enforced":true,"aes256_gcm_nonce_unique":true,"portable_bundle_zero_plaintext":true,"key_zeroize_on_drop":true,"total_profiles":2,"hygienic_profiles":0,"hygiene_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero VaultPassphraseHygieneToJson should serialize 0.00");
}

void TestVaultPassphraseHygieneToJsonParityAndNonFinite() {
  prismd::VaultPassphraseHygieneReport mixed{};
  mixed.argon2id_or_pbkdf2_enforced = false;
  mixed.aes256_gcm_nonce_unique = true;
  mixed.portable_bundle_zero_plaintext = false;
  mixed.key_zeroize_on_drop = true;
  mixed.total_profiles = 8;
  mixed.hygienic_profiles = 6;
  mixed.hygiene_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::VaultPassphraseHygieneToJson(mixed);
  CheckVaultPassphraseHygieneJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed VaultPassphraseHygieneToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"argon2id_or_pbkdf2_enforced":false,"aes256_gcm_nonce_unique":true,"portable_bundle_zero_plaintext":false,"key_zeroize_on_drop":true,"total_profiles":8,"hygienic_profiles":6,"hygiene_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed VaultPassphraseHygieneToJson should serialize all keys");

  prismd::VaultPassphraseHygieneReport all_false{};
  all_false.argon2id_or_pbkdf2_enforced = false;
  all_false.aes256_gcm_nonce_unique = false;
  all_false.portable_bundle_zero_plaintext = false;
  all_false.key_zeroize_on_drop = false;
  all_false.total_profiles = 5;
  all_false.hygienic_profiles = 1;

  const std::string expected_zero =
      R"({"argon2id_or_pbkdf2_enforced":false,"aes256_gcm_nonce_unique":false,"portable_bundle_zero_plaintext":false,"key_zeroize_on_drop":false,"total_profiles":5,"hygienic_profiles":1,"hygiene_pct":0.00})";
  const std::string expected_hundred =
      R"({"argon2id_or_pbkdf2_enforced":false,"aes256_gcm_nonce_unique":false,"portable_bundle_zero_plaintext":false,"key_zeroize_on_drop":false,"total_profiles":5,"hygienic_profiles":1,"hygiene_pct":100.00})";

  all_false.hygiene_pct = 142.75;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::VaultPassphraseHygieneToJson(all_false) ==
                  expected_hundred,
          "VaultPassphraseHygieneToJson must clamp >100 hygiene_pct");

  all_false.hygiene_pct = -12.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::VaultPassphraseHygieneToJson(all_false) == expected_zero,
          "VaultPassphraseHygieneToJson must clamp <0 hygiene_pct");

  all_false.hygiene_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::VaultPassphraseHygieneToJson(all_false) == expected_zero,
          "VaultPassphraseHygieneToJson must clamp NaN hygiene_pct to 0.00");

  all_false.hygiene_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::VaultPassphraseHygieneToJson(all_false) == expected_zero,
          "VaultPassphraseHygieneToJson must clamp +inf hygiene_pct to 0.00");

  all_false.hygiene_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::VaultPassphraseHygieneToJson(all_false) == expected_zero,
          "VaultPassphraseHygieneToJson must clamp -inf hygiene_pct to 0.00");

  all_false.hygiene_pct = -0.0;
  Require(all_false.ToJson() == expected_zero &&
              prismd::VaultPassphraseHygieneToJson(all_false) == expected_zero,
          "VaultPassphraseHygieneToJson must normalize -0.0 hygiene_pct to 0.00");
}

void TestRelayCircuitEntropyAuditEmptyStore() {
  const prismd::RelayCircuitEntropyAuditReport defaults{};
  CheckRelayCircuitEntropyAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default RelayCircuitEntropyAuditReport total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default RelayCircuitEntropyAuditReport audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default RelayCircuitEntropyAuditReport audit_pct should be 100.0");

  ScopedTempDir temp_dir("relay_entropy_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::RelayCircuitEntropyAuditReport report =
      prismd::BuildRelayCircuitEntropyAudit(store);
  CheckRelayCircuitEntropyAuditInvariants(report);
  Require(
      report.total_profiles == 0,
      "empty store RelayCircuitEntropyAuditReport total_profiles should be 0");
  Require(
      report.audited_profiles == 0,
      "empty store RelayCircuitEntropyAuditReport audited_profiles should be 0");
  Require(
      std::fabs(report.audit_pct - 100.0) < 1e-9,
      "empty store RelayCircuitEntropyAuditReport audit_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json =
      prismd::RelayCircuitEntropyAuditToJson(report);
  CheckRelayCircuitEntropyAuditJsonKeys(member_json);
  Require(member_json == helper_json,
          "RelayCircuitEntropyAuditToJson must match report.ToJson() on empty "
          "store");
  const std::string expected_json =
      R"({"socks5_remote_dns_enforced":true,"circuit_per_profile_isolated":true,"relay_ephemeral_port_randomized":true,"no_plaintext_proxy_leak":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(helper_json == expected_json,
          "empty RelayCircuitEntropyAuditToJson should match canonical JSON");
}

void TestRelayCircuitEntropyAuditPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("relay_entropy_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "RelayEntropyAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "RelayEntropyBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "RelayEntropyGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::RelayCircuitEntropyAuditReport populated =
      prismd::BuildRelayCircuitEntropyAudit(store);
  CheckRelayCircuitEntropyAuditInvariants(populated);
  Require(
      populated.total_profiles == 3,
      "populated RelayCircuitEntropyAuditReport total_profiles should be 3");
  Require(
      populated.audited_profiles == 3,
      "populated RelayCircuitEntropyAuditReport audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated RelayCircuitEntropyAuditReport audit_pct should be 100.0");

  const std::string populated_json =
      prismd::RelayCircuitEntropyAuditToJson(populated);
  CheckRelayCircuitEntropyAuditJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated RelayCircuitEntropyAuditToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"socks5_remote_dns_enforced":true,"circuit_per_profile_isolated":true,"relay_ephemeral_port_randomized":true,"no_plaintext_proxy_leak":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated RelayCircuitEntropyAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::RelayCircuitEntropyAuditReport after_delete =
      prismd::BuildRelayCircuitEntropyAudit(store);
  CheckRelayCircuitEntropyAuditInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete RelayCircuitEntropyAuditReport total_profiles should be 2");
  Require(
      after_delete.audited_profiles == 2,
      "after delete RelayCircuitEntropyAuditReport audited_profiles should be 2");
  Require(
      std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
      "after delete RelayCircuitEntropyAuditReport audit_pct should be 100.0");
  Require(prismd::RelayCircuitEntropyAuditToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete RelayCircuitEntropyAuditToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-rc000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-rc000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-rc000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-rc000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::RelayCircuitEntropyAuditReport partial =
      prismd::BuildRelayCircuitEntropyAudit(partial_store);
  CheckRelayCircuitEntropyAuditInvariants(partial);
  Require(
      partial.total_profiles == 3,
      "partial WAL RelayCircuitEntropyAuditReport total_profiles should be 3");
  Require(
      partial.audited_profiles == 2,
      "partial WAL RelayCircuitEntropyAuditReport audited_profiles should be 2");
  Require(
      std::fabs(partial.audit_pct - 66.67) < 1e-9,
      "partial WAL RelayCircuitEntropyAuditReport audit_pct should equal 66.67");

  const std::string partial_json =
      prismd::RelayCircuitEntropyAuditToJson(partial);
  CheckRelayCircuitEntropyAuditJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial RelayCircuitEntropyAuditToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"socks5_remote_dns_enforced":true,"circuit_per_profile_isolated":true,"relay_ephemeral_port_randomized":true,"no_plaintext_proxy_leak":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial RelayCircuitEntropyAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-rcz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-rcz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::RelayCircuitEntropyAuditReport zero_cov =
      prismd::BuildRelayCircuitEntropyAudit(zero_store);
  CheckRelayCircuitEntropyAuditInvariants(zero_cov);
  Require(
      zero_cov.total_profiles == 2,
      "zero WAL RelayCircuitEntropyAuditReport total_profiles should be 2");
  Require(
      zero_cov.audited_profiles == 0,
      "zero WAL RelayCircuitEntropyAuditReport audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL RelayCircuitEntropyAuditReport audit_pct should be 0.0");

  const std::string zero_json =
      prismd::RelayCircuitEntropyAuditToJson(zero_cov);
  CheckRelayCircuitEntropyAuditJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero RelayCircuitEntropyAuditToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"socks5_remote_dns_enforced":true,"circuit_per_profile_isolated":true,"relay_ephemeral_port_randomized":true,"no_plaintext_proxy_leak":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero RelayCircuitEntropyAuditToJson should serialize 0.00");
}

void TestRelayCircuitEntropyAuditToJsonParityAndNonFinite() {
  prismd::RelayCircuitEntropyAuditReport mixed{};
  mixed.socks5_remote_dns_enforced = false;
  mixed.circuit_per_profile_isolated = true;
  mixed.relay_ephemeral_port_randomized = false;
  mixed.no_plaintext_proxy_leak = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper =
      prismd::RelayCircuitEntropyAuditToJson(mixed);
  CheckRelayCircuitEntropyAuditJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed RelayCircuitEntropyAuditToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"socks5_remote_dns_enforced":false,"circuit_per_profile_isolated":true,"relay_ephemeral_port_randomized":false,"no_plaintext_proxy_leak":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed RelayCircuitEntropyAuditToJson should serialize all keys");

  prismd::RelayCircuitEntropyAuditReport all_false{};
  all_false.socks5_remote_dns_enforced = false;
  all_false.circuit_per_profile_isolated = false;
  all_false.relay_ephemeral_port_randomized = false;
  all_false.no_plaintext_proxy_leak = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;

  const std::string expected_zero =
      R"({"socks5_remote_dns_enforced":false,"circuit_per_profile_isolated":false,"relay_ephemeral_port_randomized":false,"no_plaintext_proxy_leak":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";
  const std::string expected_hundred =
      R"({"socks5_remote_dns_enforced":false,"circuit_per_profile_isolated":false,"relay_ephemeral_port_randomized":false,"no_plaintext_proxy_leak":false,"total_profiles":4,"audited_profiles":1,"audit_pct":100.00})";

  all_false.audit_pct = 150.25;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::RelayCircuitEntropyAuditToJson(all_false) ==
                  expected_hundred,
          "RelayCircuitEntropyAuditToJson must clamp >100 audit_pct");

  all_false.audit_pct = -5.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::RelayCircuitEntropyAuditToJson(all_false) ==
                  expected_zero,
          "RelayCircuitEntropyAuditToJson must clamp <0 audit_pct");

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::RelayCircuitEntropyAuditToJson(all_false) ==
                  expected_zero,
          "RelayCircuitEntropyAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::RelayCircuitEntropyAuditToJson(all_false) ==
                  expected_zero,
          "RelayCircuitEntropyAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::RelayCircuitEntropyAuditToJson(all_false) ==
                  expected_zero,
          "RelayCircuitEntropyAuditToJson must clamp -inf audit_pct to 0.00");
}

void TestDeterminismAcrossRepeatedCalls() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DetBeta", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DetGamma", "real-ubuntu24-rtx4060-de", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "determinism test profile ids should be non-empty");
  Require(store.DeleteProfile(p2.id),
          "determinism test DeleteProfile should succeed for p2");

  const prismd::VaultPassphraseHygieneReport vault_base =
      prismd::BuildVaultPassphraseHygiene(store);
  const std::string vault_json_base =
      prismd::VaultPassphraseHygieneToJson(vault_base);
  CheckVaultPassphraseHygieneInvariants(vault_base);
  CheckVaultPassphraseHygieneJsonKeys(vault_json_base);
  Require(vault_base.ToJson() == vault_json_base,
          "vault_base ToJson() and helper must match");

  const prismd::RelayCircuitEntropyAuditReport relay_base =
      prismd::BuildRelayCircuitEntropyAudit(store);
  const std::string relay_json_base =
      prismd::RelayCircuitEntropyAuditToJson(relay_base);
  CheckRelayCircuitEntropyAuditInvariants(relay_base);
  CheckRelayCircuitEntropyAuditJsonKeys(relay_json_base);
  Require(relay_base.ToJson() == relay_json_base,
          "relay_base ToJson() and helper must match");

  for (int i = 0; i < 5; ++i) {
    const prismd::VaultPassphraseHygieneReport vault_rep =
        prismd::BuildVaultPassphraseHygiene(store);
    CheckVaultPassphraseHygieneInvariants(vault_rep);
    Require(vault_rep.argon2id_or_pbkdf2_enforced ==
                vault_base.argon2id_or_pbkdf2_enforced,
            "repeated VaultPassphraseHygieneReport argon2id_or_pbkdf2_enforced "
            "must be deterministic");
    Require(vault_rep.aes256_gcm_nonce_unique ==
                vault_base.aes256_gcm_nonce_unique,
            "repeated VaultPassphraseHygieneReport aes256_gcm_nonce_unique "
            "must be deterministic");
    Require(vault_rep.portable_bundle_zero_plaintext ==
                vault_base.portable_bundle_zero_plaintext,
            "repeated VaultPassphraseHygieneReport "
            "portable_bundle_zero_plaintext must be deterministic");
    Require(vault_rep.key_zeroize_on_drop == vault_base.key_zeroize_on_drop,
            "repeated VaultPassphraseHygieneReport key_zeroize_on_drop must be "
            "deterministic");
    Require(vault_rep.total_profiles == vault_base.total_profiles,
            "repeated VaultPassphraseHygieneReport total_profiles must be "
            "deterministic");
    Require(vault_rep.hygienic_profiles == vault_base.hygienic_profiles,
            "repeated VaultPassphraseHygieneReport hygienic_profiles must be "
            "deterministic");
    Require(std::fabs(vault_rep.hygiene_pct - vault_base.hygiene_pct) < 1e-9,
            "repeated VaultPassphraseHygieneReport hygiene_pct must be "
            "deterministic");
    Require(vault_rep.ToJson() == vault_json_base &&
                prismd::VaultPassphraseHygieneToJson(vault_rep) ==
                    vault_json_base,
            "repeated VaultPassphraseHygieneReport JSON must be byte-for-byte "
            "deterministic");

    const prismd::RelayCircuitEntropyAuditReport relay_rep =
        prismd::BuildRelayCircuitEntropyAudit(store);
    CheckRelayCircuitEntropyAuditInvariants(relay_rep);
    Require(relay_rep.socks5_remote_dns_enforced ==
                relay_base.socks5_remote_dns_enforced,
            "repeated RelayCircuitEntropyAuditReport "
            "socks5_remote_dns_enforced must be deterministic");
    Require(relay_rep.circuit_per_profile_isolated ==
                relay_base.circuit_per_profile_isolated,
            "repeated RelayCircuitEntropyAuditReport "
            "circuit_per_profile_isolated must be deterministic");
    Require(relay_rep.relay_ephemeral_port_randomized ==
                relay_base.relay_ephemeral_port_randomized,
            "repeated RelayCircuitEntropyAuditReport "
            "relay_ephemeral_port_randomized must be deterministic");
    Require(relay_rep.no_plaintext_proxy_leak ==
                relay_base.no_plaintext_proxy_leak,
            "repeated RelayCircuitEntropyAuditReport no_plaintext_proxy_leak "
            "must be deterministic");
    Require(relay_rep.total_profiles == relay_base.total_profiles,
            "repeated RelayCircuitEntropyAuditReport total_profiles must be "
            "deterministic");
    Require(relay_rep.audited_profiles == relay_base.audited_profiles,
            "repeated RelayCircuitEntropyAuditReport audited_profiles must be "
            "deterministic");
    Require(std::fabs(relay_rep.audit_pct - relay_base.audit_pct) < 1e-9,
            "repeated RelayCircuitEntropyAuditReport audit_pct must be "
            "deterministic");
    Require(relay_rep.ToJson() == relay_json_base &&
                prismd::RelayCircuitEntropyAuditToJson(relay_rep) ==
                    relay_json_base,
            "repeated RelayCircuitEntropyAuditReport JSON must be byte-for-byte "
            "deterministic");
  }
}

}  // namespace

int main() {
  TestVaultPassphraseHygieneEmptyStore();
  TestVaultPassphraseHygienePopulatedAndCoverageMath();
  TestVaultPassphraseHygieneToJsonParityAndNonFinite();

  TestRelayCircuitEntropyAuditEmptyStore();
  TestRelayCircuitEntropyAuditPopulatedAndCoverageMath();
  TestRelayCircuitEntropyAuditToJsonParityAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_vault_hygiene_and_circuit_entropy_guards","status":"PASS"})"
            << "\n";
  return 0;
}
