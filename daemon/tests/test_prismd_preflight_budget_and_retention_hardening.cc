// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening unit tests for LaunchPreflight, StorageBudget, SnapshotRetention,
// and CollisionAudit.

#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "collision_audit.h"
#include "launch_preflight.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "snapshot_retention.h"
#include "storage_budget.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

bool ApproxEqual(double actual, double expected, double eps = 1e-6) {
  return std::isfinite(actual) && std::fabs(actual - expected) <= eps;
}

struct TempDirGuard {
  std::filesystem::path path;

  explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {}
  ~TempDirGuard() {
    std::error_code ec;
    if (!path.empty()) {
      std::filesystem::remove_all(path, ec);
    }
  }

  TempDirGuard(const TempDirGuard&) = delete;
  TempDirGuard& operator=(const TempDirGuard&) = delete;
};

std::filesystem::path MakeTempDir(const std::string& prefix) {
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      (prefix + "_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
       std::to_string(static_cast<long long>(now)));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

void WriteBytesFile(const std::filesystem::path& file_path,
                    std::size_t byte_count,
                    char fill = 'x') {
  std::error_code ec;
  if (file_path.has_parent_path()) {
    std::filesystem::create_directories(file_path.parent_path(), ec);
    REQUIRE(!ec);
  }
  std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
  REQUIRE(out.good());
  if (byte_count > 0) {
    const std::string payload(byte_count, fill);
    out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    REQUIRE(out.good());
  }
}

bool PreflightChecksEqual(const std::vector<prismd::PreflightCheck>& a,
                          const std::vector<prismd::PreflightCheck>& b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i].code != b[i].code || a[i].severity != b[i].severity ||
        a[i].message != b[i].message) {
      return false;
    }
  }
  return true;
}

bool PreflightReportsEqual(const prismd::LaunchPreflightReport& a,
                           const prismd::LaunchPreflightReport& b) {
  return a.profile_id == b.profile_id && a.profile_name == b.profile_name &&
         a.anchor_id == b.anchor_id && a.engine_flavor == b.engine_flavor &&
         a.ready == b.ready && a.anchor_found == b.anchor_found &&
         a.relay_active == b.relay_active &&
         a.engine_registered == b.engine_registered &&
         PreflightChecksEqual(a.blockers, b.blockers) &&
         PreflightChecksEqual(a.warnings, b.warnings);
}

// ============================================================================
// 1. LaunchPreflight Hardening Tests
// ============================================================================

void TestLaunchPreflightReadyAndWarnings() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-linux-01", "linux", "Mesa Intel UHD 620", "UTC"},
      {"anchor-mac-02", "macos", "Apple M3", "America/New_York"},
      {"anchor-linux-01", "linux", "Mesa Intel UHD 620", "UTC"},
  };

  const std::vector<prismd::ProxyRelayInfo> relays = {
      {"prof-other", "127.0.0.1", 18080, "http", "10.0.0.1", 8080, false},
      {"prof-ready-chr", "127.0.0.1", 18081, "socks5", "10.0.0.2", 1080, true},
      {"prof-ready-gecko", "127.0.0.1", 18082, "http", "10.0.0.3", 3128, false},
  };

  // Fully ready chromium profile.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-ready-chr";
    profile.name = "Primary Chromium";
    profile.anchor_id = "anchor-linux-01";
    profile.engine_flavor = "chromium";
    profile.deleted = false;

    const prismd::LaunchPreflightReport report =
        prismd::RunLaunchPreflight(profile, anchors, relays, true);
    REQUIRE(report.ready);
    REQUIRE(report.anchor_found);
    REQUIRE(report.relay_active);
    REQUIRE(report.engine_registered);
    REQUIRE(report.profile_id == "prof-ready-chr");
    REQUIRE(report.profile_name == "Primary Chromium");
    REQUIRE(report.anchor_id == "anchor-linux-01");
    REQUIRE(report.engine_flavor == "chromium");
    REQUIRE(report.blockers.empty());
    REQUIRE(report.warnings.empty());

    const std::string json = prismd::LaunchPreflightToJson(report);
    REQUIRE(json.find("\"ready\":true") != std::string::npos);
    REQUIRE(json.find("\"anchor_found\":true") != std::string::npos);
    REQUIRE(json.find("\"relay_active\":true") != std::string::npos);
    REQUIRE(json.find("\"engine_registered\":true") != std::string::npos);
    REQUIRE(json.find("\"blockers\":[]") != std::string::npos);
    REQUIRE(json.find("\"warnings\":[]") != std::string::npos);
  }

  // Fully ready gecko profile.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-ready-gecko";
    profile.name = "Primary Gecko";
    profile.anchor_id = "anchor-mac-02";
    profile.engine_flavor = "gecko";
    profile.deleted = false;

    const prismd::LaunchPreflightReport report =
        prismd::RunLaunchPreflight(profile, anchors, relays, true);
    REQUIRE(report.ready);
    REQUIRE(report.anchor_found);
    REQUIRE(report.relay_active);
    REQUIRE(report.engine_registered);
    REQUIRE(report.blockers.empty());
    REQUIRE(report.warnings.empty());
  }

  // Warnings do NOT block readiness (missing relay + unregistered engine).
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-no-relay";
    profile.name = "Direct Unregistered";
    profile.anchor_id = "anchor-mac-02";
    profile.engine_flavor = "gecko";
    profile.deleted = false;

    const prismd::LaunchPreflightReport report =
        prismd::RunLaunchPreflight(profile, anchors, relays, false);
    REQUIRE(report.ready);
    REQUIRE(report.anchor_found);
    REQUIRE(!report.relay_active);
    REQUIRE(!report.engine_registered);
    REQUIRE(report.blockers.empty());
    REQUIRE(report.warnings.size() == 2);
    REQUIRE(report.warnings[0].code == "NO_ACTIVE_PROXY_RELAY");
    REQUIRE(report.warnings[0].severity == "warning");
    REQUIRE(report.warnings[1].code == "ENGINE_BINARY_UNREGISTERED");
    REQUIRE(report.warnings[1].severity == "warning");
  }
}

