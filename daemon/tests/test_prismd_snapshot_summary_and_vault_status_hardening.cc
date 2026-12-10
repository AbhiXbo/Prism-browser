// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Snapshot Summary and
// Cryptographic Vault Status Inspector

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "snapshot_summary.h"
#include "vault_status.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

void RequireNoRawControlChars(const std::string& json, const char* context) {
  for (const char ch : json) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      std::cerr << "FAIL: raw control char 0x" << std::hex
                << static_cast<unsigned int>(uch) << std::dec << " in "
                << context << "\n";
      std::exit(1);
    }
  }
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    static std::size_t counter = 0;
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_snap_summary_vault_harden_" + suffix + "_" +
            std::to_string(now) + "_" + std::to_string(++counter));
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

void WriteRawSnapshotJson(const std::filesystem::path& snapshots_data_dir,
                          const std::string& profile_id,
                          const std::string& snapshot_id,
                          const std::string& created_at,
                          const std::string& label = "manual") {
  std::ostringstream os;
  os << "{\n"
     << "  \"snapshot_id\": \"" << snapshot_id << "\",\n"
     << "  \"profile_id\": \"" << profile_id << "\",\n"
     << "  \"label\": \"" << label << "\",\n"
     << "  \"created_at\": \"" << created_at << "\",\n"
     << "  \"profile\": {\n"
     << "    \"id\": \"" << profile_id << "\",\n"
     << "    \"name\": \"Profile-" << profile_id << "\",\n"
     << "    \"anchor_id\": \"anc-win-01\",\n"
     << "    \"engine_flavor\": \"chromium\",\n"
     << "    \"created_at\": \"2026-01-01T00:00:00Z\",\n"
     << "    \"deleted\": false\n"
     << "  },\n"
     << "  \"sha256\": "
        "\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"\n"
     << "}\n";

  const std::filesystem::path target = snapshots_data_dir / "snapshots" /
                                       profile_id / (snapshot_id + ".json");
  WriteFileBytes(target, os.str());
}

void VerifySnapshotSummaryInvariants(
    const prismd::FleetSnapshotSummary& summary) {
  Require(summary.profiles_with_snapshots +
                  summary.profiles_without_snapshots ==
              summary.total_active_profiles,
          "profiles_with + profiles_without must equal total_active_profiles");
  Require(summary.by_profile.size() == summary.total_active_profiles,
          "by_profile size must equal total_active_profiles");

  std::size_t sum_snaps = 0;
  std::size_t max_snaps = 0;
  std::size_t with_snaps = 0;
  for (const auto& [id, count] : summary.by_profile) {
    (void)id;
    sum_snaps += count;
    if (count > max_snaps) {
      max_snaps = count;
    }
    if (count > 0) {
      ++with_snaps;
    }
  }

  Require(sum_snaps == summary.total_snapshots,
          "sum of by_profile counts must equal total_snapshots");
  Require(max_snaps == summary.max_snapshots_per_profile,
          "max of by_profile counts must equal max_snapshots_per_profile");
  Require(with_snaps == summary.profiles_with_snapshots,
          "count of non-zero by_profile entries must equal "
          "profiles_with_snapshots");

  if (summary.total_snapshots == 0) {
    Require(summary.oldest_snapshot_at.empty() &&
                summary.newest_snapshot_at.empty(),
            "zero total_snapshots must have empty oldest/newest timestamps");
  }
  if (!summary.oldest_snapshot_at.empty() ||
      !summary.newest_snapshot_at.empty()) {
    Require(!summary.oldest_snapshot_at.empty() &&
                !summary.newest_snapshot_at.empty(),
            "oldest_snapshot_at and newest_snapshot_at must both be set when "
            "any timestamp is present");
    Require(summary.oldest_snapshot_at <= summary.newest_snapshot_at,
            "oldest_snapshot_at must be <= newest_snapshot_at");
  }
}

