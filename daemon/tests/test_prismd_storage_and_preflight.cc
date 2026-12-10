// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Storage Budget Analyzer and Launch Preflight Checker

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <system_error>
#include <vector>

#include "launch_preflight.h"
#include "storage_budget.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

class TempDir {
 public:
  explicit TempDir(const std::string& tag) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = std::filesystem::temp_directory_path() /
            ("prismd_test_" + tag + "_" + std::to_string(stamp));
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
    std::filesystem::create_directories(path_, ec);
    Require(!ec, "failed to create temp directory");
  }

  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

void WriteBytes(const std::filesystem::path& file_path, std::size_t num_bytes) {
  std::error_code ec;
  std::filesystem::create_directories(file_path.parent_path(), ec);
  Require(!ec, "failed to create parent directories for test file");

  std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open test file for writing");
  const std::string payload(num_bytes, 'x');
  out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
  out.flush();
  Require(out.good(), "failed to write test file bytes");
}

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id,
                                  const std::string& engine_flavor = "chromium",
                                  bool deleted = false) {
  prismd::ProfileRecord rec;
  rec.id = id;
  rec.name = name;
  rec.anchor_id = anchor_id;
  rec.engine_flavor = engine_flavor;
  rec.created_at = "2026-12-07T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::AnchorSummary MakeAnchor(const std::string& anchor_id,
                                 const std::string& os_family = "windows") {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = "ANGLE (NVIDIA RTX 4070)";
  anchor.timezone = "UTC";
  return anchor;
}

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 std::uint16_t local_port = 18080) {
  prismd::ProxyRelayInfo relay;
  relay.profile_id = profile_id;
  relay.local_host = "127.0.0.1";
  relay.local_port = local_port;
  relay.upstream_scheme = "socks5";
  relay.upstream_host = "relay.example.net";
  relay.upstream_port = 1080;
  relay.authenticated = true;
  return relay;
}

void TestStorageBudgetNonExistentDir() {
  TempDir store_dir("storage_nonexistent_store");
  prismd::ProfileStore store(store_dir.path());
  prismd::SnapshotStore snapshots(store_dir.path());

  const std::filesystem::path missing_dir =
      store_dir.path() / "does_not_exist_at_all";

  const prismd::StorageBudgetReport report =
      prismd::ComputeStorageBudget(missing_dir, store, snapshots);

  Require(report.budget_bytes == 536870912ULL,
          "default budget_bytes should be 536870912");
  Require(report.total_bytes == 0,
          "non-existent dir should report 0 total_bytes");
  Require(report.profiles_bytes == 0,
          "non-existent dir should report 0 profiles_bytes");
  Require(report.snapshots_bytes == 0,
          "non-existent dir should report 0 snapshots_bytes");
  Require(report.audit_bytes == 0,
          "non-existent dir should report 0 audit_bytes");
  Require(report.other_bytes == 0,
          "non-existent dir should report 0 other_bytes");
  Require(report.file_count == 0,
          "non-existent dir should report 0 file_count");
  Require(report.profile_count == 0,
          "empty store should report 0 profile_count");
  Require(report.snapshot_count == 0,
          "empty store should report 0 snapshot_count");
  Require(report.utilization_pct == 0.0,
          "non-existent dir should report 0.0 utilization_pct");
  Require(!report.over_budget,
          "non-existent dir should not be over_budget");

  const std::string json = prismd::StorageBudgetToJson(report);
  Require(
      json ==
          R"({"budget_bytes":536870912,"total_bytes":0,"profiles_bytes":0,"snapshots_bytes":0,"audit_bytes":0,"other_bytes":0,"file_count":0,"profile_count":0,"snapshot_count":0,"utilization_pct":0.00,"over_budget":false})",
      "non-existent dir StorageBudgetToJson should match canonical output");
}

