// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile CHIPS & Bounce Tracking Isolation
// Inspector and Per-Profile Vault KDF Integrity Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "chips_bounce_isolation.h"
#include "profile_store.h"
#include "vault_kdf_integrity.h"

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
           ("prismd_chips_vault_kdf_test_" + suffix + "_" +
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

void TestChipsBounceIsolationEmptyStore() {
  ScopedTempDir temp_dir("chips_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ChipsBounceIsolationReport report =
      prismd::BuildChipsBounceIsolationReport(store);

  Require(report.chips_partitioned_cookies_enforced,
          "empty store chips_partitioned_cookies_enforced should be true");
  Require(report.bounce_tracking_purge_enabled,
          "empty store bounce_tracking_purge_enabled should be true");
  Require(report.storage_buckets_isolated,
          "empty store storage_buckets_isolated should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.protected_profiles == 0,
          "empty store protected_profiles should be 0");
  Require(std::fabs(report.protection_coverage_pct - 100.0) < 1e-9,
          "empty store protection_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"chips_partitioned_cookies_enforced":true,"bounce_tracking_purge_enabled":true,"storage_buckets_isolated":true,"total_profiles":0,"protected_profiles":0,"protection_coverage_pct":100.00})";
  Require(prismd::ChipsBounceIsolationReportToJson(report) == expected_json,
          "empty ChipsBounceIsolationReportToJson should match canonical JSON");
}

void TestChipsBounceIsolationSingleProfile() {
  ScopedTempDir temp_dir("chips_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "ChipsSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::ChipsBounceIsolationReport report =
      prismd::BuildChipsBounceIsolationReport(store);

  Require(report.chips_partitioned_cookies_enforced,
          "single profile chips_partitioned_cookies_enforced should be true");
  Require(report.bounce_tracking_purge_enabled,
          "single profile bounce_tracking_purge_enabled should be true");
  Require(report.storage_buckets_isolated,
          "single profile storage_buckets_isolated should be true");
  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.protected_profiles == 1,
          "single profile protected_profiles should be 1");
  Require(std::fabs(report.protection_coverage_pct - 100.0) < 1e-9,
          "single profile protection_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"chips_partitioned_cookies_enforced":true,"bounce_tracking_purge_enabled":true,"storage_buckets_isolated":true,"total_profiles":1,"protected_profiles":1,"protection_coverage_pct":100.00})";
  Require(prismd::ChipsBounceIsolationReportToJson(report) == expected_json,
          "single-profile ChipsBounceIsolationReportToJson should match canonical JSON");
}

void TestChipsBounceIsolationMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("chips_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "ChipsAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "ChipsBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "ChipsGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::ChipsBounceIsolationReport populated =
      prismd::BuildChipsBounceIsolationReport(store);
  Require(populated.chips_partitioned_cookies_enforced,
          "multi-profile chips_partitioned_cookies_enforced should be true");
  Require(populated.bounce_tracking_purge_enabled,
          "multi-profile bounce_tracking_purge_enabled should be true");
  Require(populated.storage_buckets_isolated,
          "multi-profile storage_buckets_isolated should be true");
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.protected_profiles == 3,
          "multi-profile protected_profiles should be 3");
  Require(std::fabs(populated.protection_coverage_pct - 100.0) < 1e-9,
          "multi-profile protection_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"chips_partitioned_cookies_enforced":true,"bounce_tracking_purge_enabled":true,"storage_buckets_isolated":true,"total_profiles":3,"protected_profiles":3,"protection_coverage_pct":100.00})";
  Require(prismd::ChipsBounceIsolationReportToJson(populated) ==
              expected_populated_json,
          "multi-profile ChipsBounceIsolationReportToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::ChipsBounceIsolationReport after_delete =
      prismd::BuildChipsBounceIsolationReport(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.protected_profiles == 2,
          "after delete protected_profiles should be 2");
  Require(std::fabs(after_delete.protection_coverage_pct - 100.0) < 1e-9,
          "after delete protection_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"chips_partitioned_cookies_enforced":true,"bounce_tracking_purge_enabled":true,"storage_buckets_isolated":true,"total_profiles":2,"protected_profiles":2,"protection_coverage_pct":100.00})";
  Require(prismd::ChipsBounceIsolationReportToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete ChipsBounceIsolationReportToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-b0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-b0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-b0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-b0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::ChipsBounceIsolationReport partial =
      prismd::BuildChipsBounceIsolationReport(partial_store);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.protected_profiles == 2,
          "partial WAL protected_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.protection_coverage_pct - (200.0 / 3.0)) < 1e-9,
          "partial WAL protection_coverage_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"chips_partitioned_cookies_enforced":true,"bounce_tracking_purge_enabled":true,"storage_buckets_isolated":true,"total_profiles":3,"protected_profiles":2,"protection_coverage_pct":66.67})";
  Require(prismd::ChipsBounceIsolationReportToJson(partial) ==
              expected_partial_json,
          "partial ChipsBounceIsolationReportToJson should round protection_coverage_pct to 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-z0000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-z0000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::ChipsBounceIsolationReport zero_cov =
      prismd::BuildChipsBounceIsolationReport(zero_store);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.protected_profiles == 0,
          "zero-coverage WAL protected_profiles should be 0");
  Require(std::fabs(zero_cov.protection_coverage_pct - 0.0) < 1e-9,
          "zero-coverage WAL protection_coverage_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"chips_partitioned_cookies_enforced":true,"bounce_tracking_purge_enabled":true,"storage_buckets_isolated":true,"total_profiles":2,"protected_profiles":0,"protection_coverage_pct":0.00})";
  Require(prismd::ChipsBounceIsolationReportToJson(zero_cov) ==
              expected_zero_json,
          "zero-coverage ChipsBounceIsolationReportToJson should serialize 0.00");
}

void TestChipsBounceIsolationToJsonCustomAndNonFinite() {
  prismd::ChipsBounceIsolationReport mixed{};
  mixed.chips_partitioned_cookies_enforced = false;
  mixed.bounce_tracking_purge_enabled = true;
  mixed.storage_buckets_isolated = false;
  mixed.total_profiles = 8;
  mixed.protected_profiles = 6;
  mixed.protection_coverage_pct = 75.5;

  const std::string expected_mixed =
      R"({"chips_partitioned_cookies_enforced":false,"bounce_tracking_purge_enabled":true,"storage_buckets_isolated":false,"total_profiles":8,"protected_profiles":6,"protection_coverage_pct":75.50})";
  Require(prismd::ChipsBounceIsolationReportToJson(mixed) == expected_mixed,
          "mixed ChipsBounceIsolationReportToJson should serialize all keys accurately");

  prismd::ChipsBounceIsolationReport all_false{};
  all_false.chips_partitioned_cookies_enforced = false;
  all_false.bounce_tracking_purge_enabled = false;
  all_false.storage_buckets_isolated = false;
  all_false.total_profiles = 5;
  all_false.protected_profiles = 1;
  all_false.protection_coverage_pct = 20.25;

  const std::string expected_all_false =
      R"({"chips_partitioned_cookies_enforced":false,"bounce_tracking_purge_enabled":false,"storage_buckets_isolated":false,"total_profiles":5,"protected_profiles":1,"protection_coverage_pct":20.25})";
  Require(prismd::ChipsBounceIsolationReportToJson(all_false) ==
              expected_all_false,
          "all-false ChipsBounceIsolationReportToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"chips_partitioned_cookies_enforced":false,"bounce_tracking_purge_enabled":false,"storage_buckets_isolated":false,"total_profiles":5,"protected_profiles":1,"protection_coverage_pct":0.00})";

  all_false.protection_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::ChipsBounceIsolationReportToJson(all_false) ==
              expected_clamped,
          "ChipsBounceIsolationReportToJson must clamp NaN protection_coverage_pct to 0.00");

  all_false.protection_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::ChipsBounceIsolationReportToJson(all_false) ==
              expected_clamped,
          "ChipsBounceIsolationReportToJson must clamp +inf protection_coverage_pct to 0.00");

  all_false.protection_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::ChipsBounceIsolationReportToJson(all_false) ==
              expected_clamped,
          "ChipsBounceIsolationReportToJson must clamp -inf protection_coverage_pct to 0.00");
}

void TestVaultKdfIntegrityEmptyStore() {
  ScopedTempDir temp_dir("vault_kdf_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::VaultKdfIntegrityReport report =
      prismd::BuildVaultKdfIntegrityReport(store);

  Require(report.aes_256_gcm_enforced,
          "empty store aes_256_gcm_enforced should be true");
  Require(report.portable_profile_key_isolated,
          "empty store portable_profile_key_isolated should be true");
  Require(report.zero_plaintext_leakage,
          "empty store zero_plaintext_leakage should be true");
  Require(report.kdf_min_iterations == 200000,
          "empty store kdf_min_iterations should be 200000");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.encrypted_profiles == 0,
          "empty store encrypted_profiles should be 0");
  Require(std::fabs(report.integrity_coverage_pct - 100.0) < 1e-9,
          "empty store integrity_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"aes_256_gcm_enforced":true,"portable_profile_key_isolated":true,"zero_plaintext_leakage":true,"kdf_min_iterations":200000,"total_profiles":0,"encrypted_profiles":0,"integrity_coverage_pct":100.00})";
  Require(prismd::VaultKdfIntegrityReportToJson(report) == expected_json,
          "empty VaultKdfIntegrityReportToJson should match canonical JSON");
}

void TestVaultKdfIntegritySingleProfileAndZeroPlaintextLeak() {
  ScopedTempDir temp_dir("vault_kdf_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultSolo plaintext-sentinel-kdf-key", "real-windows11-rtx4070-us",
      "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::VaultKdfIntegrityReport report =
      prismd::BuildVaultKdfIntegrityReport(store);

  Require(report.aes_256_gcm_enforced,
          "single profile aes_256_gcm_enforced should be true");
  Require(report.portable_profile_key_isolated,
          "single profile portable_profile_key_isolated should be true");
  Require(report.zero_plaintext_leakage,
          "single profile zero_plaintext_leakage should be true");
  Require(report.kdf_min_iterations == 200000,
          "single profile kdf_min_iterations should be 200000");
  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.encrypted_profiles == 1,
          "single profile encrypted_profiles should be 1");
  Require(std::fabs(report.integrity_coverage_pct - 100.0) < 1e-9,
          "single profile integrity_coverage_pct should be 100.0");

  const std::string json = prismd::VaultKdfIntegrityReportToJson(report);
  const std::string expected_json =
      R"({"aes_256_gcm_enforced":true,"portable_profile_key_isolated":true,"zero_plaintext_leakage":true,"kdf_min_iterations":200000,"total_profiles":1,"encrypted_profiles":1,"integrity_coverage_pct":100.00})";
  Require(json == expected_json,
          "single-profile VaultKdfIntegrityReportToJson should match canonical JSON");
  Require(json.find("plaintext-sentinel-kdf-key") == std::string::npos,
          "VaultKdfIntegrityReportToJson must never leak profile plaintext");
}

void TestVaultKdfIntegrityMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("vault_kdf_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "VaultBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "VaultGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::VaultKdfIntegrityReport populated =
      prismd::BuildVaultKdfIntegrityReport(store);
  Require(populated.aes_256_gcm_enforced,
          "multi-profile aes_256_gcm_enforced should be true");
  Require(populated.portable_profile_key_isolated,
          "multi-profile portable_profile_key_isolated should be true");
  Require(populated.zero_plaintext_leakage,
          "multi-profile zero_plaintext_leakage should be true");
  Require(populated.kdf_min_iterations == 200000,
          "multi-profile kdf_min_iterations should be 200000");
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.encrypted_profiles == 3,
          "multi-profile encrypted_profiles should be 3");
  Require(std::fabs(populated.integrity_coverage_pct - 100.0) < 1e-9,
          "multi-profile integrity_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"aes_256_gcm_enforced":true,"portable_profile_key_isolated":true,"zero_plaintext_leakage":true,"kdf_min_iterations":200000,"total_profiles":3,"encrypted_profiles":3,"integrity_coverage_pct":100.00})";
  Require(prismd::VaultKdfIntegrityReportToJson(populated) ==
              expected_populated_json,
          "multi-profile VaultKdfIntegrityReportToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::VaultKdfIntegrityReport after_delete =
      prismd::BuildVaultKdfIntegrityReport(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.encrypted_profiles == 2,
          "after delete encrypted_profiles should be 2");
  Require(std::fabs(after_delete.integrity_coverage_pct - 100.0) < 1e-9,
          "after delete integrity_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"aes_256_gcm_enforced":true,"portable_profile_key_isolated":true,"zero_plaintext_leakage":true,"kdf_min_iterations":200000,"total_profiles":2,"encrypted_profiles":2,"integrity_coverage_pct":100.00})";
  Require(prismd::VaultKdfIntegrityReportToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete VaultKdfIntegrityReportToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-v0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-v0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-v0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-v0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::VaultKdfIntegrityReport partial =
      prismd::BuildVaultKdfIntegrityReport(partial_store);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.encrypted_profiles == 2,
          "partial WAL encrypted_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.integrity_coverage_pct - (200.0 / 3.0)) < 1e-9,
          "partial WAL integrity_coverage_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"aes_256_gcm_enforced":true,"portable_profile_key_isolated":true,"zero_plaintext_leakage":true,"kdf_min_iterations":200000,"total_profiles":3,"encrypted_profiles":2,"integrity_coverage_pct":66.67})";
  Require(prismd::VaultKdfIntegrityReportToJson(partial) ==
              expected_partial_json,
          "partial VaultKdfIntegrityReportToJson should round integrity_coverage_pct to 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-k0000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-k0000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::VaultKdfIntegrityReport zero_cov =
      prismd::BuildVaultKdfIntegrityReport(zero_store);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.encrypted_profiles == 0,
          "zero-coverage WAL encrypted_profiles should be 0");
  Require(std::fabs(zero_cov.integrity_coverage_pct - 0.0) < 1e-9,
          "zero-coverage WAL integrity_coverage_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"aes_256_gcm_enforced":true,"portable_profile_key_isolated":true,"zero_plaintext_leakage":true,"kdf_min_iterations":200000,"total_profiles":2,"encrypted_profiles":0,"integrity_coverage_pct":0.00})";
  Require(prismd::VaultKdfIntegrityReportToJson(zero_cov) == expected_zero_json,
          "zero-coverage VaultKdfIntegrityReportToJson should serialize 0.00");
}

void TestVaultKdfIntegrityToJsonCustomAndNonFinite() {
  prismd::VaultKdfIntegrityReport mixed{};
  mixed.aes_256_gcm_enforced = false;
  mixed.portable_profile_key_isolated = true;
  mixed.zero_plaintext_leakage = false;
  mixed.kdf_min_iterations = 600000;
  mixed.total_profiles = 8;
  mixed.encrypted_profiles = 6;
  mixed.integrity_coverage_pct = 75.5;

  const std::string expected_mixed =
      R"({"aes_256_gcm_enforced":false,"portable_profile_key_isolated":true,"zero_plaintext_leakage":false,"kdf_min_iterations":600000,"total_profiles":8,"encrypted_profiles":6,"integrity_coverage_pct":75.50})";
  Require(prismd::VaultKdfIntegrityReportToJson(mixed) == expected_mixed,
          "mixed VaultKdfIntegrityReportToJson should serialize all keys accurately");

  prismd::VaultKdfIntegrityReport all_false{};
  all_false.aes_256_gcm_enforced = false;
  all_false.portable_profile_key_isolated = false;
  all_false.zero_plaintext_leakage = false;
  all_false.kdf_min_iterations = 0;
  all_false.total_profiles = 4;
  all_false.encrypted_profiles = 1;
  all_false.integrity_coverage_pct = 25.25;

  const std::string expected_all_false =
      R"({"aes_256_gcm_enforced":false,"portable_profile_key_isolated":false,"zero_plaintext_leakage":false,"kdf_min_iterations":0,"total_profiles":4,"encrypted_profiles":1,"integrity_coverage_pct":25.25})";
  Require(prismd::VaultKdfIntegrityReportToJson(all_false) ==
              expected_all_false,
          "all-false VaultKdfIntegrityReportToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"aes_256_gcm_enforced":false,"portable_profile_key_isolated":false,"zero_plaintext_leakage":false,"kdf_min_iterations":0,"total_profiles":4,"encrypted_profiles":1,"integrity_coverage_pct":0.00})";

  all_false.integrity_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::VaultKdfIntegrityReportToJson(all_false) == expected_clamped,
          "VaultKdfIntegrityReportToJson must clamp NaN integrity_coverage_pct to 0.00");

  all_false.integrity_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::VaultKdfIntegrityReportToJson(all_false) == expected_clamped,
          "VaultKdfIntegrityReportToJson must clamp +inf integrity_coverage_pct to 0.00");

  all_false.integrity_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::VaultKdfIntegrityReportToJson(all_false) == expected_clamped,
          "VaultKdfIntegrityReportToJson must clamp -inf integrity_coverage_pct to 0.00");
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

  const prismd::ChipsBounceIsolationReport chips_baseline =
      prismd::BuildChipsBounceIsolationReport(store);
  const std::string chips_json_baseline =
      prismd::ChipsBounceIsolationReportToJson(chips_baseline);

  const prismd::VaultKdfIntegrityReport vault_baseline =
      prismd::BuildVaultKdfIntegrityReport(store);
  const std::string vault_json_baseline =
      prismd::VaultKdfIntegrityReportToJson(vault_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::ChipsBounceIsolationReport chips_repeat =
        prismd::BuildChipsBounceIsolationReport(store);
    Require(chips_repeat.chips_partitioned_cookies_enforced ==
                chips_baseline.chips_partitioned_cookies_enforced,
            "repeated ChipsBounceIsolationReport chips_partitioned_cookies_enforced must be deterministic");
    Require(chips_repeat.bounce_tracking_purge_enabled ==
                chips_baseline.bounce_tracking_purge_enabled,
            "repeated ChipsBounceIsolationReport bounce_tracking_purge_enabled must be deterministic");
    Require(chips_repeat.storage_buckets_isolated ==
                chips_baseline.storage_buckets_isolated,
            "repeated ChipsBounceIsolationReport storage_buckets_isolated must be deterministic");
    Require(chips_repeat.total_profiles == chips_baseline.total_profiles,
            "repeated ChipsBounceIsolationReport total_profiles must be deterministic");
    Require(chips_repeat.protected_profiles ==
                chips_baseline.protected_profiles,
            "repeated ChipsBounceIsolationReport protected_profiles must be deterministic");
    Require(std::fabs(chips_repeat.protection_coverage_pct -
                      chips_baseline.protection_coverage_pct) < 1e-9,
            "repeated ChipsBounceIsolationReport protection_coverage_pct must be deterministic");
    Require(prismd::ChipsBounceIsolationReportToJson(chips_repeat) ==
                chips_json_baseline,
            "repeated ChipsBounceIsolationReportToJson must be byte-for-byte deterministic");

    const prismd::VaultKdfIntegrityReport vault_repeat =
        prismd::BuildVaultKdfIntegrityReport(store);
    Require(vault_repeat.aes_256_gcm_enforced ==
                vault_baseline.aes_256_gcm_enforced,
            "repeated VaultKdfIntegrityReport aes_256_gcm_enforced must be deterministic");
    Require(vault_repeat.portable_profile_key_isolated ==
                vault_baseline.portable_profile_key_isolated,
            "repeated VaultKdfIntegrityReport portable_profile_key_isolated must be deterministic");
    Require(vault_repeat.zero_plaintext_leakage ==
                vault_baseline.zero_plaintext_leakage,
            "repeated VaultKdfIntegrityReport zero_plaintext_leakage must be deterministic");
    Require(vault_repeat.kdf_min_iterations ==
                vault_baseline.kdf_min_iterations,
            "repeated VaultKdfIntegrityReport kdf_min_iterations must be deterministic");
    Require(vault_repeat.total_profiles == vault_baseline.total_profiles,
            "repeated VaultKdfIntegrityReport total_profiles must be deterministic");
    Require(vault_repeat.encrypted_profiles ==
                vault_baseline.encrypted_profiles,
            "repeated VaultKdfIntegrityReport encrypted_profiles must be deterministic");
    Require(std::fabs(vault_repeat.integrity_coverage_pct -
                      vault_baseline.integrity_coverage_pct) < 1e-9,
            "repeated VaultKdfIntegrityReport integrity_coverage_pct must be deterministic");
    Require(prismd::VaultKdfIntegrityReportToJson(vault_repeat) ==
                vault_json_baseline,
            "repeated VaultKdfIntegrityReportToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestChipsBounceIsolationEmptyStore();
  TestChipsBounceIsolationSingleProfile();
  TestChipsBounceIsolationMultiProfileDeletionAndCoverageMath();
  TestChipsBounceIsolationToJsonCustomAndNonFinite();

  TestVaultKdfIntegrityEmptyStore();
  TestVaultKdfIntegritySingleProfileAndZeroPlaintextLeak();
  TestVaultKdfIntegrityMultiProfileDeletionAndCoverageMath();
  TestVaultKdfIntegrityToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_chips_bounce_and_vault_kdf","status":"PASS"})"
            << "\n";
  return 0;
}