void TestEmptyStores() {
  // 1. Completely empty ProfileStore and SnapshotStore
  {
    ScopedTempDir temp_dir("empty_snap");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

    const prismd::FleetSnapshotSummary summary =
        prismd::SummarizeFleetSnapshots(store, snapshots);
    VerifySnapshotSummaryInvariants(summary);

    Require(summary.total_active_profiles == 0,
            "empty store total_active_profiles must be 0");
    Require(summary.total_snapshots == 0,
            "empty store total_snapshots must be 0");
    Require(summary.by_profile.empty(), "empty store by_profile must be empty");

    const std::string json = prismd::SnapshotSummaryToJson(summary);
    RequireNoRawControlChars(json, "SnapshotSummaryToJson(empty)");
    Require(
        json ==
            R"({"total_active_profiles":0,"profiles_with_snapshots":0,"profiles_without_snapshots":0,"total_snapshots":0,"max_snapshots_per_profile":0,"oldest_snapshot_at":"","newest_snapshot_at":"","by_profile":{}})",
        "empty SnapshotSummaryToJson must match canonical JSON");
  }

  // 2. Store where all profiles are soft-deleted (including ones with snapshots)
  {
    ScopedTempDir temp_dir("all_deleted");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

    const prismd::ProfileRecord p1 =
        store.CreateProfile("Del-1", "anc-win-01", "chromium");
    const prismd::ProfileRecord p2 =
        store.CreateProfile("Del-2", "anc-mac-01", "gecko");
    Require(snapshots.CreateSnapshot(p1, "snap-del-1").has_value(),
            "snapshot before delete should succeed");
    Require(snapshots.CreateSnapshot(p2, "snap-del-2").has_value(),
            "second snapshot before delete should succeed");
    Require(store.DeleteProfile(p1.id), "delete p1 should succeed");
    Require(store.DeleteProfile(p2.id), "delete p2 should succeed");

    const prismd::FleetSnapshotSummary summary =
        prismd::SummarizeFleetSnapshots(store, snapshots);
    VerifySnapshotSummaryInvariants(summary);
    Require(summary.total_active_profiles == 0,
            "all-deleted store must report 0 active profiles");
    Require(summary.total_snapshots == 0,
            "all-deleted store must report 0 snapshots");
    Require(summary.oldest_snapshot_at.empty() &&
                summary.newest_snapshot_at.empty(),
            "all-deleted store must report empty timestamps");
    Require(
        prismd::SnapshotSummaryToJson(summary) ==
            R"({"total_active_profiles":0,"profiles_with_snapshots":0,"profiles_without_snapshots":0,"total_snapshots":0,"max_snapshots_per_profile":0,"oldest_snapshot_at":"","newest_snapshot_at":"","by_profile":{}})",
        "all-deleted SnapshotSummaryToJson must match empty canonical JSON");
  }

  // 3. VaultStatus on non-existent, empty, and control-byte paths
  {
    ScopedTempDir temp_dir("vault_missing");
    const std::filesystem::path missing = temp_dir.path / "does_not_exist";
    const prismd::VaultStatusReport report =
        prismd::InspectVaultStatus(missing);

    Require(report.status == "uninitialized",
            "missing vault status must be uninitialized");
    Require(report.cipher == "AES-256-GCM", "default cipher must be AES-256-GCM");
    Require(report.kdf == "PBKDF2-HMAC-SHA256",
            "default kdf must be PBKDF2-HMAC-SHA256");
    Require(report.key_bits == 256, "default key_bits must be 256");
    Require(!report.data_dir_exists, "missing vault data_dir_exists == false");
    Require(!report.profiles_db_present,
            "missing vault profiles_db_present == false");
    Require(!report.audit_log_present,
            "missing vault audit_log_present == false");
    Require(report.encrypted_file_count == 0,
            "missing vault encrypted_file_count == 0");
    Require(report.total_vault_bytes == 0,
            "missing vault total_vault_bytes == 0");

    const std::string json = prismd::VaultStatusToJson(report);
    RequireNoRawControlChars(json, "VaultStatusToJson(missing)");
    Require(
        json ==
            R"({"status":"uninitialized","cipher":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"data_dir_exists":false,"profiles_db_present":false,"audit_log_present":false,"encrypted_file_count":0,"total_vault_bytes":0})",
        "missing vault JSON must match canonical JSON");

    const prismd::VaultStatusReport empty_path_report =
        prismd::InspectVaultStatus(std::filesystem::path{});
    Require(empty_path_report.status == "uninitialized" &&
                !empty_path_report.data_dir_exists,
            "empty path must report uninitialized");

    const prismd::VaultStatusReport ctrl_path_report =
        prismd::InspectVaultStatus(
            std::filesystem::path(temp_dir.path.string() + "\n/evil"));
    Require(ctrl_path_report.status == "uninitialized" &&
                !ctrl_path_report.data_dir_exists,
            "path with control byte must report uninitialized");
  }

  // 4. VaultStatus on empty existing directory & directory with empty subdirs
  {
    ScopedTempDir temp_dir("vault_empty_subdirs");
    const std::filesystem::path vault_dir = temp_dir.path / "vault";
    std::filesystem::create_directories(vault_dir / "profiles" / "nested");
    std::filesystem::create_directories(vault_dir / "audit" / "deep");

    const prismd::VaultStatusReport report =
        prismd::InspectVaultStatus(vault_dir);
    Require(report.status == "ready",
            "existing empty vault status must be ready");
    Require(report.data_dir_exists, "existing vault data_dir_exists == true");
    Require(!report.profiles_db_present,
            "empty profiles subdir alone must not set profiles_db_present");
    Require(!report.audit_log_present,
            "empty audit subdir alone must not set audit_log_present");
    Require(report.encrypted_file_count == 0,
            "subdirs must not be counted as regular files");
    Require(report.total_vault_bytes == 0,
            "subdirs must not contribute vault bytes");

    const std::string json = prismd::VaultStatusToJson(report);
    RequireNoRawControlChars(json, "VaultStatusToJson(empty_subdirs)");
    Require(
        json ==
            R"({"status":"ready","cipher":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"data_dir_exists":true,"profiles_db_present":false,"audit_log_present":false,"encrypted_file_count":0,"total_vault_bytes":0})",
        "empty existing vault JSON must match canonical JSON");
  }

  // 5. VaultStatus when data_dir path is a regular file (not a directory)
  {
    ScopedTempDir temp_dir("vault_regular_file");
    const std::filesystem::path regular_file = temp_dir.path / "profiles.enc";
    WriteFileBytes(regular_file, "NOT_A_DIRECTORY_PAYLOAD");

    const prismd::VaultStatusReport report =
        prismd::InspectVaultStatus(regular_file);
    Require(report.status == "uninitialized",
            "regular file path must report uninitialized");
    Require(!report.data_dir_exists,
            "regular file path must report data_dir_exists == false");
    Require(!report.profiles_db_present,
            "non-directory path must not scan as profiles_db_present");
    Require(!report.audit_log_present,
            "non-directory path must not scan as audit_log_present");
    Require(report.encrypted_file_count == 0,
            "non-directory path must report 0 encrypted files");
    Require(report.total_vault_bytes == 0,
            "non-directory path must report 0 vault bytes");
  }
}