void TestStorageBudgetCategorizationCountsAndBoundaries() {
  TempDir store_dir("storage_counts_store");
  prismd::ProfileStore store(store_dir.path());
  prismd::SnapshotStore snapshots(store_dir.path());

  const prismd::ProfileRecord p1 =
      store.CreateProfile("Alpha", "anchor-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Beta", "anchor-mac-01", "gecko");

  Require(snapshots.CreateSnapshot(p1, "snap-1").has_value(),
          "first snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-2").has_value(),
          "second snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-3").has_value(),
          "first snapshot for p2 should succeed");

  TempDir data_dir("storage_populated_data");
  // Profiles category: directory component "profiles" + filename containing "profile"
  WriteBytes(data_dir.path() / "profiles" / "p1.json", 100);
  WriteBytes(data_dir.path() / "profile_index.dat", 50);

  // Snapshots category: directory component "snapshots" + filename containing "snapshot"
  // Also verifies snapshots precedence over profile when both appear in path.
  WriteBytes(data_dir.path() / "snapshots" / "profile_snap.bin", 200);
  WriteBytes(data_dir.path() / "extra_SNAPSHOT.dat", 25);

  // Audit category: filename/path containing "audit" (case-insensitive)
  WriteBytes(data_dir.path() / "audit" / "ledger.jsonl", 80);
  WriteBytes(data_dir.path() / "AUDIT_backup.log", 20);

  // Other category: unrelated directories and filenames
  WriteBytes(data_dir.path() / "cache" / "blob.bin", 75);
  WriteBytes(data_dir.path() / "readme.txt", 50);

  // Expected totals:
  // profiles_bytes = 150, snapshots_bytes = 225, audit_bytes = 100, other_bytes = 125
  // total_bytes = 600, file_count = 8

  // 1. Large budget -> under budget
  const prismd::StorageBudgetReport large_budget_report =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 10000ULL);
  Require(large_budget_report.budget_bytes == 10000ULL,
          "large budget_bytes should be 10000");
  Require(large_budget_report.total_bytes == 600ULL,
          "total_bytes should equal 600");
  Require(large_budget_report.profiles_bytes == 150ULL,
          "profiles_bytes should equal 150");
  Require(large_budget_report.snapshots_bytes == 225ULL,
          "snapshots_bytes should equal 225");
  Require(large_budget_report.audit_bytes == 100ULL,
          "audit_bytes should equal 100");
  Require(large_budget_report.other_bytes == 125ULL,
          "other_bytes should equal 125");
  Require(large_budget_report.profiles_bytes +
                  large_budget_report.snapshots_bytes +
                  large_budget_report.audit_bytes +
                  large_budget_report.other_bytes ==
              large_budget_report.total_bytes,
          "category bytes must sum to total_bytes");
  Require(large_budget_report.file_count == 8,
          "file_count should equal 8");
  Require(large_budget_report.profile_count == 2,
          "profile_count should equal 2");
  Require(large_budget_report.snapshot_count == 3,
          "snapshot_count should equal 3");
  Require(std::fabs(large_budget_report.utilization_pct - 6.0) < 1e-9,
          "utilization_pct for 600/10000 should be 6.0");
  Require(!large_budget_report.over_budget,
          "600 bytes under 10000 budget must not be over_budget");

  // 2. Rounding check: 600 / 700 * 100 = 85.714285... -> 85.71
  const prismd::StorageBudgetReport rounded_report =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 700ULL);
  Require(std::fabs(rounded_report.utilization_pct - 85.71) < 1e-9,
          "utilization_pct for 600/700 should round to 85.71");
  Require(!rounded_report.over_budget,
          "600 bytes under 700 budget must not be over_budget");

  // 3. Exact boundary: total_bytes == budget_bytes (600 == 600) -> not over_budget
  const prismd::StorageBudgetReport exact_boundary =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 600ULL);
  Require(std::fabs(exact_boundary.utilization_pct - 100.0) < 1e-9,
          "utilization_pct at exact boundary should be 100.0");
  Require(!exact_boundary.over_budget,
          "total_bytes == budget_bytes must NOT be over_budget");

  // 4. Tiny budget boundary: budget_bytes = 1 -> over_budget == true
  const prismd::StorageBudgetReport tiny_budget =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 1ULL);
  Require(tiny_budget.budget_bytes == 1ULL,
          "tiny budget_bytes should be 1");
  Require(std::fabs(tiny_budget.utilization_pct - 60000.0) < 1e-9,
          "utilization_pct for 600/1 should be 60000.0");
  Require(tiny_budget.over_budget,
          "600 bytes with budget_bytes=1 MUST be over_budget");

  // 5. Zero budget edge case -> utilization_pct == 0.0 and over_budget == false
  const prismd::StorageBudgetReport zero_budget =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 0ULL);
  Require(zero_budget.budget_bytes == 0ULL,
          "zero budget_bytes should be 0");
  Require(zero_budget.utilization_pct == 0.0,
          "zero budget should report 0.0 utilization_pct");
  Require(!zero_budget.over_budget,
          "zero budget should report over_budget == false");

  // 6. StorageBudgetToJson verification for both under-budget and over-budget
  const std::string rounded_json = prismd::StorageBudgetToJson(rounded_report);
  Require(
      rounded_json ==
          R"({"budget_bytes":700,"total_bytes":600,"profiles_bytes":150,"snapshots_bytes":225,"audit_bytes":100,"other_bytes":125,"file_count":8,"profile_count":2,"snapshot_count":3,"utilization_pct":85.71,"over_budget":false})",
      "rounded StorageBudgetToJson should match exact canonical JSON");

  const std::string tiny_json = prismd::StorageBudgetToJson(tiny_budget);
  Require(
      tiny_json ==
          R"({"budget_bytes":1,"total_bytes":600,"profiles_bytes":150,"snapshots_bytes":225,"audit_bytes":100,"other_bytes":125,"file_count":8,"profile_count":2,"snapshot_count":3,"utilization_pct":60000.00,"over_budget":true})",
      "over-budget StorageBudgetToJson should serialize over_budget=true and 2 decimals");

  // Non-finite utilization_pct must be sanitized to 0.00 in JSON
  prismd::StorageBudgetReport nan_report = rounded_report;
  nan_report.utilization_pct = std::numeric_limits<double>::quiet_NaN();
  const std::string nan_json = prismd::StorageBudgetToJson(nan_report);
  Require(nan_json.find(R"("utilization_pct":0.00)") != std::string::npos,
          "non-finite utilization_pct must serialize as 0.00");
}