void TestLaunchPreflightBlockersControlCharsAndJsonEscaping() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-linux-01", "linux", "Mesa Intel UHD 620", "UTC"},
  };

  // Empty profile.id must NOT match a relay whose profile_id is also empty.
  {
    prismd::ProfileRecord profile;
    profile.id = "";
    profile.name = "Empty ID Profile";
    profile.anchor_id = "anchor-linux-01";
    profile.engine_flavor = "chromium";
    profile.deleted = false;

    const std::vector<prismd::ProxyRelayInfo> empty_id_relays = {
        {"", "127.0.0.1", 19000, "http", "10.0.0.1", 8080, false},
    };

    const prismd::LaunchPreflightReport report =
        prismd::RunLaunchPreflight(profile, anchors, empty_id_relays, true);
    REQUIRE(report.ready);
    REQUIRE(report.anchor_found);
    REQUIRE(!report.relay_active);
    REQUIRE(report.blockers.empty());
    REQUIRE(report.warnings.size() == 1);
    REQUIRE(report.warnings[0].code == "NO_ACTIVE_PROXY_RELAY");
  }

  // Anchor lookup is case-sensitive, empty anchor has dedicated message,
  // and control chars in anchor_id are rejected even if present in catalog.
  {
    prismd::ProfileRecord case_mismatch;
    case_mismatch.id = "prof-case";
    case_mismatch.name = "Case Mismatch";
    case_mismatch.anchor_id = "ANCHOR-LINUX-01";
    case_mismatch.engine_flavor = "chromium";

    const prismd::LaunchPreflightReport r1 =
        prismd::RunLaunchPreflight(case_mismatch, anchors, {}, true);
    REQUIRE(!r1.ready);
    REQUIRE(!r1.anchor_found);
    REQUIRE(r1.blockers.size() == 1);
    REQUIRE(r1.blockers[0].code == "ANCHOR_NOT_FOUND");
    REQUIRE(r1.blockers[0].message.find("was not found in the anchor catalog") !=
            std::string::npos);

    prismd::ProfileRecord no_anchor = case_mismatch;
    no_anchor.anchor_id = "";
    const prismd::LaunchPreflightReport r2 =
        prismd::RunLaunchPreflight(no_anchor, anchors, {}, true);
    REQUIRE(!r2.ready);
    REQUIRE(!r2.anchor_found);
    REQUIRE(r2.blockers.size() == 1);
    REQUIRE(r2.blockers[0].code == "ANCHOR_NOT_FOUND");
    REQUIRE(r2.blockers[0].message == "Profile has no hardware anchor assigned.");

    prismd::ProfileRecord ctrl_anchor = case_mismatch;
    ctrl_anchor.anchor_id = "anchor-\nctrl";
    const std::vector<prismd::AnchorSummary> poisoned_catalog = {
        {"anchor-\nctrl", "linux", "Mesa", "UTC"},
    };
    const prismd::LaunchPreflightReport r3 =
        prismd::RunLaunchPreflight(ctrl_anchor, poisoned_catalog, {}, true);
    REQUIRE(!r3.ready);
    REQUIRE(!r3.anchor_found);
    REQUIRE(r3.blockers.size() == 1);
    REQUIRE(r3.blockers[0].code == "ANCHOR_NOT_FOUND");
    REQUIRE(r3.blockers[0].message.find("control characters") !=
            std::string::npos);
  }

  // Engine flavor is strict lowercase "chromium" or "gecko".
  const std::vector<std::string> invalid_flavors = {
      "", "CHROMIUM", "Gecko", "webkit", "chromium ", " gecko", "gecko\n",
  };
  for (const std::string& flavor : invalid_flavors) {
    prismd::ProfileRecord profile;
    profile.id = "prof-bad-flavor";
    profile.name = "Flavor Check";
    profile.anchor_id = "anchor-linux-01";
    profile.engine_flavor = flavor;

    const prismd::LaunchPreflightReport report =
        prismd::RunLaunchPreflight(profile, anchors, {}, true);
    REQUIRE(!report.ready);
    REQUIRE(report.blockers.size() == 1);
    REQUIRE(report.blockers[0].code == "INVALID_ENGINE_FLAVOR");
    REQUIRE(report.blockers[0].severity == "blocker");
  }

  // All 4 blockers + both warnings simultaneously, plus JSON escaping &
  // determinism.
  {
    prismd::ProfileRecord worst;
    worst.id = "prof-\"quoted\"\\slash\t\n\r";
    worst.name = std::string("Ctrl\b\f") + static_cast<char>(0x01) + "End";
    worst.anchor_id = "missing-\"anchor\"";
    worst.engine_flavor = "bad\\engine";
    worst.deleted = true;

    const std::vector<prismd::AnchorSummary> empty_anchors;
    const std::vector<prismd::ProxyRelayInfo> empty_relays;

    const prismd::LaunchPreflightReport r1 =
        prismd::RunLaunchPreflight(worst, empty_anchors, empty_relays, false);
    const prismd::LaunchPreflightReport r2 =
        prismd::RunLaunchPreflight(worst, empty_anchors, empty_relays, false);

    REQUIRE(PreflightReportsEqual(r1, r2));
    REQUIRE(!r1.ready);
    REQUIRE(!r1.anchor_found);
    REQUIRE(!r1.relay_active);
    REQUIRE(!r1.engine_registered);

    REQUIRE(r1.blockers.size() == 4);
    REQUIRE(r1.blockers[0].code == "INVALID_PROFILE_ID");
    REQUIRE(r1.blockers[1].code == "PROFILE_DELETED");
    REQUIRE(r1.blockers[2].code == "ANCHOR_NOT_FOUND");
    REQUIRE(r1.blockers[3].code == "INVALID_ENGINE_FLAVOR");

    REQUIRE(r1.warnings.size() == 2);
    REQUIRE(r1.warnings[0].code == "NO_ACTIVE_PROXY_RELAY");
    REQUIRE(r1.warnings[1].code == "ENGINE_BINARY_UNREGISTERED");

    const std::string json1 = prismd::LaunchPreflightToJson(r1);
    const std::string json2 = prismd::LaunchPreflightToJson(r2);
    REQUIRE(json1 == json2);
    REQUIRE(json1.find("\\\"quoted\\\"\\\\slash\\t\\n\\r") != std::string::npos);
    REQUIRE(json1.find("Ctrl\\b\\f\\u0001End") != std::string::npos);
    REQUIRE(json1.find("\"ready\":false") != std::string::npos);
    REQUIRE(json1.find("\"INVALID_PROFILE_ID\"") != std::string::npos);
    REQUIRE(json1.find("\"PROFILE_DELETED\"") != std::string::npos);
    REQUIRE(json1.find("\"NO_ACTIVE_PROXY_RELAY\"") != std::string::npos);
  }
}