void TestPopulatedSnapshotsAndVaults() {
  // 1. Live ProfileStore + SnapshotStore with active, empty, and deleted profiles
  {
    ScopedTempDir temp_dir("pop_live");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

    const prismd::ProfileRecord p1 =
        store.CreateProfile("Ops-1", "anc-win-01", "chromium");
    const prismd::ProfileRecord p2 =
        store.CreateProfile("Ops-2", "anc-mac-01", "gecko");
    const prismd::ProfileRecord p3 =
        store.CreateProfile("Ops-3-NoSnaps", "anc-lin-01", "chromium");
    const prismd::ProfileRecord p_del =
        store.CreateProfile("Ops-Deleted", "anc-win-02", "chromium");

    Require(snapshots.CreateSnapshot(p1, "p1-a").has_value(), "p1 snap 1");
    Require(snapshots.CreateSnapshot(p1, "p1-b").has_value(), "p1 snap 2");
    Require(snapshots.CreateSnapshot(p1, "p1-c").has_value(), "p1 snap 3");
    Require(snapshots.CreateSnapshot(p2, "p2-a").has_value(), "p2 snap 1");

    // Deleted profile gets 4 snapshots (more than any active profile) to prove
    // it does not affect max_snapshots_per_profile or total_snapshots.
    Require(snapshots.CreateSnapshot(p_del, "d-1").has_value(), "del snap 1");
    Require(snapshots.CreateSnapshot(p_del, "d-2").has_value(), "del snap 2");
    Require(snapshots.CreateSnapshot(p_del, "d-3").has_value(), "del snap 3");
    Require(snapshots.CreateSnapshot(p_del, "d-4").has_value(), "del snap 4");
    Require(store.DeleteProfile(p_del.id), "delete p_del should succeed");

    // Orphan snapshot directory for a non-existent profile ID must be ignored.
    WriteRawSnapshotJson(temp_dir.path / "snapshots", "prof-orphan-999",
                         "snap-orphan-1", "2020-01-01T00:00:00Z");

    const prismd::FleetSnapshotSummary summary =
        prismd::SummarizeFleetSnapshots(store, snapshots);
    VerifySnapshotSummaryInvariants(summary);

    Require(summary.total_active_profiles == 3,
            "total_active_profiles should be 3");
    Require(summary.profiles_with_snapshots == 2,
            "profiles_with_snapshots should be 2");
    Require(summary.profiles_without_snapshots == 1,
            "profiles_without_snapshots should be 1");
    Require(summary.total_snapshots == 4,
            "total_snapshots should be 4 (excluding deleted and orphan)");
    Require(summary.max_snapshots_per_profile == 3,
            "max_snapshots_per_profile should be 3 (not 4 from deleted)");
    Require(summary.by_profile.at(p1.id) == 3, "p1 snapshot count == 3");
    Require(summary.by_profile.at(p2.id) == 1, "p2 snapshot count == 1");
    Require(summary.by_profile.at(p3.id) == 0, "p3 snapshot count == 0");
    Require(summary.by_profile.count(p_del.id) == 0,
            "deleted profile must be excluded from by_profile");
    Require(summary.by_profile.count("prof-orphan-999") == 0,
            "orphan profile must be excluded from by_profile");
    Require(summary.oldest_snapshot_at != "2020-01-01T00:00:00Z",
            "orphan snapshot timestamp must not leak into oldest_snapshot_at");

    const std::string json = prismd::SnapshotSummaryToJson(summary);
    RequireNoRawControlChars(json, "SnapshotSummaryToJson(live)");
    Require(json.find(p_del.id) == std::string::npos,
            "deleted profile ID must not appear in JSON");
    Require(json.find("prof-orphan-999") == std::string::npos,
            "orphan profile ID must not appear in JSON");
  }

  // 2. Controlled timestamps, empty created_at skipping, and malformed files
  {
    ScopedTempDir temp_dir("pop_timestamps");
    const std::filesystem::path prof_dir = temp_dir.path / "profiles";
    const std::filesystem::path snap_dir = temp_dir.path / "snapshots";

    WriteFileBytes(
        prof_dir / "profiles.wal.tsv",
        "prof-alpha\tAlpha\tanc-1\tchromium\t2026-01-01T00:00:00Z\t0\n"
        "prof-beta\tBeta\tanc-2\tgecko\t2026-01-01T00:00:00Z\t0\n"
        "prof-gamma\tGamma\tanc-3\tchromium\t2026-01-01T00:00:00Z\t0\n"
        "prof-deleted\tDeleted\tanc-4\tchromium\t2026-01-01T00:00:00Z\t1\n");

    // Active snapshots with controlled timestamps + one empty created_at
    WriteRawSnapshotJson(snap_dir, "prof-alpha", "snap-mid",
                         "2026-06-15T12:30:00Z");
    WriteRawSnapshotJson(snap_dir, "prof-alpha", "snap-empty-ts", "");
    WriteRawSnapshotJson(snap_dir, "prof-beta", "snap-oldest",
                         "2025-02-03T04:05:06Z");
    WriteRawSnapshotJson(snap_dir, "prof-beta", "snap-newest",
                         "2026-12-31T23:59:59Z");

    // Deleted profile with even older/newer timestamps (must be ignored)
    WriteRawSnapshotJson(snap_dir, "prof-deleted", "snap-del-old",
                         "2019-01-01T00:00:00Z");
    WriteRawSnapshotJson(snap_dir, "prof-deleted", "snap-del-new",
                         "2099-12-31T23:59:59Z");

    // Corrupted JSON and non-JSON files under prof-gamma (must be ignored)
    WriteFileBytes(snap_dir / "snapshots" / "prof-gamma" / "snap-bad.json",
                   "{not valid json");
    WriteFileBytes(snap_dir / "snapshots" / "prof-gamma" / "notes.txt",
                   "ignore me");

    prismd::ProfileStore store(prof_dir);
    prismd::SnapshotStore snapshots(snap_dir);

    const prismd::FleetSnapshotSummary summary =
        prismd::SummarizeFleetSnapshots(store, snapshots);
    VerifySnapshotSummaryInvariants(summary);

    Require(summary.total_active_profiles == 3, "active profiles == 3");
    Require(summary.profiles_with_snapshots == 2, "with snapshots == 2");
    Require(summary.profiles_without_snapshots == 1, "without snapshots == 1");
    Require(summary.total_snapshots == 4, "total valid snapshots == 4");
    Require(summary.max_snapshots_per_profile == 2,
            "max_snapshots_per_profile == 2");
    Require(summary.oldest_snapshot_at == "2025-02-03T04:05:06Z",
            "oldest_snapshot_at must match earliest non-empty active snapshot");
    Require(summary.newest_snapshot_at == "2026-12-31T23:59:59Z",
            "newest_snapshot_at must match latest active snapshot");

    const std::string json = prismd::SnapshotSummaryToJson(summary);
    Require(
        json ==
            R"({"total_active_profiles":3,"profiles_with_snapshots":2,"profiles_without_snapshots":1,"total_snapshots":4,"max_snapshots_per_profile":2,"oldest_snapshot_at":"2025-02-03T04:05:06Z","newest_snapshot_at":"2026-12-31T23:59:59Z","by_profile":{"prof-alpha":2,"prof-beta":2,"prof-gamma":0}})",
        "controlled SnapshotSummaryToJson must match exact canonical JSON");
  }

  // 3. Only empty created_at timestamps across active snapshots
  {
    ScopedTempDir temp_dir("pop_only_empty_ts");
    const std::filesystem::path prof_dir = temp_dir.path / "profiles";
    const std::filesystem::path snap_dir = temp_dir.path / "snapshots";

    WriteFileBytes(
        prof_dir / "profiles.wal.tsv",
        "prof-notime\tNoTime\tanc-1\tchromium\t2026-01-01T00:00:00Z\t0\n");
    WriteRawSnapshotJson(snap_dir, "prof-notime", "snap-no-ts-1", "");

    prismd::ProfileStore store(prof_dir);
    prismd::SnapshotStore snapshots(snap_dir);

    const prismd::FleetSnapshotSummary summary =
        prismd::SummarizeFleetSnapshots(store, snapshots);
    VerifySnapshotSummaryInvariants(summary);
    Require(summary.total_active_profiles == 1, "1 active profile");
    Require(summary.profiles_with_snapshots == 1, "1 profile with snapshot");
    Require(summary.total_snapshots == 1, "1 total snapshot");
    Require(summary.oldest_snapshot_at.empty() &&
                summary.newest_snapshot_at.empty(),
            "snapshots with empty created_at must leave oldest/newest empty");
  }

  // 4. VaultStatus filename-only detection, case-insensitivity, zero-byte files,
  //    and symlink skipping
  {
    ScopedTempDir temp_dir("vault_filename_matching");
    const std::filesystem::path vault_dir = temp_dir.path / "vault";
    const std::filesystem::path outside_target =
        temp_dir.path / "outside_profile_audit.enc";
    WriteFileBytes(outside_target, "EXTERNAL_TARGET_MUST_NOT_BE_COUNTED");

    // Parent directories named "profiles" and "audit" with unrelated filenames
    // must NOT trigger profiles_db_present or audit_log_present.
    const std::string blob_a = "SESSION_DATA_A";
    const std::string blob_b = "CACHE_DATA_B_1234";
    WriteFileBytes(vault_dir / "profiles" / "session_01.enc", blob_a);
    WriteFileBytes(vault_dir / "audit" / "cache_02.enc", blob_b);
    WriteFileBytes(vault_dir / "empty_zero_bytes.enc", "");

    // Symlink named with both "profile" and "audit" must be skipped.
    std::error_code sym_ec;
    std::filesystem::create_symlink(
        outside_target, vault_dir / "profiles_audit_symlink.enc", sym_ec);
    Require(!sym_ec, "creating test symlink should succeed");

    const std::uint64_t base_bytes =
        static_cast<std::uint64_t>(blob_a.size() + blob_b.size());
    const prismd::VaultStatusReport r1 = prismd::InspectVaultStatus(vault_dir);
    Require(r1.status == "ready" && r1.data_dir_exists, "vault ready");
    Require(!r1.profiles_db_present,
            "directory name 'profiles' and symlinks must not set "
            "profiles_db_present");
    Require(!r1.audit_log_present,
            "directory name 'audit' and symlinks must not set "
            "audit_log_present");
    Require(r1.encrypted_file_count == 3,
            "zero-byte regular file must be counted and symlink skipped");
    Require(r1.total_vault_bytes == base_bytes,
            "total_vault_bytes must equal exact sum of regular file sizes");

    // Add uppercase PROFILE filename only
    const std::string prof_blob = "PROFILE_VAULT_CONTENT";
    WriteFileBytes(vault_dir / "deep" / "sub" / "MyPrOfIlE_DB.enc", prof_blob);
    const prismd::VaultStatusReport r2 = prismd::InspectVaultStatus(vault_dir);
    Require(r2.profiles_db_present && !r2.audit_log_present,
            "case-insensitive 'profile' filename sets profiles_db_present only");
    Require(r2.encrypted_file_count == 4, "file count == 4");
    Require(r2.total_vault_bytes ==
                base_bytes + static_cast<std::uint64_t>(prof_blob.size()),
            "byte count updated accurately");

    // Add mixed-case AUDIT filename
    const std::string audit_blob = "AUDIT_LEDGER_BYTES";
    WriteFileBytes(vault_dir / "logs" / "AuDiT_Chain.enc", audit_blob);
    const prismd::VaultStatusReport r3 = prismd::InspectVaultStatus(vault_dir);
    Require(r3.profiles_db_present && r3.audit_log_present,
            "case-insensitive 'audit' filename sets audit_log_present");
    Require(r3.encrypted_file_count == 5, "file count == 5");
    Require(r3.total_vault_bytes ==
                base_bytes + static_cast<std::uint64_t>(prof_blob.size() +
                                                        audit_blob.size()),
            "byte count includes all 5 files");
  }

  // 5. Single file matching both "profile" and "audit" substrings
  {
    ScopedTempDir temp_dir("vault_combined_name");
    const std::filesystem::path vault_dir = temp_dir.path / "vault";
    const std::string payload = "COMBINED_PROFILE_AND_AUDIT_RECORD";
    WriteFileBytes(vault_dir / "PROFILE_AUDIT_SNAPSHOT.enc", payload);

    const prismd::VaultStatusReport report =
        prismd::InspectVaultStatus(vault_dir);
    Require(report.status == "ready" && report.data_dir_exists,
            "combined vault must be ready");
    Require(report.profiles_db_present && report.audit_log_present,
            "single filename containing both 'profile' and 'audit' sets both");
    Require(report.encrypted_file_count == 1, "file count == 1");
    Require(report.total_vault_bytes ==
                static_cast<std::uint64_t>(payload.size()),
            "total_vault_bytes matches single file size");
  }

  // 6. Inspecting a real ProfileStore data directory
  {
    ScopedTempDir temp_dir("vault_real_store");
    const std::filesystem::path store_dir = temp_dir.path / "real_profiles";
    prismd::ProfileStore store(store_dir);
    (void)store.CreateProfile("Real-Vault-Profile", "anc-win-01", "chromium");

    const prismd::VaultStatusReport report =
        prismd::InspectVaultStatus(store_dir);
    Require(report.status == "ready" && report.data_dir_exists,
            "real ProfileStore dir must report ready");
    Require(report.profiles_db_present,
            "real ProfileStore dir must report profiles_db_present == true");
    Require(report.encrypted_file_count >= 1,
            "real ProfileStore dir must contain at least 1 file");
    Require(report.total_vault_bytes > 0,
            "real ProfileStore dir must have > 0 vault bytes");
  }
}