void TestLaunchPreflightReadyProfile() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
      MakeAnchor("anchor-mac-01", "macos"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-ready-1", 18081),
      MakeRelay("p-ready-2", 18082),
  };

  // Chromium flavor ready
  const prismd::ProfileRecord chromium_profile =
      MakeProfile("p-ready-1", "Chromium Ready", "anchor-win-01", "chromium");
  const prismd::LaunchPreflightReport report = prismd::RunLaunchPreflight(
      chromium_profile, anchors, relays, /*engine_registered=*/true);

  Require(report.profile_id == "p-ready-1", "profile_id should match");
  Require(report.profile_name == "Chromium Ready", "profile_name should match");
  Require(report.anchor_id == "anchor-win-01", "anchor_id should match");
  Require(report.engine_flavor == "chromium", "engine_flavor should match");
  Require(report.ready, "valid profile with anchor/relay/engine must be ready");
  Require(report.anchor_found, "anchor_found should be true");
  Require(report.relay_active, "relay_active should be true");
  Require(report.engine_registered, "engine_registered should be true");
  Require(report.blockers.empty(), "ready profile should have 0 blockers");
  Require(report.warnings.empty(), "ready profile should have 0 warnings");

  const std::string json = prismd::LaunchPreflightToJson(report);
  Require(
      json ==
          R"({"profile_id":"p-ready-1","profile_name":"Chromium Ready","anchor_id":"anchor-win-01","engine_flavor":"chromium","ready":true,"anchor_found":true,"relay_active":true,"engine_registered":true,"blockers":[],"warnings":[]})",
      "ready LaunchPreflightToJson should match canonical output");

  // Gecko flavor ready
  const prismd::ProfileRecord gecko_profile =
      MakeProfile("p-ready-2", "Gecko Ready", "anchor-mac-01", "gecko");
  const prismd::LaunchPreflightReport gecko_report = prismd::RunLaunchPreflight(
      gecko_profile, anchors, relays, /*engine_registered=*/true);
  Require(gecko_report.ready, "gecko flavor with valid inputs must be ready");
  Require(gecko_report.blockers.empty(), "gecko ready profile should have 0 blockers");
  Require(gecko_report.warnings.empty(), "gecko ready profile should have 0 warnings");
}