// ============================================================================
// 2. StorageBudget Hardening Tests
// ============================================================================

void TestStorageBudgetEmptyMissingAndNonDirectory() {
  TempDirGuard root(MakeTempDir("prismd_budget_empty"));
  const std::filesystem::path store_dir = root.path / "empty_store";
  prismd::ProfileStore store(store_dir);
  prismd::SnapshotStore snapshots(store_dir);

  // Empty path and non-existent data_dir with empty stores.
  {
    const prismd::StorageBudgetReport empty_path_report =
        prismd::ComputeStorageBudget(std::filesystem::path{}, store, snapshots);
    REQUIRE(empty_path_report.total_bytes == 0);
    REQUIRE(empty_path_report.file_count == 0);
    REQUIRE(!empty_path_report.over_budget);

    const std::filesystem::path missing_dir = root.path / "does_not_exist";
    const prismd::StorageBudgetReport report =
        prismd::ComputeStorageBudget(missing_dir, store, snapshots);
    REQUIRE(report.budget_bytes == 536870912ULL);
    REQUIRE(report.total_bytes == 0);
    REQUIRE(report.profiles_bytes == 0);
    REQUIRE(report.snapshots_bytes == 0);
    REQUIRE(report.audit_bytes == 0);
    REQUIRE(report.other_bytes == 0);
    REQUIRE(report.file_count == 0);
    REQUIRE(report.profile_count == 0);
    REQUIRE(report.snapshot_count == 0);
    REQUIRE(ApproxEqual(report.utilization_pct, 0.0));
    REQUIRE(!report.over_budget);
  }

  // Regular file passed as data_dir (not a directory).
  {
    const std::filesystem::path not_a_dir = root.path / "regular_file.dat";
    WriteBytesFile(not_a_dir, 4096);
    const prismd::StorageBudgetReport report =
        prismd::ComputeStorageBudget(not_a_dir, store, snapshots, 1024);
    REQUIRE(report.budget_bytes == 1024);
    REQUIRE(report.total_bytes == 0);
    REQUIRE(report.file_count == 0);
    REQUIRE(ApproxEqual(report.utilization_pct, 0.0));
    REQUIRE(!report.over_budget);
  }

  // Empty existing directory.
  {
    const std::filesystem::path empty_dir = root.path / "empty_dir";
    REQUIRE(std::filesystem::create_directories(empty_dir));
    const prismd::StorageBudgetReport report =
        prismd::ComputeStorageBudget(empty_dir, store, snapshots, 100);
    REQUIRE(report.total_bytes == 0);
    REQUIRE(report.file_count == 0);
    REQUIRE(ApproxEqual(report.utilization_pct, 0.0));
    REQUIRE(!report.over_budget);
  }
}