void TestJsonEscaping() {
  std::string all_controls;
  all_controls.reserve(33);
  for (unsigned int c = 0; c < 0x20U; ++c) {
    all_controls.push_back(static_cast<char>(c));
  }
  all_controls.push_back(static_cast<char>(0x7FU));

  const std::string expected_controls =
      R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r\u000e\u000f)"
      R"(\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f\u007f)";

  // 1. SnapshotSummaryToJson exhaustive control sweep (0x00..0x1f + 0x7f),
  //    quotes, backslashes, and UTF-8
  {
    prismd::FleetSnapshotSummary custom{};
    custom.total_active_profiles = 2;
    custom.profiles_with_snapshots = 2;
    custom.profiles_without_snapshots = 0;
    custom.total_snapshots = 5;
    custom.max_snapshots_per_profile = 3;
    custom.oldest_snapshot_at = all_controls;
    custom.newest_snapshot_at = R"(2026-12-08"\/<>& café 日本語)";
    custom.by_profile["a-key\"\\\t\n"] = 2;
    custom.by_profile["b-key-café-日本語"] = 3;

    const std::string json = prismd::SnapshotSummaryToJson(custom);
    RequireNoRawControlChars(json, "SnapshotSummaryToJson(all_controls)");

    const std::string expected =
        std::string(
            R"({"total_active_profiles":2,"profiles_with_snapshots":2,"profiles_without_snapshots":0,"total_snapshots":5,"max_snapshots_per_profile":3,"oldest_snapshot_at":")") +
        expected_controls +
        R"(","newest_snapshot_at":"2026-12-08\"\\/<>& café 日本語","by_profile":{"a-key\"\\\t\n":2,"b-key-café-日本語":3}})";

    Require(json == expected,
            "SnapshotSummaryToJson must escape all 0x00..0x1f and 0x7f control "
            "bytes, quotes, and backslashes while preserving UTF-8");
  }

  // 2. VaultStatusToJson exhaustive control sweep (0x00..0x1f + 0x7f),
  //    quotes, backslashes, UTF-8, and large uint64_t formatting
  {
    prismd::VaultStatusReport custom{};
    custom.status = all_controls;
    custom.cipher = R"(AES-256-"GCM"\café)";
    custom.kdf = "PBKDF2\\SHA256\t\r\n日本語";
    custom.key_bits = 256;
    custom.data_dir_exists = true;
    custom.profiles_db_present = false;
    custom.audit_log_present = true;
    custom.encrypted_file_count = 12345;
    custom.total_vault_bytes = 9876543210123ULL;

    const std::string json = prismd::VaultStatusToJson(custom);
    RequireNoRawControlChars(json, "VaultStatusToJson(all_controls)");

    const std::string expected =
        std::string(R"({"status":")") + expected_controls +
        R"(","cipher":"AES-256-\"GCM\"\\café","kdf":"PBKDF2\\SHA256\t\r\n日本語","key_bits":256,"data_dir_exists":true,"profiles_db_present":false,"audit_log_present":true,"encrypted_file_count":12345,"total_vault_bytes":9876543210123})";

    Require(json == expected,
            "VaultStatusToJson must escape all 0x00..0x1f and 0x7f control "
            "bytes, quotes, and backslashes while preserving UTF-8 and numeric "
            "format");
  }
}