void TestLaunchPreflightAnchorNotFoundBlocker() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-missing-anchor", 18083),
      MakeRelay("p-empty-anchor", 18084),
  };

  // Unknown anchor ID
  const prismd::ProfileRecord unknown_anchor_profile = MakeProfile(
      "p-missing-anchor", "Ghost Anchor", "anchor-unknown-99", "chromium");
  const prismd::LaunchPreflightReport unknown_report =
      prismd::RunLaunchPreflight(unknown_anchor_profile, anchors, relays, true);

  Require(!unknown_report.ready, "unknown anchor must set ready=false");
  Require(!unknown_report.anchor_found, "unknown anchor must set anchor_found=false");
  Require(unknown_report.relay_active, "relay_active should remain true");
  Require(unknown_report.engine_registered, "engine_registered should remain true");
  Require(unknown_report.warnings.empty(), "should have 0 warnings");
  Require(unknown_report.blockers.size() == 1, "should have exactly 1 blocker");
  Require(unknown_report.blockers[0].code == "ANCHOR_NOT_FOUND",
          "blocker code should be ANCHOR_NOT_FOUND");
  Require(unknown_report.blockers[0].severity == "blocker",
          "ANCHOR_NOT_FOUND severity should be blocker");
  Require(unknown_report.blockers[0].message.find("anchor-unknown-99") !=
              std::string::npos,
          "ANCHOR_NOT_FOUND message should mention missing anchor_id");

  // Empty anchor ID
  const prismd::ProfileRecord empty_anchor_profile =
      MakeProfile("p-empty-anchor", "No Anchor", "", "chromium");
  const prismd::LaunchPreflightReport empty_report =
      prismd::RunLaunchPreflight(empty_anchor_profile, anchors, relays, true);
  Require(!empty_report.ready, "empty anchor must set ready=false");
  Require(!empty_report.anchor_found, "empty anchor must set anchor_found=false");
  Require(empty_report.blockers.size() == 1,
          "empty anchor should produce 1 blocker");
  Require(empty_report.blockers[0].code == "ANCHOR_NOT_FOUND",
          "empty anchor blocker code should be ANCHOR_NOT_FOUND");
  Require(empty_report.blockers[0].message.find("no hardware anchor") !=
              std::string::npos,
          "empty anchor message should explain missing hardware anchor");
}

void TestLaunchPreflightDeletedProfileBlocker() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-deleted-1", 18085),
  };

  const prismd::ProfileRecord deleted_profile = MakeProfile(
      "p-deleted-1", "Deleted Profile", "anchor-win-01", "chromium", true);
  const prismd::LaunchPreflightReport report =
      prismd::RunLaunchPreflight(deleted_profile, anchors, relays, true);

  Require(!report.ready, "deleted profile must set ready=false");
  Require(report.anchor_found, "anchor_found should still be true");
  Require(report.relay_active, "relay_active should still be true");
  Require(report.warnings.empty(), "should have 0 warnings");
  Require(report.blockers.size() == 1, "should have exactly 1 blocker");
  Require(report.blockers[0].code == "PROFILE_DELETED",
          "blocker code should be PROFILE_DELETED");
  Require(report.blockers[0].severity == "blocker",
          "PROFILE_DELETED severity should be blocker");
  Require(report.blockers[0].message.find("p-deleted-1") != std::string::npos,
          "PROFILE_DELETED message should mention profile_id");
}

