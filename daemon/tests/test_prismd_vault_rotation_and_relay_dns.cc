// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Vault Key Rotation, AEAD & Argon2
// KDF Audit and Relay DNS Leak Guard Inspectors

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
#include "relay_dns_leak_guard.h"
#include "vault_key_rotation_audit.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_vault_rotation_relay_dns_test_" + suffix + "_" +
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

void CheckVaultKeyRotationAuditInvariants(
    const prismd::VaultKeyRotationAudit& report) {
  Require(report.aead_cipher_aes256_gcm,
          "invariant: aead_cipher_aes256_gcm must be true");
  Require(report.argon2_kdf_hardened,
          "invariant: argon2_kdf_hardened must be true");
  Require(report.zero_knowledge_passphrase_isolated,
          "invariant: zero_knowledge_passphrase_isolated must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckRelayDnsLeakGuardInvariants(
    const prismd::RelayDnsLeakGuard& report) {
  Require(report.socks5h_remote_dns_enforced,
          "invariant: socks5h_remote_dns_enforced must be true");
  Require(report.doh_fpi_circuit_isolated,
          "invariant: doh_fpi_circuit_isolated must be true");
  Require(report.webrtc_local_ip_masked,
          "invariant: webrtc_local_ip_masked must be true");
  Require(report.dns_prefetch_disabled,
          "invariant: dns_prefetch_disabled must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void TestVaultKeyRotationAuditEmptyStore() {
  const prismd::VaultKeyRotationAudit defaults{};
  CheckVaultKeyRotationAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default VaultKeyRotationAudit total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default VaultKeyRotationAudit audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default VaultKeyRotationAudit audit_pct should be 100.0");

  ScopedTempDir temp_dir("vault_rotation_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::VaultKeyRotationAudit report =
      prismd::BuildVaultKeyRotationAudit(store);
  CheckVaultKeyRotationAuditInvariants(report);

  Require(report.total_profiles == 0,
          "empty store VaultKeyRotationAudit total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store VaultKeyRotationAudit audited_profiles should be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store VaultKeyRotationAudit audit_pct should be 100.0");

  const std::string expected_json =
      R"({"aead_cipher_aes256_gcm":true,"argon2_kdf_hardened":true,"zero_knowledge_passphrase_isolated":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(prismd::VaultKeyRotationAuditToJson(report) == expected_json,
          "empty VaultKeyRotationAuditToJson should match canonical JSON");
}

void TestVaultKeyRotationAuditSingleProfile() {
  ScopedTempDir temp_dir("vault_rotation_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultRotationSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::VaultKeyRotationAudit report =
      prismd::BuildVaultKeyRotationAudit(store);
  CheckVaultKeyRotationAuditInvariants(report);

  Require(report.total_profiles == 1,
          "single profile VaultKeyRotationAudit total_profiles should be 1");
  Require(report.audited_profiles == 1,
          "single profile VaultKeyRotationAudit audited_profiles should be 1");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "single profile VaultKeyRotationAudit audit_pct should be 100.0");

  const std::string expected_json =
      R"({"aead_cipher_aes256_gcm":true,"argon2_kdf_hardened":true,"zero_knowledge_passphrase_isolated":true,"total_profiles":1,"audited_profiles":1,"audit_pct":100.00})";
  Require(
      prismd::VaultKeyRotationAuditToJson(report) == expected_json,
      "single-profile VaultKeyRotationAuditToJson should match canonical JSON");
}

void TestVaultKeyRotationAuditMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("vault_rotation_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultRotationAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "VaultRotationBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "VaultRotationGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::VaultKeyRotationAudit populated =
      prismd::BuildVaultKeyRotationAudit(store);
  CheckVaultKeyRotationAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile VaultKeyRotationAudit total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "multi-profile VaultKeyRotationAudit audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "multi-profile VaultKeyRotationAudit audit_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"aead_cipher_aes256_gcm":true,"argon2_kdf_hardened":true,"zero_knowledge_passphrase_isolated":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(
      prismd::VaultKeyRotationAuditToJson(populated) == expected_populated_json,
      "multi-profile VaultKeyRotationAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::VaultKeyRotationAudit after_delete =
      prismd::BuildVaultKeyRotationAudit(store);
  CheckVaultKeyRotationAuditInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete VaultKeyRotationAudit total_profiles should be 2");
  Require(after_delete.audited_profiles == 2,
          "after delete VaultKeyRotationAudit audited_profiles should be 2");
  Require(std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
          "after delete VaultKeyRotationAudit audit_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"aead_cipher_aes256_gcm":true,"argon2_kdf_hardened":true,"zero_knowledge_passphrase_isolated":true,"total_profiles":2,"audited_profiles":2,"audit_pct":100.00})";
  Require(
      prismd::VaultKeyRotationAuditToJson(after_delete) ==
          expected_after_delete_json,
      "after-delete VaultKeyRotationAuditToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-v0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-v0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-v0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-v0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::VaultKeyRotationAudit partial =
      prismd::BuildVaultKeyRotationAudit(partial_store);
  CheckVaultKeyRotationAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL VaultKeyRotationAudit total_profiles should count active profiles");
  Require(partial.audited_profiles == 2,
          "partial WAL VaultKeyRotationAudit audited_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.audit_pct - 66.67) < 1e-9,
          "partial WAL VaultKeyRotationAudit audit_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"aead_cipher_aes256_gcm":true,"argon2_kdf_hardened":true,"zero_knowledge_passphrase_isolated":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(prismd::VaultKeyRotationAuditToJson(partial) == expected_partial_json,
          "partial VaultKeyRotationAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-vz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-vz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::VaultKeyRotationAudit zero_cov =
      prismd::BuildVaultKeyRotationAudit(zero_store);
  CheckVaultKeyRotationAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL VaultKeyRotationAudit total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero-coverage WAL VaultKeyRotationAudit audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero-coverage WAL VaultKeyRotationAudit audit_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"aead_cipher_aes256_gcm":true,"argon2_kdf_hardened":true,"zero_knowledge_passphrase_isolated":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(prismd::VaultKeyRotationAuditToJson(zero_cov) == expected_zero_json,
          "zero-coverage VaultKeyRotationAuditToJson should serialize 0.00");
}

void TestVaultKeyRotationAuditToJsonCustomAndNonFinite() {
  prismd::VaultKeyRotationAudit mixed{};
  mixed.aead_cipher_aes256_gcm = false;
  mixed.argon2_kdf_hardened = true;
  mixed.zero_knowledge_passphrase_isolated = false;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string expected_mixed =
      R"({"aead_cipher_aes256_gcm":false,"argon2_kdf_hardened":true,"zero_knowledge_passphrase_isolated":false,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(
      prismd::VaultKeyRotationAuditToJson(mixed) == expected_mixed,
      "mixed VaultKeyRotationAuditToJson should serialize all keys accurately");

  prismd::VaultKeyRotationAudit all_false{};
  all_false.aead_cipher_aes256_gcm = false;
  all_false.argon2_kdf_hardened = false;
  all_false.zero_knowledge_passphrase_isolated = false;
  all_false.total_profiles = 5;
  all_false.audited_profiles = 1;
  all_false.audit_pct = 20.25;

  const std::string expected_all_false =
      R"({"aead_cipher_aes256_gcm":false,"argon2_kdf_hardened":false,"zero_knowledge_passphrase_isolated":false,"total_profiles":5,"audited_profiles":1,"audit_pct":20.25})";
  Require(prismd::VaultKeyRotationAuditToJson(all_false) == expected_all_false,
          "all-false VaultKeyRotationAuditToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"aead_cipher_aes256_gcm":false,"argon2_kdf_hardened":false,"zero_knowledge_passphrase_isolated":false,"total_profiles":5,"audited_profiles":1,"audit_pct":0.00})";

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::VaultKeyRotationAuditToJson(all_false) == expected_clamped,
          "VaultKeyRotationAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(prismd::VaultKeyRotationAuditToJson(all_false) == expected_clamped,
          "VaultKeyRotationAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::VaultKeyRotationAuditToJson(all_false) == expected_clamped,
          "VaultKeyRotationAuditToJson must clamp -inf audit_pct to 0.00");

  all_false.audit_pct = -0.0;
  Require(prismd::VaultKeyRotationAuditToJson(all_false) == expected_clamped,
          "VaultKeyRotationAuditToJson must normalize -0.0 audit_pct to 0.00");
}

void TestRelayDnsLeakGuardEmptyStore() {
  const prismd::RelayDnsLeakGuard defaults{};
  CheckRelayDnsLeakGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default RelayDnsLeakGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default RelayDnsLeakGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default RelayDnsLeakGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("relay_dns_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::RelayDnsLeakGuard report =
      prismd::BuildRelayDnsLeakGuard(store);
  CheckRelayDnsLeakGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store RelayDnsLeakGuard total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store RelayDnsLeakGuard guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store RelayDnsLeakGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"socks5h_remote_dns_enforced":true,"doh_fpi_circuit_isolated":true,"webrtc_local_ip_masked":true,"dns_prefetch_disabled":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(prismd::RelayDnsLeakGuardToJson(report) == expected_json,
          "empty RelayDnsLeakGuardToJson should match canonical JSON");
}

void TestRelayDnsLeakGuardSingleProfile() {
  ScopedTempDir temp_dir("relay_dns_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "RelayDnsSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::RelayDnsLeakGuard report =
      prismd::BuildRelayDnsLeakGuard(store);
  CheckRelayDnsLeakGuardInvariants(report);

  Require(report.total_profiles == 1,
          "single profile RelayDnsLeakGuard total_profiles should be 1");
  Require(report.guarded_profiles == 1,
          "single profile RelayDnsLeakGuard guarded_profiles should be 1");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "single profile RelayDnsLeakGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"socks5h_remote_dns_enforced":true,"doh_fpi_circuit_isolated":true,"webrtc_local_ip_masked":true,"dns_prefetch_disabled":true,"total_profiles":1,"guarded_profiles":1,"guard_pct":100.00})";
  Require(prismd::RelayDnsLeakGuardToJson(report) == expected_json,
          "single-profile RelayDnsLeakGuardToJson should match canonical JSON");
}

void TestRelayDnsLeakGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("relay_dns_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "RelayDnsAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "RelayDnsBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "RelayDnsGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::RelayDnsLeakGuard populated =
      prismd::BuildRelayDnsLeakGuard(store);
  CheckRelayDnsLeakGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile RelayDnsLeakGuard total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "multi-profile RelayDnsLeakGuard guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "multi-profile RelayDnsLeakGuard guard_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"socks5h_remote_dns_enforced":true,"doh_fpi_circuit_isolated":true,"webrtc_local_ip_masked":true,"dns_prefetch_disabled":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(prismd::RelayDnsLeakGuardToJson(populated) == expected_populated_json,
          "multi-profile RelayDnsLeakGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::RelayDnsLeakGuard after_delete =
      prismd::BuildRelayDnsLeakGuard(store);
  CheckRelayDnsLeakGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete RelayDnsLeakGuard total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete RelayDnsLeakGuard guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete RelayDnsLeakGuard guard_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"socks5h_remote_dns_enforced":true,"doh_fpi_circuit_isolated":true,"webrtc_local_ip_masked":true,"dns_prefetch_disabled":true,"total_profiles":2,"guarded_profiles":2,"guard_pct":100.00})";
  Require(
      prismd::RelayDnsLeakGuardToJson(after_delete) ==
          expected_after_delete_json,
      "after-delete RelayDnsLeakGuardToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-r0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-r0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-r0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-r0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::RelayDnsLeakGuard partial =
      prismd::BuildRelayDnsLeakGuard(partial_store);
  CheckRelayDnsLeakGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL RelayDnsLeakGuard total_profiles should count active profiles");
  Require(partial.guarded_profiles == 2,
          "partial WAL RelayDnsLeakGuard guarded_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL RelayDnsLeakGuard guard_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"socks5h_remote_dns_enforced":true,"doh_fpi_circuit_isolated":true,"webrtc_local_ip_masked":true,"dns_prefetch_disabled":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(prismd::RelayDnsLeakGuardToJson(partial) == expected_partial_json,
          "partial RelayDnsLeakGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-rz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-rz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::RelayDnsLeakGuard zero_cov =
      prismd::BuildRelayDnsLeakGuard(zero_store);
  CheckRelayDnsLeakGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL RelayDnsLeakGuard total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero-coverage WAL RelayDnsLeakGuard guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero-coverage WAL RelayDnsLeakGuard guard_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"socks5h_remote_dns_enforced":true,"doh_fpi_circuit_isolated":true,"webrtc_local_ip_masked":true,"dns_prefetch_disabled":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(prismd::RelayDnsLeakGuardToJson(zero_cov) == expected_zero_json,
          "zero-coverage RelayDnsLeakGuardToJson should serialize 0.00");
}

void TestRelayDnsLeakGuardToJsonCustomAndNonFinite() {
  prismd::RelayDnsLeakGuard mixed{};
  mixed.socks5h_remote_dns_enforced = false;
  mixed.doh_fpi_circuit_isolated = true;
  mixed.webrtc_local_ip_masked = false;
  mixed.dns_prefetch_disabled = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string expected_mixed =
      R"({"socks5h_remote_dns_enforced":false,"doh_fpi_circuit_isolated":true,"webrtc_local_ip_masked":false,"dns_prefetch_disabled":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(prismd::RelayDnsLeakGuardToJson(mixed) == expected_mixed,
          "mixed RelayDnsLeakGuardToJson should serialize all keys accurately");

  prismd::RelayDnsLeakGuard all_false{};
  all_false.socks5h_remote_dns_enforced = false;
  all_false.doh_fpi_circuit_isolated = false;
  all_false.webrtc_local_ip_masked = false;
  all_false.dns_prefetch_disabled = false;
  all_false.total_profiles = 4;
  all_false.guarded_profiles = 1;
  all_false.guard_pct = 25.25;

  const std::string expected_all_false =
      R"({"socks5h_remote_dns_enforced":false,"doh_fpi_circuit_isolated":false,"webrtc_local_ip_masked":false,"dns_prefetch_disabled":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":25.25})";
  Require(prismd::RelayDnsLeakGuardToJson(all_false) == expected_all_false,
          "all-false RelayDnsLeakGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"socks5h_remote_dns_enforced":false,"doh_fpi_circuit_isolated":false,"webrtc_local_ip_masked":false,"dns_prefetch_disabled":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":0.00})";

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::RelayDnsLeakGuardToJson(all_false) == expected_clamped,
          "RelayDnsLeakGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::RelayDnsLeakGuardToJson(all_false) == expected_clamped,
          "RelayDnsLeakGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::RelayDnsLeakGuardToJson(all_false) == expected_clamped,
          "RelayDnsLeakGuardToJson must clamp -inf guard_pct to 0.00");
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

  const prismd::VaultKeyRotationAudit vault_baseline =
      prismd::BuildVaultKeyRotationAudit(store);
  const std::string vault_json_baseline =
      prismd::VaultKeyRotationAuditToJson(vault_baseline);
  CheckVaultKeyRotationAuditInvariants(vault_baseline);

  const prismd::RelayDnsLeakGuard dns_baseline =
      prismd::BuildRelayDnsLeakGuard(store);
  const std::string dns_json_baseline =
      prismd::RelayDnsLeakGuardToJson(dns_baseline);
  CheckRelayDnsLeakGuardInvariants(dns_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::VaultKeyRotationAudit vault_repeat =
        prismd::BuildVaultKeyRotationAudit(store);
    CheckVaultKeyRotationAuditInvariants(vault_repeat);
    Require(vault_repeat.aead_cipher_aes256_gcm ==
                vault_baseline.aead_cipher_aes256_gcm,
            "repeated VaultKeyRotationAudit aead_cipher_aes256_gcm must be deterministic");
    Require(vault_repeat.argon2_kdf_hardened ==
                vault_baseline.argon2_kdf_hardened,
            "repeated VaultKeyRotationAudit argon2_kdf_hardened must be deterministic");
    Require(vault_repeat.zero_knowledge_passphrase_isolated ==
                vault_baseline.zero_knowledge_passphrase_isolated,
            "repeated VaultKeyRotationAudit zero_knowledge_passphrase_isolated must be deterministic");
    Require(vault_repeat.total_profiles == vault_baseline.total_profiles,
            "repeated VaultKeyRotationAudit total_profiles must be deterministic");
    Require(vault_repeat.audited_profiles == vault_baseline.audited_profiles,
            "repeated VaultKeyRotationAudit audited_profiles must be deterministic");
    Require(std::fabs(vault_repeat.audit_pct - vault_baseline.audit_pct) < 1e-9,
            "repeated VaultKeyRotationAudit audit_pct must be deterministic");
    Require(prismd::VaultKeyRotationAuditToJson(vault_repeat) ==
                vault_json_baseline,
            "repeated VaultKeyRotationAuditToJson must be byte-for-byte deterministic");

    const prismd::RelayDnsLeakGuard dns_repeat =
        prismd::BuildRelayDnsLeakGuard(store);
    CheckRelayDnsLeakGuardInvariants(dns_repeat);
    Require(dns_repeat.socks5h_remote_dns_enforced ==
                dns_baseline.socks5h_remote_dns_enforced,
            "repeated RelayDnsLeakGuard socks5h_remote_dns_enforced must be deterministic");
    Require(dns_repeat.doh_fpi_circuit_isolated ==
                dns_baseline.doh_fpi_circuit_isolated,
            "repeated RelayDnsLeakGuard doh_fpi_circuit_isolated must be deterministic");
    Require(dns_repeat.webrtc_local_ip_masked ==
                dns_baseline.webrtc_local_ip_masked,
            "repeated RelayDnsLeakGuard webrtc_local_ip_masked must be deterministic");
    Require(dns_repeat.dns_prefetch_disabled ==
                dns_baseline.dns_prefetch_disabled,
            "repeated RelayDnsLeakGuard dns_prefetch_disabled must be deterministic");
    Require(dns_repeat.total_profiles == dns_baseline.total_profiles,
            "repeated RelayDnsLeakGuard total_profiles must be deterministic");
    Require(dns_repeat.guarded_profiles == dns_baseline.guarded_profiles,
            "repeated RelayDnsLeakGuard guarded_profiles must be deterministic");
    Require(std::fabs(dns_repeat.guard_pct - dns_baseline.guard_pct) < 1e-9,
            "repeated RelayDnsLeakGuard guard_pct must be deterministic");
    Require(prismd::RelayDnsLeakGuardToJson(dns_repeat) == dns_json_baseline,
            "repeated RelayDnsLeakGuardToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestVaultKeyRotationAuditEmptyStore();
  TestVaultKeyRotationAuditSingleProfile();
  TestVaultKeyRotationAuditMultiProfileDeletionAndCoverageMath();
  TestVaultKeyRotationAuditToJsonCustomAndNonFinite();

  TestRelayDnsLeakGuardEmptyStore();
  TestRelayDnsLeakGuardSingleProfile();
  TestRelayDnsLeakGuardMultiProfileDeletionAndCoverageMath();
  TestRelayDnsLeakGuardToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_vault_rotation_and_relay_dns","status":"PASS"})"
      << "\n";
  return 0;
}