void TestStorageBudgetZeroBoundaryCategorizationAndDeterminism() {
  TempDirGuard root(MakeTempDir("prismd_budget_bounds"));
  const std::filesystem::path store_dir = root.path / "store_backing";
  const std::filesystem::path scan_dir = root.path / "scan_target";
  REQUIRE(std::filesystem::create_directories(scan_dir));

  prismd::ProfileStore store(store_dir);
  prismd::SnapshotStore snapshots(store_dir);

  const prismd::ProfileRecord p1 =
      store.CreateProfile("BudgetAlpha", "anchor-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("BudgetBeta", "anchor-02", "gecko");
  REQUIRE(snapshots.CreateSnapshot(p1, "snap-1").has_value());
  REQUIRE(snapshots.CreateSnapshot(p1, "snap-2").has_value());
  REQUIRE(snapshots.CreateSnapshot(p2, "snap-3").has_value());

  // Populate scan_dir with files testing every category and precedence rule:
  // Precedence: snapshots > audit > profiles > other.
  WriteBytesFile(scan_dir / "snapshots" / "s1.bin", 100);
  WriteBytesFile(scan_dir / "SNAPSHOTS" / "s2.bin", 50);
  WriteBytesFile(scan_dir / "profiles" / "audit_snapshot_mix.dat", 25);
  WriteBytesFile(scan_dir / "audit" / "ledger.jsonl", 40);
  WriteBytesFile(scan_dir / "profiles" / "AUDIT_trail.log", 30);
  WriteBytesFile(scan_dir / "profiles" / "p1" / "prefs.json", 60);
  WriteBytesFile(scan_dir / "profile_index.tsv", 15);
  WriteBytesFile(scan_dir / "misc" / "cache.bin", 80);
  WriteBytesFile(scan_dir / "misc" / "empty.txt", 0);

  // Symlink pointing outside scan_dir must be ignored (symlink_status check).
  const std::filesystem::path external_file = root.path / "outside.bin";
  WriteBytesFile(external_file, 9999);
  std::error_code sym_ec;
  std::filesystem::create_symlink(external_file,
                                  scan_dir / "misc" / "external_link.bin",
                                  sym_ec);
  REQUIRE(!sym_ec);

  constexpr std::uint64_t kExpectedSnapshots = 100 + 50 + 25;  // 175
  constexpr std::uint64_t kExpectedAudit = 40 + 30;            // 70
  constexpr std::uint64_t kExpectedProfiles = 60 + 15;         // 75
  constexpr std::uint64_t kExpectedOther = 80 + 0;             // 80
  constexpr std::uint64_t kExpectedTotal = 400;
  constexpr std::size_t kExpectedFiles = 9;

  // Zero-budget edge case: must not divide by zero, never over_budget.
  {
    const prismd::StorageBudgetReport zero =
        prismd::ComputeStorageBudget(scan_dir, store, snapshots, 0ULL);
    REQUIRE(zero.budget_bytes == 0ULL);
    REQUIRE(zero.total_bytes == kExpectedTotal);
    REQUIRE(zero.snapshots_bytes == kExpectedSnapshots);
    REQUIRE(zero.audit_bytes == kExpectedAudit);
    REQUIRE(zero.profiles_bytes == kExpectedProfiles);
    REQUIRE(zero.other_bytes == kExpectedOther);
    REQUIRE(zero.profiles_bytes + zero.snapshots_bytes + zero.audit_bytes +
                zero.other_bytes ==
            zero.total_bytes);
    REQUIRE(zero.file_count == kExpectedFiles);
    REQUIRE(zero.profile_count == 2);
    REQUIRE(zero.snapshot_count == 3);
    REQUIRE(ApproxEqual(zero.utilization_pct, 0.0));
    REQUIRE(!zero.over_budget);
  }

  // Exact boundary: total_bytes == budget_bytes -> NOT over_budget, 100.00%.
  {
    const prismd::StorageBudgetReport exact =
        prismd::ComputeStorageBudget(scan_dir, store, snapshots, kExpectedTotal);
    REQUIRE(exact.total_bytes == kExpectedTotal);
    REQUIRE(ApproxEqual(exact.utilization_pct, 100.0));
    REQUIRE(!exact.over_budget);
  }

  // One byte over budget: budget_bytes == total_bytes - 1 -> over_budget == true.
  {
    const prismd::StorageBudgetReport over = prismd::ComputeStorageBudget(
        scan_dir, store, snapshots, kExpectedTotal - 1);
    REQUIRE(over.over_budget);
    REQUIRE(over.utilization_pct > 100.0);
    // 400 * 100 / 399 = 100.250626... -> rounds to 100.25
    REQUIRE(ApproxEqual(over.utilization_pct, 100.25));
  }

  // One byte under budget: budget_bytes == total_bytes + 1 -> over_budget == false.
  {
    const prismd::StorageBudgetReport under = prismd::ComputeStorageBudget(
        scan_dir, store, snapshots, kExpectedTotal + 1);
    REQUIRE(!under.over_budget);
    REQUIRE(under.utilization_pct < 100.0);
    // 400 * 100 / 401 = 99.750623... -> rounds to 99.75
    REQUIRE(ApproxEqual(under.utilization_pct, 99.75));
  }

  // Rounding check: 400 / 600 = 66.6666... -> 66.67.
  {
    const prismd::StorageBudgetReport two_thirds =
        prismd::ComputeStorageBudget(scan_dir, store, snapshots, 600ULL);
    REQUIRE(!two_thirds.over_budget);
    REQUIRE(ApproxEqual(two_thirds.utilization_pct, 66.67));
  }

  // Maximum uint64 budget boundary.
  {
    const std::uint64_t max_budget = std::numeric_limits<std::uint64_t>::max();
    const prismd::StorageBudgetReport huge =
        prismd::ComputeStorageBudget(scan_dir, store, snapshots, max_budget);
    REQUIRE(huge.budget_bytes == max_budget);
    REQUIRE(ApproxEqual(huge.utilization_pct, 0.0));
    REQUIRE(!huge.over_budget);
  }

  // Non-finite and negative utilization_pct sanitization in StorageBudgetToJson.
  {
    prismd::StorageBudgetReport nan_report;
    nan_report.utilization_pct = std::numeric_limits<double>::quiet_NaN();
    REQUIRE(prismd::StorageBudgetToJson(nan_report).find(
                "\"utilization_pct\":0.00") != std::string::npos);

    prismd::StorageBudgetReport inf_report;
    inf_report.utilization_pct = std::numeric_limits<double>::infinity();
    REQUIRE(prismd::StorageBudgetToJson(inf_report).find(
                "\"utilization_pct\":0.00") != std::string::npos);

    prismd::StorageBudgetReport neg_report;
    neg_report.utilization_pct = -42.5;
    REQUIRE(prismd::StorageBudgetToJson(neg_report).find(
                "\"utilization_pct\":0.00") != std::string::npos);
  }

  // Determinism check across repeated runs.
  {
    const prismd::StorageBudgetReport r1 =
        prismd::ComputeStorageBudget(scan_dir, store, snapshots, 350ULL);
    const prismd::StorageBudgetReport r2 =
        prismd::ComputeStorageBudget(scan_dir, store, snapshots, 350ULL);
    const std::string j1 = prismd::StorageBudgetToJson(r1);
    const std::string j2 = prismd::StorageBudgetToJson(r2);
    REQUIRE(j1 == j2);
    REQUIRE(j1.find("\"over_budget\":true") != std::string::npos);
    REQUIRE(j1.find("\"utilization_pct\":114.29") != std::string::npos);
  }
}

// ============================================================================
// 3. SnapshotRetention Hardening Tests
// ============================================================================

void TestSnapshotRetentionEmptyClampingAndDeterminism() {
  // Compile-time and runtime verification of retention clamping helper.
  static_assert(prismd::ClampSnapshotRetentionCount(0) ==
                prismd::kMinSnapshotRetentionCount);
  static_assert(prismd::ClampSnapshotRetentionCount(1) == 1);
  static_assert(prismd::ClampSnapshotRetentionCount(
                    prismd::kMaxSnapshotRetentionCount) ==
                prismd::kMaxSnapshotRetentionCount);
  static_assert(prismd::ClampSnapshotRetentionCount(
                    prismd::kMaxSnapshotRetentionCount + 1) ==
                prismd::kMaxSnapshotRetentionCount);
  static_assert(prismd::ClampSnapshotRetentionCount(
                    std::numeric_limits<std::size_t>::max()) ==
                prismd::kMaxSnapshotRetentionCount);

  TempDirGuard root(MakeTempDir("prismd_retention_edge"));
  prismd::ProfileStore store(root.path);
  prismd::SnapshotStore snapshots(root.path);

  // Empty store & unknown / unsafe profile IDs.
  const std::vector<std::string> empty_targets = {
      "",
      "prof-missing",
      "../escape",
      "bad/slash",
  };
  const std::vector<std::size_t> keep_values = {
      0, 1, 5, prismd::kMaxSnapshotRetentionCount,
      std::numeric_limits<std::size_t>::max(),
  };
  for (const std::string& pid : empty_targets) {
    for (const std::size_t keep : keep_values) {
      const prismd::RetentionPlan plan =
          prismd::PlanSnapshotRetention(snapshots, pid, keep);
      REQUIRE(plan.profile_id == pid);
      REQUIRE(plan.total_snapshots == 0);
      REQUIRE(plan.keep_count == 0);
      REQUIRE(plan.prune_count == 0);
      REQUIRE(plan.prune_snapshot_ids.empty());
    }
  }

  // Populate 5 snapshots for profile A and 2 snapshots for profile B.
  const prismd::ProfileRecord prof_a =
      store.CreateProfile("RetentionA", "anchor-a", "chromium");
  const prismd::ProfileRecord prof_b =
      store.CreateProfile("RetentionB", "anchor-b", "gecko");

  for (int i = 0; i < 5; ++i) {
    REQUIRE(snapshots.CreateSnapshot(prof_a, "a-" + std::to_string(i))
                .has_value());
  }
  for (int i = 0; i < 2; ++i) {
    REQUIRE(snapshots.CreateSnapshot(prof_b, "b-" + std::to_string(i))
                .has_value());
  }

  const std::vector<prismd::SnapshotRecord> listed_a =
      snapshots.ListSnapshots(prof_a.id);
  REQUIRE(listed_a.size() == 5);

  // keep_latest = 0 -> prune all 5 in exact oldest-first order.
  {
    const prismd::RetentionPlan plan =
        prismd::PlanSnapshotRetention(snapshots, prof_a.id, 0);
    REQUIRE(plan.profile_id == prof_a.id);
    REQUIRE(plan.total_snapshots == 5);
    REQUIRE(plan.keep_count == 0);
    REQUIRE(plan.prune_count == 5);
    REQUIRE(plan.prune_snapshot_ids.size() == 5);
    for (std::size_t i = 0; i < 5; ++i) {
      REQUIRE(plan.prune_snapshot_ids[i] == listed_a[i].snapshot_id);
    }
  }

  // keep_latest = 1 -> prune oldest 4, keep newest 1.
  {
    const prismd::RetentionPlan plan =
        prismd::PlanSnapshotRetention(snapshots, prof_a.id, 1);
    REQUIRE(plan.total_snapshots == 5);
    REQUIRE(plan.keep_count == 1);
    REQUIRE(plan.prune_count == 4);
    REQUIRE(plan.prune_snapshot_ids.size() == 4);
    for (std::size_t i = 0; i < 4; ++i) {
      REQUIRE(plan.prune_snapshot_ids[i] == listed_a[i].snapshot_id);
    }
  }

  // keep_latest = 3 -> prune oldest 2, keep newest 3.
  {
    const prismd::RetentionPlan plan =
        prismd::PlanSnapshotRetention(snapshots, prof_a.id, 3);
    REQUIRE(plan.total_snapshots == 5);
    REQUIRE(plan.keep_count == 3);
    REQUIRE(plan.prune_count == 2);
    REQUIRE(plan.prune_snapshot_ids.size() == 2);
    REQUIRE(plan.prune_snapshot_ids[0] == listed_a[0].snapshot_id);
    REQUIRE(plan.prune_snapshot_ids[1] == listed_a[1].snapshot_id);
  }

  // Exact match and clamping above total & above kMaxSnapshotRetentionCount.
  const std::vector<std::size_t> clamped_keeps = {
      5,
      6,
      prismd::kMaxSnapshotRetentionCount,
      prismd::kMaxSnapshotRetentionCount + 500,
      std::numeric_limits<std::size_t>::max(),
  };
  for (const std::size_t keep : clamped_keeps) {
    const prismd::RetentionPlan plan =
        prismd::PlanSnapshotRetention(snapshots, prof_a.id, keep);
    REQUIRE(plan.total_snapshots == 5);
    REQUIRE(plan.keep_count == 5);
    REQUIRE(plan.prune_count == 0);
    REQUIRE(plan.prune_snapshot_ids.empty());
  }

  // Profile isolation: prof_b has only its own 2 snapshots.
  {
    const prismd::RetentionPlan plan_b =
        prismd::PlanSnapshotRetention(snapshots, prof_b.id, 1);
    REQUIRE(plan_b.total_snapshots == 2);
    REQUIRE(plan_b.keep_count == 1);
    REQUIRE(plan_b.prune_count == 1);
    REQUIRE(plan_b.prune_snapshot_ids.size() == 1);
  }

  // Determinism across repeated calls.
  {
    const prismd::RetentionPlan p1 =
        prismd::PlanSnapshotRetention(snapshots, prof_a.id, 2);
    const prismd::RetentionPlan p2 =
        prismd::PlanSnapshotRetention(snapshots, prof_a.id, 2);
    REQUIRE(p1.profile_id == p2.profile_id);
    REQUIRE(p1.total_snapshots == p2.total_snapshots);
    REQUIRE(p1.keep_count == p2.keep_count);
    REQUIRE(p1.prune_count == p2.prune_count);
    REQUIRE(p1.prune_snapshot_ids == p2.prune_snapshot_ids);
  }
}

// ============================================================================
// 4. CollisionAudit Hardening Tests
// ============================================================================

void TestCollisionAuditEmptySingletonAndDeletedExclusion() {
  TempDirGuard root(MakeTempDir("prismd_collision_empty"));
  prismd::ProfileStore store(root.path);

  // Empty store.
  {
    const prismd::CollisionAuditReport report =
        prismd::AuditProfileCollisions(store);
    REQUIRE(report.total_profiles == 0);
    REQUIRE(report.duplicate_names == 0);
    REQUIRE(report.duplicate_anchors == 0);
    REQUIRE(report.uniqueness_score == 100);
    REQUIRE(report.findings.empty());
    REQUIRE(prismd::FormatCollisionAuditJson(report) ==
            "{\"total_profiles\":0,\"duplicate_names\":0,"
            "\"duplicate_anchors\":0,\"uniqueness_score\":100,"
            "\"findings\":[]}");
  }

  // Profiles that share name/anchor but are deleted must be ignored.
  const prismd::ProfileRecord p1 =
      store.CreateProfile("SharedName", "anchor-shared", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("SharedName", "anchor-shared", "gecko");
  REQUIRE(store.DeleteProfile(p1.id));
  REQUIRE(store.DeleteProfile(p2.id));

  {
    const prismd::CollisionAuditReport report =
        prismd::AuditProfileCollisions(store);
    REQUIRE(report.total_profiles == 0);
    REQUIRE(report.duplicate_names == 0);
    REQUIRE(report.duplicate_anchors == 0);
    REQUIRE(report.uniqueness_score == 100);
    REQUIRE(report.findings.empty());
  }

  // Singleton active fleet cannot collide.
  const prismd::ProfileRecord p3 =
      store.CreateProfile("SharedName", "anchor-shared", "chromium");
  REQUIRE(!p3.id.empty());
  {
    const prismd::CollisionAuditReport report =
        prismd::AuditProfileCollisions(store);
    REQUIRE(report.total_profiles == 1);
    REQUIRE(report.duplicate_names == 0);
    REQUIRE(report.duplicate_anchors == 0);
    REQUIRE(report.uniqueness_score == 100);
    REQUIRE(report.findings.empty());
  }

  // Distinct-case second active profile also does not collide.
  const prismd::ProfileRecord p4 =
      store.CreateProfile("sharedname", "ANCHOR-SHARED", "gecko");
  REQUIRE(!p4.id.empty());
  {
    const prismd::CollisionAuditReport report =
        prismd::AuditProfileCollisions(store);
    REQUIRE(report.total_profiles == 2);
    REQUIRE(report.duplicate_names == 0);
    REQUIRE(report.duplicate_anchors == 0);
    REQUIRE(report.uniqueness_score == 100);
    REQUIRE(report.findings.empty());
  }
}

void TestCollisionAuditDetectionScoringJsonAndDeterminism() {
  // Multi-way name & anchor collisions with exact scoring and ordering.
  {
    TempDirGuard root(MakeTempDir("prismd_collision_detect"));
    prismd::ProfileStore store(root.path);

    // Intentionally insert in reverse alphabetical order to verify std::map
    // deterministic lexicographical finding order.
    const prismd::ProfileRecord p1 =
        store.CreateProfile("Zeta", "anchor-z", "chromium");
    const prismd::ProfileRecord p2 =
        store.CreateProfile("Zeta", "anchor-a", "gecko");
    const prismd::ProfileRecord p3 =
        store.CreateProfile("Alpha", "anchor-z", "chromium");
    const prismd::ProfileRecord p4 =
        store.CreateProfile("Alpha", "anchor-z", "gecko");

    const prismd::CollisionAuditReport r1 = prismd::AuditProfileCollisions(store);
    const prismd::CollisionAuditReport r2 = prismd::AuditProfileCollisions(store);

    REQUIRE(r1.total_profiles == 4);
    REQUIRE(r1.duplicate_names == 2);
    REQUIRE(r1.duplicate_anchors == 2);
    // Score = 100 - (2 * 15) - (2 * 10) = 50.
    REQUIRE(r1.uniqueness_score == 50);

    REQUIRE(r1.findings.size() == 3);
    REQUIRE(r1.findings[0] ==
            "Duplicate profile name \"Alpha\" shared by 2 active profiles (" +
                p3.id + ", " + p4.id + ")");
    REQUIRE(r1.findings[1] ==
            "Duplicate profile name \"Zeta\" shared by 2 active profiles (" +
                p1.id + ", " + p2.id + ")");
    REQUIRE(r1.findings[2] ==
            "Duplicate anchor_id \"anchor-z\" assigned to 3 active profiles (" +
                p1.id + ", " + p3.id + ", " + p4.id + ")");

    // Determinism of both struct and JSON output.
    REQUIRE(r1.total_profiles == r2.total_profiles);
    REQUIRE(r1.duplicate_names == r2.duplicate_names);
    REQUIRE(r1.duplicate_anchors == r2.duplicate_anchors);
    REQUIRE(r1.uniqueness_score == r2.uniqueness_score);
    REQUIRE(r1.findings == r2.findings);

    const std::string j1 = prismd::FormatCollisionAuditJson(r1);
    const std::string j2 = prismd::FormatCollisionAuditJson(r2);
    REQUIRE(j1 == j2);
    REQUIRE(j1.find("\"uniqueness_score\":50") != std::string::npos);
  }

  // Records persisted with empty name & empty anchor_id are ignored for
  // collision grouping.
  {
    TempDirGuard root(MakeTempDir("prismd_collision_empty_fields"));
    const std::filesystem::path wal = root.path / "profiles.wal.tsv";
    {
      std::ofstream out(wal, std::ios::binary | std::ios::trunc);
      REQUIRE(out.good());
      out << "prof-empty-01\t\t\tchromium\t2026-01-01T00:00:00Z\t0\n";
      out << "prof-empty-02\t\t\tgecko\t2026-01-01T00:00:01Z\t0\n";
      REQUIRE(out.good());
    }
    prismd::ProfileStore store(root.path);
    const prismd::CollisionAuditReport report =
        prismd::AuditProfileCollisions(store);
    REQUIRE(report.total_profiles == 2);
    REQUIRE(report.duplicate_names == 0);
    REQUIRE(report.duplicate_anchors == 0);
    REQUIRE(report.uniqueness_score == 100);
    REQUIRE(report.findings.empty());
  }

  // Score floor clamping at 0 under heavy collisions.
  {
    TempDirGuard root(MakeTempDir("prismd_collision_clamp"));
    prismd::ProfileStore store(root.path);

    for (int i = 0; i < 10; ++i) {
      store.CreateProfile("Clone", "anchor-clone", "chromium");
    }

    const prismd::CollisionAuditReport report =
        prismd::AuditProfileCollisions(store);
    REQUIRE(report.total_profiles == 10);
    REQUIRE(report.duplicate_names == 9);
    REQUIRE(report.duplicate_anchors == 9);
    REQUIRE(report.uniqueness_score == 0);
    REQUIRE(report.findings.size() == 2);
  }

  // JSON escaping and score clamping in EscapeCollisionAuditJson /
  // FormatCollisionAuditJson.
  {
    std::string raw = "\"\\\b\f\n\r\t";
    raw.push_back('\0');
    raw.push_back(static_cast<char>(0x1f));
    raw.push_back(static_cast<char>(0x7f));
    const std::string escaped = prismd::EscapeCollisionAuditJson(raw);
    REQUIRE(escaped == "\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u001f\\u007f");

    prismd::CollisionAuditReport out_of_range;
    out_of_range.uniqueness_score = -50;
    REQUIRE(prismd::FormatCollisionAuditJson(out_of_range)
                .find("\"uniqueness_score\":0") != std::string::npos);

    out_of_range.uniqueness_score = 250;
    REQUIRE(prismd::FormatCollisionAuditJson(out_of_range)
                .find("\"uniqueness_score\":100") != std::string::npos);
  }
}

}  // namespace

int main() {
  TestLaunchPreflightReadyAndWarnings();
  TestLaunchPreflightBlockersControlCharsAndJsonEscaping();

  TestStorageBudgetEmptyMissingAndNonDirectory();
  TestStorageBudgetZeroBoundaryCategorizationAndDeterminism();

  TestSnapshotRetentionEmptyClampingAndDeterminism();

  TestCollisionAuditEmptySingletonAndDeletedExclusion();
  TestCollisionAuditDetectionScoringJsonAndDeterminism();

  std::cout << "{\"suite\":\"prismd_preflight_budget_and_retention_hardening\","
               "\"status\":\"PASS\"}\n";
  return 0;
}