void TestLaunchPreflightInvalidEngineFlavorBlocker() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-bad-engine", 18086),
  };

  const prismd::ProfileRecord bad_flavor_profile =
      MakeProfile("p-bad-engine", "WebKit Profile", "anchor-win-01", "webkit");
  const prismd::LaunchPreflightReport report =
      prismd::RunLaunchPreflight(bad_flavor_profile, anchors, relays, true);

  Require(!report.ready, "invalid engine flavor must set ready=false");
  Require(report.anchor_found, "anchor_found should be true");
  Require(report.relay_active, "relay_active should be true");
  Require(report.warnings.empty(), "should have 0 warnings");
  Require(report.blockers.size() == 1, "should have exactly 1 blocker");
  Require(report.blockers[0].code == "INVALID_ENGINE_FLAVOR",
          "blocker code should be INVALID_ENGINE_FLAVOR");
  Require(report.blockers[0].severity == "blocker",
          "INVALID_ENGINE_FLAVOR severity should be blocker");
  Require(report.blockers[0].message.find("webkit") != std::string::npos,
          "INVALID_ENGINE_FLAVOR message should mention unsupported flavor");
}

void TestLaunchPreflightWarningsDoNotBlockLaunch() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  // Relay exists only for a different profile
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-other-profile", 18087),
  };

  const prismd::ProfileRecord profile =
      MakeProfile("p-warn-1", "Direct Unregistered", "anchor-win-01", "gecko");
  const prismd::LaunchPreflightReport report = prismd::RunLaunchPreflight(
      profile, anchors, relays, /*engine_registered=*/false);

  Require(report.ready,
          "missing relay and unregistered engine are warnings and must keep ready=true");
  Require(report.anchor_found, "anchor_found should be true");
  Require(!report.relay_active, "relay_active should be false");
  Require(!report.engine_registered, "engine_registered should be false");
  Require(report.blockers.empty(), "should have 0 blockers");
  Require(report.warnings.size() == 2, "should have exactly 2 warnings");

  Require(report.warnings[0].code == "NO_ACTIVE_PROXY_RELAY",
          "first warning should be NO_ACTIVE_PROXY_RELAY");
  Require(report.warnings[0].severity == "warning",
          "NO_ACTIVE_PROXY_RELAY severity should be warning");
  Require(report.warnings[1].code == "ENGINE_BINARY_UNREGISTERED",
          "second warning should be ENGINE_BINARY_UNREGISTERED");
  Require(report.warnings[1].severity == "warning",
          "ENGINE_BINARY_UNREGISTERED severity should be warning");
  Require(report.warnings[1].message.find("gecko") != std::string::npos,
          "ENGINE_BINARY_UNREGISTERED message should mention engine_flavor");
}

