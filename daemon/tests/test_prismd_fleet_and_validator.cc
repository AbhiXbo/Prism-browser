// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for ValidateProfileRecord and SummarizeFleet.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "fleet_summary.h"
#include "process_launcher.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "profile_validator.h"
#include "proxy_relay.h"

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
      ("prismd_fleet_validator_test_" + std::to_string(now));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

void TestValidateProfileRecord() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-001", "linux", "Mesa Intel UHD 620", "UTC"},
  };

  prismd::ProfileRecord valid_profile;
  valid_profile.id = "prof-001";
  valid_profile.name = "Primary Chromium";
  valid_profile.anchor_id = "anchor-001";
  valid_profile.engine_flavor = "chromium";

  const prismd::ProfileValidationReport valid_report =
      prismd::ValidateProfileRecord(valid_profile, anchors);
  REQUIRE(valid_report.valid);
  REQUIRE(valid_report.errors.empty());
  REQUIRE(valid_report.warnings.empty());
  REQUIRE(valid_report.profile_id == valid_profile.id);

  prismd::ProfileRecord invalid_flavor = valid_profile;
  invalid_flavor.id = "prof-002";
  invalid_flavor.engine_flavor = "webkit";

  const prismd::ProfileValidationReport invalid_flavor_report =
      prismd::ValidateProfileRecord(invalid_flavor, anchors);
  REQUIRE(!invalid_flavor_report.valid);
  REQUIRE(!invalid_flavor_report.errors.empty());

  prismd::ProfileRecord empty_name = valid_profile;
  empty_name.id = "prof-003";
  empty_name.name.clear();

  const prismd::ProfileValidationReport empty_name_report =
      prismd::ValidateProfileRecord(empty_name, anchors);
  REQUIRE(!empty_name_report.valid);
  REQUIRE(!empty_name_report.errors.empty());
}

void TestSummarizeFleet() {
  TempDirGuard tmp(MakeTempDir());

  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);
  prismd::ProxyRelayManager relays;
  prismd::ProcessLauncher launcher(tmp.path);

  const prismd::ProfileRecord profile =
      profiles.CreateProfile("Fleet Chromium", "anchor-001", "chromium");
  REQUIRE(!profile.id.empty());

  const std::optional<prismd::SnapshotRecord> snap =
      snapshots.CreateSnapshot(profile, "baseline");
  REQUIRE(snap.has_value());

  prismd::FleetSummary summary =
      prismd::SummarizeFleet(profiles, snapshots, relays, launcher);
  REQUIRE(summary.total_profiles == 1);
  REQUIRE(summary.total_snapshots == 1);
  REQUIRE(summary.running_profiles == 0);
  REQUIRE(summary.active_relays == 0);
  REQUIRE(summary.by_engine_flavor["chromium"] == 1);
  REQUIRE(summary.by_anchor_id["anchor-001"] == 1);
}

}  // namespace

int main() {
  TestValidateProfileRecord();
  TestSummarizeFleet();
  std::cout << R"({"suite":"prismd_fleet_and_validator","status":"PASS"})"
            << "\n";
  return 0;
}
