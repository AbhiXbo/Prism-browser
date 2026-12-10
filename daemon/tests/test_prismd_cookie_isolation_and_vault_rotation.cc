// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Cookie Jar Isolation Auditor and
// Zero-Downtime Vault Key Rotation Planner

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "cookie_isolation_audit.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "vault_rotation_plan.h"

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
           ("prismd_cookie_vault_rot_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestCookieIsolationAuditEmptyStore() {
  ScopedTempDir temp_dir("cookie_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::CookieIsolationAudit audit =
      prismd::BuildCookieIsolationAudit(store);

  Require(audit.per_profile_db_partitioned,
          "empty store per_profile_db_partitioned should be true");
  Require(audit.first_party_cookie_jar_enforced,
          "empty store first_party_cookie_jar_enforced should be true");
  Require(audit.portable_cookie_key_wrapped,
          "empty store portable_cookie_key_wrapped should be true");
  Require(audit.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(audit.isolated_cookie_jars == 0,
          "empty store isolated_cookie_jars should be 0");
  Require(std::fabs(audit.isolation_compliance_pct - 100.0) < 1e-9,
          "empty store isolation_compliance_pct should be 100.0");

  const std::string expected_json =
      R"({"per_profile_db_partitioned":true,"first_party_cookie_jar_enforced":true,"portable_cookie_key_wrapped":true,"total_profiles":0,"isolated_cookie_jars":0,"isolation_compliance_pct":100.00})";
  Require(prismd::CookieIsolationAuditToJson(audit) == expected_json,
          "empty CookieIsolationAuditToJson should match canonical JSON");
}

void TestCookieIsolationAuditPopulatedStore() {
  ScopedTempDir temp_dir("cookie_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CookieAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "CookieBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "CookieGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::CookieIsolationAudit full_audit =
      prismd::BuildCookieIsolationAudit(store);

  Require(full_audit.per_profile_db_partitioned,
          "populated store per_profile_db_partitioned should be true");
  Require(full_audit.first_party_cookie_jar_enforced,
          "populated store first_party_cookie_jar_enforced should be true");
  Require(full_audit.portable_cookie_key_wrapped,
          "populated store portable_cookie_key_wrapped should be true");
  Require(full_audit.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(full_audit.isolated_cookie_jars == 3,
          "populated store isolated_cookie_jars should be 3");
  Require(std::fabs(full_audit.isolation_compliance_pct - 100.0) < 1e-9,
          "populated store isolation_compliance_pct should be 100.0");

  const std::string expected_full_json =
      R"({"per_profile_db_partitioned":true,"first_party_cookie_jar_enforced":true,"portable_cookie_key_wrapped":true,"total_profiles":3,"isolated_cookie_jars":3,"isolation_compliance_pct":100.00})";
  Require(prismd::CookieIsolationAuditToJson(full_audit) == expected_full_json,
          "populated CookieIsolationAuditToJson should match canonical JSON");

  // Delete one profile and verify counts remain consistent.
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::CookieIsolationAudit after_delete =
      prismd::BuildCookieIsolationAudit(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.isolated_cookie_jars == 2,
          "after delete isolated_cookie_jars should be 2");
  Require(std::fabs(after_delete.isolation_compliance_pct - 100.0) < 1e-9,
          "after delete isolation_compliance_pct should be 100.0");
}

void TestCookieIsolationAuditToJsonCustomAndNonFinite() {
  prismd::CookieIsolationAudit custom{};
  custom.per_profile_db_partitioned = false;
  custom.first_party_cookie_jar_enforced = false;
  custom.portable_cookie_key_wrapped = false;
  custom.total_profiles = 4;
  custom.isolated_cookie_jars = 3;
  custom.isolation_compliance_pct = 75.0;

  const std::string expected_custom =
      R"({"per_profile_db_partitioned":false,"first_party_cookie_jar_enforced":false,"portable_cookie_key_wrapped":false,"total_profiles":4,"isolated_cookie_jars":3,"isolation_compliance_pct":75.00})";
  Require(prismd::CookieIsolationAuditToJson(custom) == expected_custom,
          "custom CookieIsolationAuditToJson should serialize all fields accurately");

  const std::string expected_clamped =
      R"({"per_profile_db_partitioned":false,"first_party_cookie_jar_enforced":false,"portable_cookie_key_wrapped":false,"total_profiles":4,"isolated_cookie_jars":3,"isolation_compliance_pct":0.00})";

  custom.isolation_compliance_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::CookieIsolationAuditToJson(custom) == expected_clamped,
          "CookieIsolationAuditToJson must clamp NaN compliance_pct to 0.00");

  custom.isolation_compliance_pct = std::numeric_limits<double>::infinity();
  Require(prismd::CookieIsolationAuditToJson(custom) == expected_clamped,
          "CookieIsolationAuditToJson must clamp infinity compliance_pct to 0.00");
}

void TestVaultRotationPlanEmptyStore() {
  ScopedTempDir temp_dir("vault_rot_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::VaultRotationPlan plan =
      prismd::BuildVaultRotationPlan(store, snapshots);

  Require(plan.active_cipher == "AES-256-GCM",
          "empty store active_cipher should be AES-256-GCM");
  Require(plan.active_kdf == "HKDF-SHA256+PBKDF2",
          "empty store active_kdf should be HKDF-SHA256+PBKDF2");
  Require(plan.zero_downtime_supported,
          "empty store zero_downtime_supported should be true");
  Require(plan.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(plan.total_snapshots == 0,
          "empty store total_snapshots should be 0");
  Require(plan.recommended_batch_size == 16,
          "empty store recommended_batch_size should be 16");
  Require(plan.estimated_batches == 0,
          "empty store estimated_batches should be 0");

  const std::string expected_json =
      R"({"active_cipher":"AES-256-GCM","active_kdf":"HKDF-SHA256+PBKDF2","zero_downtime_supported":true,"total_profiles":0,"total_snapshots":0,"recommended_batch_size":16,"estimated_batches":0})";
  Require(prismd::VaultRotationPlanToJson(plan) == expected_json,
          "empty VaultRotationPlanToJson should match canonical JSON");
}

void TestVaultRotationPlanPopulatedAndBatchBoundaries() {
  ScopedTempDir temp_dir("vault_rot_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "VaultBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "VaultGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  // 3 profiles + 0 snapshots = 3 items -> ceil(3 / 16) = 1 batch.
  const prismd::VaultRotationPlan profiles_only =
      prismd::BuildVaultRotationPlan(store, snapshots);
  Require(profiles_only.active_cipher == "AES-256-GCM",
          "profiles-only active_cipher should be AES-256-GCM");
  Require(profiles_only.active_kdf == "HKDF-SHA256+PBKDF2",
          "profiles-only active_kdf should be HKDF-SHA256+PBKDF2");
  Require(profiles_only.zero_downtime_supported,
          "profiles-only zero_downtime_supported should be true");
  Require(profiles_only.total_profiles == 3,
          "profiles-only total_profiles should be 3");
  Require(profiles_only.total_snapshots == 0,
          "profiles-only total_snapshots should be 0");
  Require(profiles_only.recommended_batch_size == 16,
          "profiles-only recommended_batch_size should be 16");
  Require(profiles_only.estimated_batches == 1,
          "profiles-only estimated_batches should be 1");

  // Add 13 snapshots across profiles -> 3 + 13 = 16 items -> exactly 1 batch.
  for (int i = 0; i < 5; ++i) {
    Require(snapshots.CreateSnapshot(p1, "p1_snap_" + std::to_string(i)).has_value(),
            "CreateSnapshot for p1 should succeed");
  }
  for (int i = 0; i < 4; ++i) {
    Require(snapshots.CreateSnapshot(p2, "p2_snap_" + std::to_string(i)).has_value(),
            "CreateSnapshot for p2 should succeed");
  }
  for (int i = 0; i < 4; ++i) {
    Require(snapshots.CreateSnapshot(p3, "p3_snap_" + std::to_string(i)).has_value(),
            "CreateSnapshot for p3 should succeed");
  }

  const prismd::VaultRotationPlan exact_batch =
      prismd::BuildVaultRotationPlan(store, snapshots);
  Require(exact_batch.total_profiles == 3,
          "exact-batch total_profiles should be 3");
  Require(exact_batch.total_snapshots == 13,
          "exact-batch total_snapshots should be 13");
  Require(exact_batch.recommended_batch_size == 16,
          "exact-batch recommended_batch_size should be 16");
  Require(exact_batch.estimated_batches == 1,
          "exact-batch (16 items) estimated_batches should be 1");

  const std::string expected_exact_json =
      R"({"active_cipher":"AES-256-GCM","active_kdf":"HKDF-SHA256+PBKDF2","zero_downtime_supported":true,"total_profiles":3,"total_snapshots":13,"recommended_batch_size":16,"estimated_batches":1})";
  Require(prismd::VaultRotationPlanToJson(exact_batch) == expected_exact_json,
          "exact-batch VaultRotationPlanToJson should match canonical JSON");

  // Add 1 more snapshot -> 3 + 14 = 17 items -> ceil(17 / 16) = 2 batches.
  Require(snapshots.CreateSnapshot(p1, "p1_snap_overflow").has_value(),
          "overflow CreateSnapshot for p1 should succeed");
  const prismd::VaultRotationPlan two_batches =
      prismd::BuildVaultRotationPlan(store, snapshots);
  Require(two_batches.total_profiles == 3,
          "two-batches total_profiles should be 3");
  Require(two_batches.total_snapshots == 14,
          "two-batches total_snapshots should be 14");
  Require(two_batches.estimated_batches == 2,
          "two-batches (17 items) estimated_batches should be 2");

  const std::string expected_two_json =
      R"({"active_cipher":"AES-256-GCM","active_kdf":"HKDF-SHA256+PBKDF2","zero_downtime_supported":true,"total_profiles":3,"total_snapshots":14,"recommended_batch_size":16,"estimated_batches":2})";
  Require(prismd::VaultRotationPlanToJson(two_batches) == expected_two_json,
          "two-batches VaultRotationPlanToJson should match canonical JSON");

  // Delete p2 (1 profile + 4 snapshots) -> 2 profiles + 10 snapshots = 12 items -> 1 batch.
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::VaultRotationPlan after_delete =
      prismd::BuildVaultRotationPlan(store, snapshots);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.total_snapshots == 10,
          "after delete total_snapshots should be 10");
  Require(after_delete.estimated_batches == 1,
          "after delete (12 items) estimated_batches should be 1");
}

void TestVaultRotationPlanToJsonCustomAndEscaping() {
  prismd::VaultRotationPlan custom{};
  custom.active_cipher = "AES-\"256\"\\GCM\n";
  custom.active_kdf = "HKDF\tPBKDF2\x01";
  custom.zero_downtime_supported = false;
  custom.total_profiles = 20;
  custom.total_snapshots = 13;
  custom.recommended_batch_size = 8;
  custom.estimated_batches = 5;

  const std::string expected_custom =
      R"({"active_cipher":"AES-\"256\"\\GCM\n","active_kdf":"HKDF\tPBKDF2\u0001","zero_downtime_supported":false,"total_profiles":20,"total_snapshots":13,"recommended_batch_size":8,"estimated_batches":5})";
  Require(prismd::VaultRotationPlanToJson(custom) == expected_custom,
          "custom VaultRotationPlanToJson should escape strings and emit all fields");
}

}  // namespace

int main() {
  TestCookieIsolationAuditEmptyStore();
  TestCookieIsolationAuditPopulatedStore();
  TestCookieIsolationAuditToJsonCustomAndNonFinite();

  TestVaultRotationPlanEmptyStore();
  TestVaultRotationPlanPopulatedAndBatchBoundaries();
  TestVaultRotationPlanToJsonCustomAndEscaping();

  std::cout << R"({"suite":"prismd_cookie_isolation_and_vault_rotation","status":"PASS"})"
            << "\n";
  return 0;
}