void TestLaunchPreflightCombinedBlockersWarningsAndJsonEscaping() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays;

  std::string tricky_name = "Ops \"Quoted\"\\Node\t1\n";
  tricky_name.push_back('\x01');

  const prismd::ProfileRecord bad_profile = MakeProfile(
      "p-\"del\"", tricky_name, "anchor\\missing", "bad\"flavor", /*deleted=*/true);

  const prismd::LaunchPreflightReport report = prismd::RunLaunchPreflight(
      bad_profile, anchors, relays, /*engine_registered=*/false);

  Require(!report.ready, "combined blockers must set ready=false");
  Require(!report.anchor_found, "anchor_found should be false");
  Require(!report.relay_active, "relay_active should be false");
  Require(!report.engine_registered, "engine_registered should be false");
  Require(report.blockers.size() == 3,
          "deleted + missing anchor + invalid flavor should emit 3 blockers");
  Require(report.blockers[0].code == "PROFILE_DELETED",
          "blocker[0] should be PROFILE_DELETED");
  Require(report.blockers[1].code == "ANCHOR_NOT_FOUND",
          "blocker[1] should be ANCHOR_NOT_FOUND");
  Require(report.blockers[2].code == "INVALID_ENGINE_FLAVOR",
          "blocker[2] should be INVALID_ENGINE_FLAVOR");
  Require(report.warnings.size() == 2,
          "missing relay + unregistered engine should emit 2 warnings");
  Require(report.warnings[0].code == "NO_ACTIVE_PROXY_RELAY",
          "warning[0] should be NO_ACTIVE_PROXY_RELAY");
  Require(report.warnings[1].code == "ENGINE_BINARY_UNREGISTERED",
          "warning[1] should be ENGINE_BINARY_UNREGISTERED");

  const std::string json = prismd::LaunchPreflightToJson(report);
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "preflight JSON must be a JSON object");
  Require(json.find('\n') == std::string::npos,
          "preflight JSON must escape raw newlines");
  Require(json.find(R"("profile_id":"p-\"del\"")") != std::string::npos,
          "preflight JSON must escape quotes in profile_id");
  Require(json.find(R"("profile_name":"Ops \"Quoted\"\\Node\t1\n\u0001")") !=
              std::string::npos,
          "preflight JSON must escape quotes, backslashes, tabs, newlines, and control chars");
  Require(json.find(R"("anchor_id":"anchor\\missing")") != std::string::npos,
          "preflight JSON must escape backslashes in anchor_id");
  Require(json.find(R"("engine_flavor":"bad\"flavor")") != std::string::npos,
          "preflight JSON must escape quotes in engine_flavor");
  Require(json.find(R"("ready":false,"anchor_found":false,"relay_active":false,"engine_registered":false)") !=
              std::string::npos,
          "preflight JSON must serialize boolean flags accurately");
  Require(json.find(R"("code":"PROFILE_DELETED","severity":"blocker")") !=
              std::string::npos,
          "preflight JSON must include PROFILE_DELETED blocker");
  Require(json.find(R"("code":"ANCHOR_NOT_FOUND","severity":"blocker")") !=
              std::string::npos,
          "preflight JSON must include ANCHOR_NOT_FOUND blocker");
  Require(json.find(R"("code":"INVALID_ENGINE_FLAVOR","severity":"blocker")") !=
              std::string::npos,
          "preflight JSON must include INVALID_ENGINE_FLAVOR blocker");
  Require(json.find(R"("code":"NO_ACTIVE_PROXY_RELAY","severity":"warning")") !=
              std::string::npos,
          "preflight JSON must include NO_ACTIVE_PROXY_RELAY warning");
  Require(json.find(R"("code":"ENGINE_BINARY_UNREGISTERED","severity":"warning")") !=
              std::string::npos,
          "preflight JSON must include ENGINE_BINARY_UNREGISTERED warning");
}

}  // namespace

int main() {
  TestStorageBudgetNonExistentDir();
  TestStorageBudgetCategorizationCountsAndBoundaries();

  TestLaunchPreflightReadyProfile();
  TestLaunchPreflightAnchorNotFoundBlocker();
  TestLaunchPreflightDeletedProfileBlocker();
  TestLaunchPreflightInvalidEngineFlavorBlocker();
  TestLaunchPreflightWarningsDoNotBlockLaunch();
  TestLaunchPreflightCombinedBlockersWarningsAndJsonEscaping();

  std::cout << R"({"suite":"prismd_storage_and_preflight","status":"PASS"})"
            << "\n";
  return 0;
}
