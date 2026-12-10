// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for SnapshotStore, snapshot_ops, ProxyRelayManager, and relay_summary.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "relay_summary.h"
#include "snapshot_ops.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

struct TempDirGuard {
  std::filesystem::path path;

  explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {}
  ~TempDirGuard() {
    std::error_code ec;
    if (!path.empty()) {
      std::filesystem::remove_all(path, ec);
    }
  }
};

std::filesystem::path MakeTempDir() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      ("prismd_snapshots_relays_test_" + std::to_string(now));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

void TestSnapshotsAndOps() {
  TempDirGuard tmp(MakeTempDir());

  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);

  const prismd::ProfileRecord profile =
      profiles.CreateProfile("Work Profile", "anchor-001", "chromium");
  REQUIRE(!profile.id.empty());

  const std::optional<prismd::SnapshotRecord> snap1 =
      snapshots.CreateSnapshot(profile, "initial-state");
  REQUIRE(snap1.has_value());
  REQUIRE(!snap1->snapshot_id.empty());
  REQUIRE(snap1->profile_id == profile.id);
  REQUIRE(snap1->label == "initial-state");
  REQUIRE(!snap1->sha256.empty());

  const std::optional<prismd::SnapshotRecord> snap2 =
      snapshots.CreateSnapshot(profile, "post-login");
  REQUIRE(snap2.has_value());
  REQUIRE(!snap2->snapshot_id.empty());
  REQUIRE(snap2->snapshot_id != snap1->snapshot_id);
  REQUIRE(snap2->profile_id == profile.id);
  REQUIRE(snap2->label == "post-login");

  const std::optional<prismd::SnapshotRecord> found =
      prismd::FindSnapshotById(snapshots, profile.id, snap1->snapshot_id);
  REQUIRE(found.has_value());
  REQUIRE(found->snapshot_id == snap1->snapshot_id);
  REQUIRE(found->profile_id == profile.id);
  REQUIRE(found->label == "initial-state");
  REQUIRE(found->sha256 == snap1->sha256);

  const std::optional<prismd::SnapshotRecord> missing =
      prismd::FindSnapshotById(snapshots, profile.id, "snap-does-not-exist");
  REQUIRE(!missing.has_value());

  REQUIRE(prismd::CountTotalSnapshots(snapshots, profiles) == 2);
}

void TestFreshRelaySummary() {
  prismd::ProxyRelayManager relays;
  const prismd::RelaySummary summary = prismd::SummarizeRelays(relays);

  REQUIRE(summary.total_active == 0);
  REQUIRE(summary.http_count == 0);
  REQUIRE(summary.socks5_count == 0);
  REQUIRE(summary.profile_ids.empty());
}

}  // namespace

int main() {
  TestSnapshotsAndOps();
  TestFreshRelaySummary();
  std::cout << R"({"suite":"prismd_snapshots_and_relays","status":"PASS"})"
            << "\n";
  return 0;
}
