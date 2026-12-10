// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Snapshot Summary and Cryptographic Vault
// Status Inspector

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "snapshot_summary.h"
#include "vault_status.h"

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
           ("prismd_snap_summary_vault_status_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void WriteFileBytes(const std::filesystem::path& file_path,
                    const std::string& content) {
  std::filesystem::create_directories(file_path.parent_path());
  std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open test file for writing");
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  Require(out.good(), "failed to write test file bytes");
}

void TestSnapshotSummaryEmptyStore() {
  ScopedTempDir temp_dir("snap_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::FleetSnapshotSummary summary =
      prismd::SummarizeFleetSnapshots(store, snapshots);

  Require(summary.total_active_profiles == 0,
          "empty total_active_profiles should be 0");
  Require(summary.profiles_with_snapshots == 0,
          "empty profiles_with_snapshots should be 0");
  Require(summary.profiles_without_snapshots == 0,
          "empty profiles_without_snapshots should be 0");
  Require(summary.total_snapshots == 0, "empty total_snapshots should be 0");
  Require(summary.max_snapshots_per_profile == 0,
          "empty max_snapshots_per_profile should be 0");
  Require(summary.oldest_snapshot_at.empty(),
          "empty oldest_snapshot_at should be empty");
  Require(summary.newest_snapshot_at.empty(),
          "empty newest_snapshot_at should be empty");
  Require(summary.by_profile.empty(), "empty by_profile map should be empty");

  Require(
      prismd::SnapshotSummaryToJson(summary) ==
          R"({"total_active_profiles":0,"profiles_with_snapshots":0,"profiles_without_snapshots":0,"total_snapshots":0,"max_snapshots_per_profile":0,"oldest_snapshot_at":"","newest_snapshot_at":"","by_profile":{}})",
      "empty SnapshotSummaryToJson should match canonical JSON");
}

void TestSnapshotSummaryPopulatedAndDeletedExclusion() {
  ScopedTempDir temp_dir("snap_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p_with_snaps =
      store.CreateProfile("Alpha", "anc-win-01", "chromium");
  const prismd::ProfileRecord p_without_snaps =
      store.CreateProfile("Beta", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p_deleted =
      store.CreateProfile("Archived", "anc-lin-01", "chromium");

  Require(snapshots.CreateSnapshot(p_with_snaps, "snap-1").has_value(),
          "first snapshot for active profile should succeed");
  Require(snapshots.CreateSnapshot(p_with_snaps, "snap-2").has_value(),
          "second snapshot for active profile should succeed");
  Require(snapshots.CreateSnapshot(p_deleted, "snap-deleted").has_value(),
          "snapshot for soon-to-be-deleted profile should succeed");
  Require(store.DeleteProfile(p_deleted.id),
          "DeleteProfile should succeed for archived profile");

  const prismd::FleetSnapshotSummary summary =
      prismd::SummarizeFleetSnapshots(store, snapshots);

  Require(summary.total_active_profiles == 2,
          "total_active_profiles should count only non-deleted profiles (2)");
  Require(summary.profiles_with_snapshots == 1,
          "profiles_with_snapshots should be 1");
  Require(summary.profiles_without_snapshots == 1,
          "profiles_without_snapshots should be 1");
  Require(summary.total_snapshots == 2,
          "total_snapshots should be 2 (excluding deleted profile snapshots)");
  Require(summary.max_snapshots_per_profile == 2,
          "max_snapshots_per_profile should be 2");
  Require(!summary.oldest_snapshot_at.empty(),
          "oldest_snapshot_at should be non-empty");
  Require(!summary.newest_snapshot_at.empty(),
          "newest_snapshot_at should be non-empty");
  Require(summary.oldest_snapshot_at <= summary.newest_snapshot_at,
          "oldest_snapshot_at should be <= newest_snapshot_at");

  Require(summary.by_profile.size() == 2,
          "by_profile should contain exactly 2 active profiles");
  Require(summary.by_profile.count(p_with_snaps.id) == 1 &&
              summary.by_profile.at(p_with_snaps.id) == 2,
          "by_profile should map active profile with snapshots to 2");
  Require(summary.by_profile.count(p_without_snaps.id) == 1 &&
              summary.by_profile.at(p_without_snaps.id) == 0,
          "by_profile should map active profile without snapshots to 0");
  Require(summary.by_profile.count(p_deleted.id) == 0,
          "by_profile must exclude deleted profile");

  const std::string json = prismd::SnapshotSummaryToJson(summary);
  std::string expected_by_profile;
  bool first = true;
  for (const auto& [id, count] : summary.by_profile) {
    if (!first) {
      expected_by_profile += ",";
    }
    first = false;
    expected_by_profile += "\"" + id + "\":" + std::to_string(count);
  }
  const std::string expected_json =
      "{\"total_active_profiles\":2,"
      "\"profiles_with_snapshots\":1,"
      "\"profiles_without_snapshots\":1,"
      "\"total_snapshots\":2,"
      "\"max_snapshots_per_profile\":2,"
      "\"oldest_snapshot_at\":\"" +
      summary.oldest_snapshot_at +
      "\",\"newest_snapshot_at\":\"" + summary.newest_snapshot_at +
      "\",\"by_profile\":{" + expected_by_profile + "}}";

  Require(json == expected_json,
          "populated SnapshotSummaryToJson should match canonical JSON");
  Require(json.find(p_deleted.id) == std::string::npos,
          "SnapshotSummaryToJson must not include deleted profile ID");
}

void TestSnapshotSummaryToJsonEscaping() {
  prismd::FleetSnapshotSummary custom{};
  custom.total_active_profiles = 1;
  custom.profiles_with_snapshots = 1;
  custom.profiles_without_snapshots = 0;
  custom.total_snapshots = 3;
  custom.max_snapshots_per_profile = 3;
  custom.oldest_snapshot_at = "2026-01-01\"\\\b\f\n\r\t";
  custom.oldest_snapshot_at.push_back('\x07');
  custom.newest_snapshot_at = "2026-01-02T00:00:00Z";
  custom.by_profile["prof\"\\1"] = 3;

  Require(
      prismd::SnapshotSummaryToJson(custom) ==
          R"({"total_active_profiles":1,"profiles_with_snapshots":1,"profiles_without_snapshots":0,"total_snapshots":3,"max_snapshots_per_profile":3,"oldest_snapshot_at":"2026-01-01\"\\\b\f\n\r\t\u0007","newest_snapshot_at":"2026-01-02T00:00:00Z","by_profile":{"prof\"\\1":3}})",
      "SnapshotSummaryToJson must escape quotes, backslashes, and control chars");
}

void TestVaultStatusNonExistentDir() {
  ScopedTempDir temp_dir("vault_missing");
  const std::filesystem::path missing_dir = temp_dir.path / "does_not_exist";

  const prismd::VaultStatusReport report =
      prismd::InspectVaultStatus(missing_dir);

  Require(report.status == "uninitialized",
          "non-existent dir status should be uninitialized");
  Require(report.cipher == "AES-256-GCM", "cipher should be AES-256-GCM");
  Require(report.kdf == "PBKDF2-HMAC-SHA256",
          "kdf should be PBKDF2-HMAC-SHA256");
  Require(report.key_bits == 256, "key_bits should be 256");
  Require(!report.data_dir_exists,
          "non-existent dir data_dir_exists should be false");
  Require(!report.profiles_db_present,
          "non-existent dir profiles_db_present should be false");
  Require(!report.audit_log_present,
          "non-existent dir audit_log_present should be false");
  Require(report.encrypted_file_count == 0,
          "non-existent dir encrypted_file_count should be 0");
  Require(report.total_vault_bytes == 0,
          "non-existent dir total_vault_bytes should be 0");

  Require(
      prismd::VaultStatusToJson(report) ==
          R"({"status":"uninitialized","cipher":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"data_dir_exists":false,"profiles_db_present":false,"audit_log_present":false,"encrypted_file_count":0,"total_vault_bytes":0})",
      "uninitialized VaultStatusToJson should match canonical JSON");
}

void TestVaultStatusEmptyExistingDir() {
  ScopedTempDir temp_dir("vault_empty_dir");
  const std::filesystem::path empty_dir = temp_dir.path / "empty_vault";
  std::filesystem::create_directories(empty_dir);

  const prismd::VaultStatusReport report =
      prismd::InspectVaultStatus(empty_dir);

  Require(report.status == "ready", "empty existing dir status should be ready");
  Require(report.data_dir_exists,
          "empty existing dir data_dir_exists should be true");
  Require(!report.profiles_db_present,
          "empty existing dir profiles_db_present should be false");
  Require(!report.audit_log_present,
          "empty existing dir audit_log_present should be false");
  Require(report.encrypted_file_count == 0,
          "empty existing dir encrypted_file_count should be 0");
  Require(report.total_vault_bytes == 0,
          "empty existing dir total_vault_bytes should be 0");
}

void TestVaultStatusPopulatedDir() {
  ScopedTempDir temp_dir("vault_populated");
  const std::filesystem::path vault_dir = temp_dir.path / "vault";
  std::filesystem::create_directories(vault_dir);

  const std::string profiles_payload = "ENCRYPTED_PROFILES_DB_PAYLOAD_001";
  const std::string audit_payload = "ENCRYPTED_AUDIT_LEDGER_ENTRY_002";
  const std::string session_payload = "ENCRYPTED_SESSION_BLOB_003";

  WriteFileBytes(vault_dir / "Profiles.db.enc", profiles_payload);
  WriteFileBytes(vault_dir / "ledger" / "Audit_Log.enc", audit_payload);
  WriteFileBytes(vault_dir / "sessions" / "blob.enc", session_payload);

  const std::uint64_t expected_bytes =
      static_cast<std::uint64_t>(profiles_payload.size() +
                                 audit_payload.size() +
                                 session_payload.size());

  const prismd::VaultStatusReport report =
      prismd::InspectVaultStatus(vault_dir);

  Require(report.status == "ready", "populated dir status should be ready");
  Require(report.cipher == "AES-256-GCM", "cipher should be AES-256-GCM");
  Require(report.kdf == "PBKDF2-HMAC-SHA256",
          "kdf should be PBKDF2-HMAC-SHA256");
  Require(report.key_bits == 256, "key_bits should be 256");
  Require(report.data_dir_exists,
          "populated dir data_dir_exists should be true");
  Require(report.profiles_db_present,
          "populated dir profiles_db_present should be true");
  Require(report.audit_log_present,
          "populated dir audit_log_present should be true");
  Require(report.encrypted_file_count >= 1,
          "populated dir encrypted_file_count should be >= 1");
  Require(report.encrypted_file_count == 3,
          "populated dir encrypted_file_count should match 3 created files");
  Require(report.total_vault_bytes > 0,
          "populated dir total_vault_bytes should be > 0");
  Require(report.total_vault_bytes == expected_bytes,
          "populated dir total_vault_bytes should equal total written bytes");

  const std::string expected_json =
      "{\"status\":\"ready\","
      "\"cipher\":\"AES-256-GCM\","
      "\"kdf\":\"PBKDF2-HMAC-SHA256\","
      "\"key_bits\":256,"
      "\"data_dir_exists\":true,"
      "\"profiles_db_present\":true,"
      "\"audit_log_present\":true,"
      "\"encrypted_file_count\":3,"
      "\"total_vault_bytes\":" +
      std::to_string(expected_bytes) + "}";

  Require(prismd::VaultStatusToJson(report) == expected_json,
          "populated VaultStatusToJson should match canonical JSON");
}

void TestVaultStatusToJsonEscaping() {
  prismd::VaultStatusReport custom{};
  custom.status = "ready\"\\\b\f\n\r\t";
  custom.status.push_back('\x07');
  custom.cipher = "AES-\"256\"";
  custom.kdf = "PBKDF2\\SHA256";
  custom.key_bits = 256;
  custom.data_dir_exists = true;
  custom.profiles_db_present = false;
  custom.audit_log_present = true;
  custom.encrypted_file_count = 2;
  custom.total_vault_bytes = 512;

  Require(
      prismd::VaultStatusToJson(custom) ==
          R"({"status":"ready\"\\\b\f\n\r\t\u0007","cipher":"AES-\"256\"","kdf":"PBKDF2\\SHA256","key_bits":256,"data_dir_exists":true,"profiles_db_present":false,"audit_log_present":true,"encrypted_file_count":2,"total_vault_bytes":512})",
      "VaultStatusToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestSnapshotSummaryEmptyStore();
  TestSnapshotSummaryPopulatedAndDeletedExclusion();
  TestSnapshotSummaryToJsonEscaping();

  TestVaultStatusNonExistentDir();
  TestVaultStatusEmptyExistingDir();
  TestVaultStatusPopulatedDir();
  TestVaultStatusToJsonEscaping();

  std::cout
      << R"({"suite":"prismd_snapshots_summary_and_vault_status","status":"PASS"})"
      << "\n";
  return 0;
}
