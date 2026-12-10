// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for CheckProfileName and PlanSnapshotRetention.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

#include "profile_naming.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "snapshot_retention.h"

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
      ("prismd_naming_retention_test_" + std::to_string(now));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

void TestCheckProfileNameAndPlanSnapshotRetention() {
  TempDirGuard tmp(MakeTempDir());

  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);

  // 1. CheckProfileName
  const prismd::NameCheckResult empty_check =
      prismd::CheckProfileName(profiles, "");
  REQUIRE(empty_check.valid == false);
  REQUIRE(empty_check.available == false);
  REQUIRE(!empty_check.reason.empty());

  const prismd::NameCheckResult initial_check =
      prismd::CheckProfileName(profiles, "Alpha-Profile");
  REQUIRE(initial_check.valid == true);
  REQUIRE(initial_check.available == true);
  REQUIRE(initial_check.normalized_name == "Alpha-Profile");
  REQUIRE(initial_check.slug == "alpha-profile");

  const prismd::ProfileRecord profile =
      profiles.CreateProfile("Alpha-Profile", "windows-11-rtx4070", "chromium");
  REQUIRE(!profile.id.empty());

  const prismd::NameCheckResult dup_check =
      prismd::CheckProfileName(profiles, "alpha-profile");
  REQUIRE(dup_check.valid == true);
  REQUIRE(dup_check.available == false);
  REQUIRE(dup_check.slug == "alpha-profile");
  REQUIRE(!dup_check.reason.empty());

  // 2. PlanSnapshotRetention
  const std::optional<prismd::SnapshotRecord> snap1 =
      snapshots.CreateSnapshot(profile, "snap-1");
  REQUIRE(snap1.has_value());

  const std::optional<prismd::SnapshotRecord> snap2 =
      snapshots.CreateSnapshot(profile, "snap-2");
  REQUIRE(snap2.has_value());

  const prismd::RetentionPlan plan_keep_1 =
      prismd::PlanSnapshotRetention(snapshots, profile.id, 1);
  REQUIRE(plan_keep_1.profile_id == profile.id);
  REQUIRE(plan_keep_1.total_snapshots == 2);
  REQUIRE(plan_keep_1.keep_count == 1);
  REQUIRE(plan_keep_1.prune_count == 1);
  REQUIRE(plan_keep_1.prune_snapshot_ids.size() == 1);

  const prismd::RetentionPlan plan_keep_5 =
      prismd::PlanSnapshotRetention(snapshots, profile.id, 5);
  REQUIRE(plan_keep_5.profile_id == profile.id);
  REQUIRE(plan_keep_5.total_snapshots == 2);
  REQUIRE(plan_keep_5.keep_count == 2);
  REQUIRE(plan_keep_5.prune_count == 0);
  REQUIRE(plan_keep_5.prune_snapshot_ids.empty());
}

}  // namespace

int main() {
  TestCheckProfileNameAndPlanSnapshotRetention();
  std::cout << R"({"suite":"prismd_naming_and_retention","status":"PASS"})"
            << "\n";
  return 0;
}
