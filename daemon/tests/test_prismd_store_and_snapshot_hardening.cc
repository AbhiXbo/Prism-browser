// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Tests for ProfileStore and SnapshotStore ID Hardening

#include "profile_snapshot.h"
#include "profile_store.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_store_snapshot_hardening_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

std::vector<std::string> CommonUnsafeIds() {
  return {
      "",
      ".",
      "..",
      "../etc",
      "..\\etc",
      "prof..01",
      "a/b",
      "a\\b",
      "/etc/passwd",
      "prof\r\n01",
      "prof\r01",
      "prof\n01",
      "prof\t01",
      std::string("prof\x1f" "01", 7),
      std::string("prof\x7f" "01", 7),
      std::string("prof\0" "01", 7),
      std::string("\0", 1),
  };
}

void TestIsSafeProfileId() {
  // Valid IDs.
  PRISM_REQUIRE(prismd::IsSafeProfileId("prof-01"));
  PRISM_REQUIRE(prismd::IsSafeProfileId("user_alpha"));
  PRISM_REQUIRE(prismd::IsSafeProfileId("prof-0123456789ab"));
  PRISM_REQUIRE(prismd::IsSafeProfileId("profile.v1"));
  PRISM_REQUIRE(prismd::IsSafeProfileId("A1-b_2"));

  // Explicitly required unsafe cases.
  PRISM_REQUIRE(!prismd::IsSafeProfileId(""));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("."));
  PRISM_REQUIRE(!prismd::IsSafeProfileId(".."));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("../etc"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("a/b"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("a\\b"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("prof-01\r\n"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("prof\r\n01"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId(std::string("prof\0id", 7)));

  for (const auto& bad : CommonUnsafeIds()) {
    PRISM_REQUIRE(!prismd::IsSafeProfileId(bad));
  }
}

void TestProfileStoreHardening() {
  ScopedTempDir dir("profile_store");
  prismd::ProfileStore store(dir.path);

  const prismd::ProfileRecord created =
      store.CreateProfile("Alpha Profile", "windows-11-rtx3060", "chromium");
  PRISM_REQUIRE(prismd::IsSafeProfileId(created.id));

  const auto fetched = store.GetProfile(created.id);
  PRISM_REQUIRE(fetched.has_value());
  PRISM_REQUIRE(fetched->id == created.id);
  PRISM_REQUIRE(fetched->name == "Alpha Profile");

  // Unsafe IDs must be safely rejected on lookup and delete without affecting
  // existing profiles.
  for (const auto& bad : CommonUnsafeIds()) {
    PRISM_REQUIRE(!store.GetProfile(bad).has_value());
    PRISM_REQUIRE(!store.DeleteProfile(bad));
  }

  // Existing profile remains intact.
  const auto still_present = store.GetProfile(created.id);
  PRISM_REQUIRE(still_present.has_value());
  PRISM_REQUIRE(still_present->id == created.id);
  PRISM_REQUIRE(store.ListProfiles().size() == 1);

  // Inject an unsafe ID line directly into the WAL file and verify reload skips
  // it while retaining valid profiles.
  const std::filesystem::path wal_path = dir.path / "profiles.wal.tsv";
  {
    std::ofstream out(wal_path, std::ios::out | std::ios::app | std::ios::binary);
    PRISM_REQUIRE(out.is_open());
    out << "../evil\tEvil\tanchor\tchromium\t2026-12-08T00:00:00Z\t0\n";
    out << "a/b\tSlash\tanchor\tchromium\t2026-12-08T00:00:00Z\t0\n";
    PRISM_REQUIRE(out.good());
  }

  prismd::ProfileStore reloaded(dir.path);
  const auto listed = reloaded.ListProfiles();
  PRISM_REQUIRE(listed.size() == 1);
  PRISM_REQUIRE(listed[0].id == created.id);
  PRISM_REQUIRE(!reloaded.GetProfile("../evil").has_value());
  PRISM_REQUIRE(!reloaded.GetProfile("a/b").has_value());
  PRISM_REQUIRE(!reloaded.DeleteProfile("../evil"));
  PRISM_REQUIRE(!reloaded.DeleteProfile("a/b"));

  // Valid deletion still works and is idempotent.
  PRISM_REQUIRE(reloaded.DeleteProfile(created.id));
  PRISM_REQUIRE(!reloaded.GetProfile(created.id).has_value());
  PRISM_REQUIRE(!reloaded.DeleteProfile(created.id));
  PRISM_REQUIRE(reloaded.ListProfiles().empty());
}

void TestIsSafeSnapshotId() {
  // Valid snapshot IDs.
  PRISM_REQUIRE(prismd::IsSafeSnapshotId("snap-0123456789abcdef"));
  PRISM_REQUIRE(prismd::IsSafeSnapshotId("snap_01"));
  PRISM_REQUIRE(prismd::IsSafeSnapshotId("snap.v1"));
  PRISM_REQUIRE(prismd::IsSafeSnapshotId("prof-01"));
  PRISM_REQUIRE(prismd::IsSafeSnapshotId("user_alpha"));

  // Traversal, separator, and control-char IDs.
  for (const auto& bad : CommonUnsafeIds()) {
    PRISM_REQUIRE(!prismd::IsSafeSnapshotId(bad));
  }

  // Characters outside [A-Za-z0-9-_.] are also rejected by IsSafeSnapshotId.
  const std::vector<std::string> disallowed_chars = {
      "snap 01",
      "snap:01",
      "snap;01",
      "snap$01",
      "snap*01",
      "snap?01",
      "snap\"01",
      "snap'01",
  };
  for (const auto& bad : disallowed_chars) {
    PRISM_REQUIRE(!prismd::IsSafeSnapshotId(bad));
  }
}

void TestSnapshotStoreHardening() {
  ScopedTempDir dir("snapshot_store");
  prismd::SnapshotStore snapshots(dir.path);

  prismd::ProfileRecord valid_profile;
  valid_profile.id = "prof-01";
  valid_profile.name = "Hardening Test Profile";
  valid_profile.anchor_id = "windows-11-rtx3060";
  valid_profile.engine_flavor = "chromium";
  valid_profile.created_at = "2026-12-08T00:00:00Z";
  valid_profile.deleted = false;

  const auto created_snap = snapshots.CreateSnapshot(valid_profile, "baseline");
  PRISM_REQUIRE(created_snap.has_value());
  PRISM_REQUIRE(prismd::IsSafeSnapshotId(created_snap->snapshot_id));
  PRISM_REQUIRE(created_snap->profile_id == valid_profile.id);
  PRISM_REQUIRE(
      snapshots.VerifySnapshot(valid_profile.id, created_snap->snapshot_id));

  const auto valid_list = snapshots.ListSnapshots(valid_profile.id);
  PRISM_REQUIRE(valid_list.size() == 1);
  PRISM_REQUIRE(valid_list[0].snapshot_id == created_snap->snapshot_id);

  // Build full list of unsafe IDs including non-allowlisted chars.
  std::vector<std::string> unsafe_ids = CommonUnsafeIds();
  unsafe_ids.push_back("snap 01");
  unsafe_ids.push_back("snap:01");
  unsafe_ids.push_back("snap;01");

  // Unsafe profile IDs must be rejected on CreateSnapshot, ListSnapshots, and
  // VerifySnapshot.
  for (const auto& bad : unsafe_ids) {
    prismd::ProfileRecord bad_profile = valid_profile;
    bad_profile.id = bad;
    PRISM_REQUIRE(!snapshots.CreateSnapshot(bad_profile, "bad-label").has_value());
    PRISM_REQUIRE(snapshots.ListSnapshots(bad).empty());
    PRISM_REQUIRE(!snapshots.VerifySnapshot(bad, created_snap->snapshot_id));
    PRISM_REQUIRE(!snapshots.VerifySnapshot(valid_profile.id, bad));
    PRISM_REQUIRE(!snapshots.VerifySnapshot(bad, bad));
  }

  // Symlink inside snapshot directory must not be listed or verified.
  const std::filesystem::path outside_file = dir.path / "outside.json";
  {
    std::ofstream out(outside_file, std::ios::out | std::ios::binary);
    PRISM_REQUIRE(out.is_open());
    out << "{}";
    PRISM_REQUIRE(out.good());
  }
  const std::filesystem::path symlink_snap =
      dir.path / "snapshots" / valid_profile.id / "snap-symlink.json";
  std::error_code sym_ec;
  std::filesystem::create_symlink(outside_file, symlink_snap, sym_ec);
  if (!sym_ec) {
    PRISM_REQUIRE(!snapshots.VerifySnapshot(valid_profile.id, "snap-symlink"));
    const auto after_sym_list = snapshots.ListSnapshots(valid_profile.id);
    PRISM_REQUIRE(after_sym_list.size() == 1);
    PRISM_REQUIRE(after_sym_list[0].snapshot_id == created_snap->snapshot_id);
  }

  // Original valid snapshot still verifies cleanly.
  PRISM_REQUIRE(
      snapshots.VerifySnapshot(valid_profile.id, created_snap->snapshot_id));
}

}  // namespace

int main() {
  TestIsSafeProfileId();
  TestProfileStoreHardening();
  TestIsSafeSnapshotId();
  TestSnapshotStoreHardening();

  std::cout << "{\"suite\":\"prismd_store_and_snapshot_hardening\","
               "\"status\":\"PASS\"}\n";
  return 0;
}