void TestDeterminism() {
  // 1. SummarizeFleetSnapshots determinism across repeated calls & reversed
  //    profile insertion order in independent stores
  {
    ScopedTempDir temp_dir("det_snap");
    const std::filesystem::path prof_a = temp_dir.path / "profiles_a";
    const std::filesystem::path snap_a = temp_dir.path / "snapshots_a";
    const std::filesystem::path prof_b = temp_dir.path / "profiles_b";
    const std::filesystem::path snap_b = temp_dir.path / "snapshots_b";

    WriteFileBytes(
        prof_a / "profiles.wal.tsv",
        "prof-001\tP1\tanc-1\tchromium\t2026-01-01T00:00:00Z\t0\n"
        "prof-002\tP2\tanc-2\tgecko\t2026-01-01T00:00:00Z\t0\n"
        "prof-003\tP3\tanc-3\tchromium\t2026-01-01T00:00:00Z\t0\n");
    WriteRawSnapshotJson(snap_a, "prof-001", "snap-1", "2026-03-01T10:00:00Z");
    WriteRawSnapshotJson(snap_a, "prof-001", "snap-2", "2026-03-05T10:00:00Z");
    WriteRawSnapshotJson(snap_a, "prof-003", "snap-3", "2026-03-02T10:00:00Z");

    // Reversed profile & snapshot creation order
    WriteFileBytes(
        prof_b / "profiles.wal.tsv",
        "prof-003\tP3\tanc-3\tchromium\t2026-01-01T00:00:00Z\t0\n"
        "prof-002\tP2\tanc-2\tgecko\t2026-01-01T00:00:00Z\t0\n"
        "prof-001\tP1\tanc-1\tchromium\t2026-01-01T00:00:00Z\t0\n");
    WriteRawSnapshotJson(snap_b, "prof-003", "snap-3", "2026-03-02T10:00:00Z");
    WriteRawSnapshotJson(snap_b, "prof-001", "snap-2", "2026-03-05T10:00:00Z");
    WriteRawSnapshotJson(snap_b, "prof-001", "snap-1", "2026-03-01T10:00:00Z");

    prismd::ProfileStore store_a(prof_a);
    prismd::SnapshotStore snapshots_a(snap_a);
    prismd::ProfileStore store_b(prof_b);
    prismd::SnapshotStore snapshots_b(snap_b);

    const std::string j1 = prismd::SnapshotSummaryToJson(
        prismd::SummarizeFleetSnapshots(store_a, snapshots_a));
    const std::string j2 = prismd::SnapshotSummaryToJson(
        prismd::SummarizeFleetSnapshots(store_a, snapshots_a));
    const std::string j3 = prismd::SnapshotSummaryToJson(
        prismd::SummarizeFleetSnapshots(store_b, snapshots_b));

    Require(j1 == j2,
            "repeated SummarizeFleetSnapshots calls must be byte-identical");
    Require(j1 == j3,
            "SummarizeFleetSnapshots JSON must be invariant to insertion order");
  }

  // 2. InspectVaultStatus determinism across repeated calls & reversed file
  //    creation order in independent vault directories
  {
    ScopedTempDir temp_dir("det_vault");
    const std::filesystem::path vault_a = temp_dir.path / "vault_a";
    const std::filesystem::path vault_b = temp_dir.path / "vault_b";

    const std::vector<std::pair<std::string, std::string>> files = {
        {"profiles.db.enc", "PROFILES_PAYLOAD_11111"},
        {"ledger/audit_chain.enc", "AUDIT_PAYLOAD_22222222"},
        {"sessions/s1.enc", "SESSION_PAYLOAD_333"},
        {"sessions/nested/s2.enc", "SESSION_PAYLOAD_4444444444"},
    };

    for (const auto& [rel, data] : files) {
      WriteFileBytes(vault_a / rel, data);
    }
    for (auto it = files.rbegin(); it != files.rend(); ++it) {
      WriteFileBytes(vault_b / it->first, it->second);
    }

    const std::string v1 =
        prismd::VaultStatusToJson(prismd::InspectVaultStatus(vault_a));
    const std::string v2 =
        prismd::VaultStatusToJson(prismd::InspectVaultStatus(vault_a));
    const std::string v3 =
        prismd::VaultStatusToJson(prismd::InspectVaultStatus(vault_b));

    Require(v1 == v2,
            "repeated InspectVaultStatus calls must be byte-identical");
    Require(v1 == v3,
            "InspectVaultStatus JSON must be invariant to file creation order");
  }
}

}  // namespace

int main() {
  TestEmptyStores();
  TestPopulatedSnapshotsAndVaults();
  TestJsonEscaping();
  TestDeterminism();

  std::cout
      << R"({"suite":"prismd_snapshot_summary_and_vault_status_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
