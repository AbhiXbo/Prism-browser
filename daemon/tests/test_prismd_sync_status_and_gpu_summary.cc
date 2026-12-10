// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Profile Sync Readiness Status Aggregator
// and Hardware Anchor GPU Vendor/Backend Summary Aggregator

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "anchor_gpu_summary.h"
#include "audit_ledger.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "profile_sync_status.h"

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
           ("prismd_ss_gpu_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestSyncStatusEmptyStore() {
  ScopedTempDir temp_dir("sync_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::FleetSyncStatus status =
      prismd::BuildFleetSyncStatus(store, snapshots, ledger);

  Require(status.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(status.sync_ready_count == 0,
          "empty store sync_ready_count should be 0");
  Require(status.needs_snapshot_count == 0,
          "empty store needs_snapshot_count should be 0");
  Require(status.total_snapshots == 0,
          "empty store total_snapshots should be 0");
  Require(status.recent_sync_audit_events == 0,
          "empty store recent_sync_audit_events should be 0");
  Require(std::fabs(status.sync_readiness_pct - 0.0) < 1e-9,
          "empty store sync_readiness_pct should be 0.0");
  Require(status.profiles.empty(), "empty store profiles should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"sync_ready_count":0,"needs_snapshot_count":0,"total_snapshots":0,"recent_sync_audit_events":0,"sync_readiness_pct":0.00,"profiles":[]})";
  Require(prismd::FleetSyncStatusToJson(status) == expected_json,
          "empty FleetSyncStatusToJson should match canonical JSON");
}

void TestSyncStatusProfileWithoutSnapshot() {
  ScopedTempDir temp_dir("sync_needs_snapshot");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord profile = store.CreateProfile(
      "NeedsSnapProfile", "real-windows11-rtx4070-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");

  const prismd::FleetSyncStatus status =
      prismd::BuildFleetSyncStatus(store, snapshots, ledger);

  Require(status.total_profiles == 1, "total_profiles should be 1");
  Require(status.sync_ready_count == 0, "sync_ready_count should be 0");
  Require(status.needs_snapshot_count == 1,
          "needs_snapshot_count should be 1");
  Require(status.total_snapshots == 0, "total_snapshots should be 0");
  Require(status.recent_sync_audit_events == 0,
          "recent_sync_audit_events should be 0");
  Require(std::fabs(status.sync_readiness_pct - 0.0) < 1e-9,
          "sync_readiness_pct should be 0.0");
  Require(status.profiles.size() == 1, "profiles should contain 1 entry");

  const prismd::ProfileSyncStatusEntry& entry = status.profiles[0];
  Require(entry.profile_id == profile.id, "entry profile_id should match");
  Require(entry.name == "NeedsSnapProfile", "entry name should match");
  Require(entry.snapshot_count == 0, "entry snapshot_count should be 0");
  Require(!entry.has_snapshot, "entry has_snapshot should be false");
  Require(!entry.has_proxy, "entry has_proxy should be false");
  Require(!entry.sync_ready, "entry sync_ready should be false");
  Require(entry.reason == "needs_snapshot",
          "entry reason should be needs_snapshot");

  const std::string expected_json =
      R"({"total_profiles":1,"sync_ready_count":0,"needs_snapshot_count":1,"total_snapshots":0,"recent_sync_audit_events":0,"sync_readiness_pct":0.00,"profiles":[{"profile_id":")" +
      profile.id +
      R"(","name":"NeedsSnapProfile","snapshot_count":0,"has_snapshot":false,"has_proxy":false,"sync_ready":false,"reason":"needs_snapshot"}]})";
  Require(prismd::FleetSyncStatusToJson(status) == expected_json,
          "needs-snapshot FleetSyncStatusToJson should match canonical JSON");
}

void TestSyncStatusProfileWithSnapshot() {
  ScopedTempDir temp_dir("sync_ready");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord profile = store.CreateProfile(
      "ReadySyncProfile", "real-windows11-rtx4070-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");
  Require(snapshots.CreateSnapshot(profile, "baseline").has_value(),
          "creating baseline snapshot should succeed");

  const prismd::FleetSyncStatus status =
      prismd::BuildFleetSyncStatus(store, snapshots, ledger);

  Require(status.total_profiles == 1, "total_profiles should be 1");
  Require(status.sync_ready_count == 1, "sync_ready_count should be 1");
  Require(status.needs_snapshot_count == 0,
          "needs_snapshot_count should be 0");
  Require(status.total_snapshots == 1, "total_snapshots should be 1");
  Require(std::fabs(status.sync_readiness_pct - 100.0) < 1e-9,
          "sync_readiness_pct should be 100.0");
  Require(status.profiles.size() == 1, "profiles should contain 1 entry");

  const prismd::ProfileSyncStatusEntry& entry = status.profiles[0];
  Require(entry.profile_id == profile.id, "entry profile_id should match");
  Require(entry.name == "ReadySyncProfile", "entry name should match");
  Require(entry.snapshot_count == 1, "entry snapshot_count should be 1");
  Require(entry.has_snapshot, "entry has_snapshot should be true");
  Require(!entry.has_proxy, "entry has_proxy should be false");
  Require(entry.sync_ready, "entry sync_ready should be true");
  Require(entry.reason == "ready", "entry reason should be ready");

  const std::string expected_json =
      R"({"total_profiles":1,"sync_ready_count":1,"needs_snapshot_count":0,"total_snapshots":1,"recent_sync_audit_events":0,"sync_readiness_pct":100.00,"profiles":[{"profile_id":")" +
      profile.id +
      R"(","name":"ReadySyncProfile","snapshot_count":1,"has_snapshot":true,"has_proxy":false,"sync_ready":true,"reason":"ready"}]})";
  Require(prismd::FleetSyncStatusToJson(status) == expected_json,
          "sync-ready FleetSyncStatusToJson should match canonical JSON");
}

void TestSyncStatusMixedFleetAndAuditEvents() {
  ScopedTempDir temp_dir("sync_mixed_audit");
  const std::filesystem::path profiles_dir = temp_dir.path / "profiles";
  std::filesystem::create_directories(profiles_dir);

  // Seed a WAL record with an explicitly empty anchor_id to exercise the
  // "missing_anchor" branch (CreateProfile fills a default anchor when empty).
  {
    std::ofstream wal_out(profiles_dir / "profiles.wal.tsv",
                          std::ios::out | std::ios::binary);
    Require(wal_out.is_open(), "should create seeded profiles.wal.tsv");
    wal_out << "prof-noanchor01\tGammaNoAnchor\t\tgecko\t2026-12-07T00:00:00Z\t0\n";
  }

  prismd::ProfileStore store(profiles_dir);
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const auto p_no_anchor_opt = store.GetProfile("prof-noanchor01");
  Require(p_no_anchor_opt.has_value() && p_no_anchor_opt->anchor_id.empty(),
          "seeded profile should load with empty anchor_id");

  // 1. Ready profile with 2 snapshots.
  const prismd::ProfileRecord p_ready = store.CreateProfile(
      "AlphaReady", "real-windows11-rtx4070-us", "chromium");
  // 2. Profile needing snapshot.
  const prismd::ProfileRecord p_needs_snap =
      store.CreateProfile("BetaNoSnap", "real-macos15-m3pro-us", "chromium");
  // 3. Deleted profile (excluded from counts and output even with snapshot).
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeltaDeleted", "real-windows11-rtx4070-us", "chromium");

  Require(!p_ready.id.empty() && !p_needs_snap.id.empty() &&
              !p_deleted.id.empty(),
          "all created profiles should have non-empty ids");

  Require(snapshots.CreateSnapshot(p_ready, "snap-1").has_value(),
          "first snapshot for p_ready should succeed");
  Require(snapshots.CreateSnapshot(p_ready, "snap-2").has_value(),
          "second snapshot for p_ready should succeed");
  Require(snapshots.CreateSnapshot(*p_no_anchor_opt, "snap-no-anchor")
              .has_value(),
          "snapshot for seeded empty-anchor profile should succeed");
  Require(snapshots.CreateSnapshot(p_deleted, "snap-deleted").has_value(),
          "snapshot for p_deleted should succeed");
  Require(store.DeleteProfile(p_deleted.id), "deleting p_deleted should pass");

  // Append 5 sync-classified audit events (mixed case) and 3 non-sync events.
  ledger.Append("profile.created", "id=" + p_ready.id);
  ledger.Append("profile.sync.completed", "id=" + p_ready.id);
  ledger.Append("SNAPSHOT.CREATED", "id=" + p_ready.id);
  ledger.Append("proxy.relay.started", "port=18201");
  ledger.Append("bundle.export", "count=1");
  ledger.Append("profile.import", "source=vault");
  ledger.Append("vault.Backup.verified", "ok=true");
  ledger.Append("audit.verified", "chain=valid");

  const prismd::FleetSyncStatus status =
      prismd::BuildFleetSyncStatus(store, snapshots, ledger);

  Require(status.total_profiles == 3,
          "total_profiles should exclude deleted profile");
  Require(status.sync_ready_count == 1, "sync_ready_count should be 1");
  Require(status.needs_snapshot_count == 1,
          "needs_snapshot_count should be 1");
  Require(status.total_snapshots == 3,
          "total_snapshots should sum active profile snapshots (2 + 0 + 1)");
  Require(status.recent_sync_audit_events == 5,
          "recent_sync_audit_events should count all 5 sync-related events");
  Require(std::fabs(status.sync_readiness_pct - (100.0 / 3.0)) < 1e-6,
          "sync_readiness_pct should be 33.3333...");
  Require(status.profiles.size() == 3, "profiles should contain 3 entries");

  // Verify lexicographical sorting by profile_id.
  for (std::size_t i = 1; i < status.profiles.size(); ++i) {
    Require(status.profiles[i - 1].profile_id < status.profiles[i].profile_id,
            "profiles must be sorted lexicographically by profile_id");
  }

  bool saw_ready = false;
  bool saw_needs_snap = false;
  bool saw_missing_anchor = false;
  for (const auto& entry : status.profiles) {
    Require(entry.profile_id != p_deleted.id,
            "deleted profile must not appear in status.profiles");
    if (entry.profile_id == p_ready.id) {
      saw_ready = true;
      Require(entry.snapshot_count == 2 && entry.has_snapshot &&
                  entry.sync_ready && entry.reason == "ready",
              "p_ready entry should be ready with 2 snapshots");
    } else if (entry.profile_id == p_needs_snap.id) {
      saw_needs_snap = true;
      Require(entry.snapshot_count == 0 && !entry.has_snapshot &&
                  !entry.sync_ready && entry.reason == "needs_snapshot",
              "p_needs_snap entry should require a snapshot");
    } else if (entry.profile_id == p_no_anchor_opt->id) {
      saw_missing_anchor = true;
      Require(entry.snapshot_count == 1 && entry.has_snapshot &&
                  !entry.sync_ready && entry.reason == "missing_anchor",
              "p_no_anchor entry should report missing_anchor");
    }
  }
  Require(saw_ready && saw_needs_snap && saw_missing_anchor,
          "all three active profiles must be accounted for");

  const std::string json = prismd::FleetSyncStatusToJson(status);
  Require(json.find(R"("total_profiles":3,"sync_ready_count":1,"needs_snapshot_count":1,"total_snapshots":3,"recent_sync_audit_events":5,"sync_readiness_pct":33.33)") !=
              std::string::npos,
          "mixed FleetSyncStatusToJson should include expected header counts");
  Require(json.find(R"("reason":"missing_anchor")") != std::string::npos,
          "mixed FleetSyncStatusToJson should include missing_anchor reason");
}

void TestSyncStatusJsonEscapingAndNonFinite() {
  prismd::FleetSyncStatus custom{};
  custom.total_profiles = 1;
  custom.sync_ready_count = 0;
  custom.needs_snapshot_count = 1;
  custom.total_snapshots = 0;
  custom.recent_sync_audit_events = 2;
  custom.sync_readiness_pct = std::numeric_limits<double>::quiet_NaN();

  prismd::ProfileSyncStatusEntry entry{};
  entry.profile_id = "prof\"\\1";
  entry.name = "Name\b\f\n\r\t";
  entry.name.push_back('\x07');
  entry.snapshot_count = 0;
  entry.has_snapshot = false;
  entry.has_proxy = true;
  entry.sync_ready = false;
  entry.reason = "needs\"snapshot";
  custom.profiles.push_back(entry);

  const std::string expected_json =
      R"({"total_profiles":1,"sync_ready_count":0,"needs_snapshot_count":1,"total_snapshots":0,"recent_sync_audit_events":2,"sync_readiness_pct":0.00,"profiles":[{"profile_id":"prof\"\\1","name":"Name\b\f\n\r\t\u0007","snapshot_count":0,"has_snapshot":false,"has_proxy":true,"sync_ready":false,"reason":"needs\"snapshot"}]})";
  Require(prismd::FleetSyncStatusToJson(custom) == expected_json,
          "FleetSyncStatusToJson must escape special chars and clamp "
          "non-finite sync_readiness_pct to 0.00");
}

void TestAnchorGpuSummaryEmpty() {
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prism::daemon::AnchorGpuSummary summary =
      prism::daemon::BuildAnchorGpuSummary(empty_anchors);

  Require(summary.total_anchors == 0, "empty total_anchors should be 0");
  Require(summary.unique_gpu_vendors == 0,
          "empty unique_gpu_vendors should be 0");
  Require(summary.unique_backends == 0, "empty unique_backends should be 0");
  Require(summary.by_vendor.empty(), "empty by_vendor should be empty");
  Require(summary.by_backend.empty(), "empty by_backend should be empty");

  const std::string expected_json =
      R"({"total_anchors":0,"unique_gpu_vendors":0,"unique_backends":0,"by_vendor":[],"by_backend":[]})";
  Require(prism::daemon::AnchorGpuSummaryToJson(summary) == expected_json,
          "empty AnchorGpuSummaryToJson should match canonical JSON");
}

void TestAnchorGpuSummarySyntheticVendorsAndBackends() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"win-rtx4070", "windows",
       "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0)",
       "America/New_York"},
      {"linux-quadro", "linux", "NVIDIA Quadro RTX 5000 Vulkan", "UTC"},
      {"win-radeon", "windows",
       "ANGLE (AMD, AMD Radeon RX 7800 XT Direct3D12 vs_6_0 ps_6_0)",
       "Europe/Berlin"},
      {"win-iris", "windows",
       "ANGLE (Intel, Intel(R) Iris(R) Xe Graphics Direct3D11 vs_5_0 ps_5_0)",
       "America/Chicago"},
      {"mac-m3pro", "macos",
       "ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)",
       "America/Los_Angeles"},
      {"android-adreno", "android", "Qualcomm Adreno (TM) 750 OpenGL ES 3.2",
       "Asia/Tokyo"},
      {"android-mali", "android", "ARM Mali-G720 Vulkan", "Europe/London"},
      {"headless-sw", "linux", "Google SwiftShader", "UTC"},
  };

  const prism::daemon::AnchorGpuSummary summary =
      prism::daemon::BuildAnchorGpuSummary(anchors);

  Require(summary.total_anchors == 8, "synthetic total_anchors should be 8");
  Require(summary.unique_gpu_vendors == 7,
          "synthetic unique_gpu_vendors should be 7");
  Require(summary.unique_backends == 6,
          "synthetic unique_backends should be 6");

  // Verify vendor bucket order (count descending, then name ascending) and %.
  Require(summary.by_vendor.size() == 7, "by_vendor should have 7 buckets");
  Require(summary.by_vendor[0].name == "NVIDIA" &&
              summary.by_vendor[0].count == 2 &&
              std::fabs(summary.by_vendor[0].percentage - 25.0) < 1e-9,
          "NVIDIA bucket should be first with count 2 (25%)");
  Require(summary.by_vendor[1].name == "AMD" &&
              summary.by_vendor[1].count == 1 &&
              std::fabs(summary.by_vendor[1].percentage - 12.5) < 1e-9,
          "AMD bucket should be second with count 1 (12.5%)");
  Require(summary.by_vendor[2].name == "ARM/Mali" &&
              summary.by_vendor[2].count == 1,
          "ARM/Mali bucket should be third with count 1");
  Require(summary.by_vendor[3].name == "Apple" &&
              summary.by_vendor[3].count == 1,
          "Apple bucket should be fourth with count 1");
  Require(summary.by_vendor[4].name == "Intel" &&
              summary.by_vendor[4].count == 1,
          "Intel bucket should be fifth with count 1");
  Require(summary.by_vendor[5].name == "Other" &&
              summary.by_vendor[5].count == 1,
          "Other bucket should be sixth with count 1");
  Require(summary.by_vendor[6].name == "Qualcomm/Adreno" &&
              summary.by_vendor[6].count == 1,
          "Qualcomm/Adreno bucket should be seventh with count 1");

  // Verify backend bucket order (count descending, then name ascending) and %.
  Require(summary.by_backend.size() == 6, "by_backend should have 6 buckets");
  Require(summary.by_backend[0].name == "Direct3D11" &&
              summary.by_backend[0].count == 2 &&
              std::fabs(summary.by_backend[0].percentage - 25.0) < 1e-9,
          "Direct3D11 backend should be first with count 2 (25%)");
  Require(summary.by_backend[1].name == "Vulkan" &&
              summary.by_backend[1].count == 2 &&
              std::fabs(summary.by_backend[1].percentage - 25.0) < 1e-9,
          "Vulkan backend should be second with count 2 (25%)");
  Require(summary.by_backend[2].name == "Direct3D12" &&
              summary.by_backend[2].count == 1,
          "Direct3D12 backend should be third with count 1");
  Require(summary.by_backend[3].name == "Metal" &&
              summary.by_backend[3].count == 1,
          "Metal backend should be fourth with count 1");
  Require(summary.by_backend[4].name == "OpenGL ES" &&
              summary.by_backend[4].count == 1,
          "OpenGL ES backend should be fifth with count 1");
  Require(summary.by_backend[5].name == "Software" &&
              summary.by_backend[5].count == 1,
          "Software backend should be sixth with count 1");

  const std::string expected_json =
      R"({"total_anchors":8,"unique_gpu_vendors":7,"unique_backends":6,"by_vendor":[{"name":"NVIDIA","count":2,"percentage":25.00},{"name":"AMD","count":1,"percentage":12.50},{"name":"ARM/Mali","count":1,"percentage":12.50},{"name":"Apple","count":1,"percentage":12.50},{"name":"Intel","count":1,"percentage":12.50},{"name":"Other","count":1,"percentage":12.50},{"name":"Qualcomm/Adreno","count":1,"percentage":12.50}],"by_backend":[{"name":"Direct3D11","count":2,"percentage":25.00},{"name":"Vulkan","count":2,"percentage":25.00},{"name":"Direct3D12","count":1,"percentage":12.50},{"name":"Metal","count":1,"percentage":12.50},{"name":"OpenGL ES","count":1,"percentage":12.50},{"name":"Software","count":1,"percentage":12.50}]})";
  Require(prism::daemon::AnchorGpuSummaryToJson(summary) == expected_json,
          "synthetic AnchorGpuSummaryToJson should match canonical JSON");
}

void TestAnchorGpuSummaryBuiltinAnchors() {
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors should load built-in capture samples");

  const prism::daemon::AnchorGpuSummary summary =
      prism::daemon::BuildAnchorGpuSummary(anchors);

  Require(summary.total_anchors == anchors.size(),
          "builtin total_anchors should match loaded sample count");
  Require(summary.unique_gpu_vendors >= 1 &&
              summary.unique_gpu_vendors == summary.by_vendor.size(),
          "builtin unique_gpu_vendors should match by_vendor size");
  Require(summary.unique_backends >= 1 &&
              summary.unique_backends == summary.by_backend.size(),
          "builtin unique_backends should match by_backend size");

  std::size_t vendor_sum = 0;
  double vendor_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_vendor.size(); ++i) {
    const auto& b = summary.by_vendor[i];
    Require(!b.name.empty() && b.count > 0,
            "vendor bucket should have non-empty name and positive count");
    vendor_sum += b.count;
    vendor_pct_sum += b.percentage;
    if (i > 0) {
      const auto& prev = summary.by_vendor[i - 1];
      Require(prev.count > b.count ||
                  (prev.count == b.count && prev.name < b.name),
              "by_vendor buckets should be sorted by count desc, name asc");
    }
  }
  Require(vendor_sum == summary.total_anchors,
          "by_vendor counts must sum to total_anchors");
  Require(std::fabs(vendor_pct_sum - 100.0) < 1e-6,
          "by_vendor percentages must sum to 100.0");

  std::size_t backend_sum = 0;
  double backend_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_backend.size(); ++i) {
    const auto& b = summary.by_backend[i];
    Require(!b.name.empty() && b.count > 0,
            "backend bucket should have non-empty name and positive count");
    backend_sum += b.count;
    backend_pct_sum += b.percentage;
    if (i > 0) {
      const auto& prev = summary.by_backend[i - 1];
      Require(prev.count > b.count ||
                  (prev.count == b.count && prev.name < b.name),
              "by_backend buckets should be sorted by count desc, name asc");
    }
  }
  Require(backend_sum == summary.total_anchors,
          "by_backend counts must sum to total_anchors");
  Require(std::fabs(backend_pct_sum - 100.0) < 1e-6,
          "by_backend percentages must sum to 100.0");

  const std::string json = prism::daemon::AnchorGpuSummaryToJson(summary);
  Require(json.find(R"({"total_anchors":)" +
                    std::to_string(summary.total_anchors)) == 0,
          "builtin AnchorGpuSummaryToJson should start with total_anchors");
  Require(json.find(R"("by_vendor":[)") != std::string::npos &&
              json.find(R"("by_backend":[)") != std::string::npos,
          "builtin AnchorGpuSummaryToJson should include vendor and backend "
          "arrays");
}

void TestAnchorGpuSummaryJsonEscapingAndNonFinite() {
  prism::daemon::AnchorGpuSummary custom{};
  custom.total_anchors = 1;
  custom.unique_gpu_vendors = 1;
  custom.unique_backends = 1;

  prism::daemon::AnchorGpuBucket vendor_bucket{};
  vendor_bucket.name = "GPU\"\\Vendor\b\f\n\r\t";
  vendor_bucket.name.push_back('\x07');
  vendor_bucket.count = 1;
  vendor_bucket.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.by_vendor.push_back(vendor_bucket);

  prism::daemon::AnchorGpuBucket backend_bucket{};
  backend_bucket.name = "Backend\"1";
  backend_bucket.count = 1;
  backend_bucket.percentage = std::numeric_limits<double>::infinity();
  custom.by_backend.push_back(backend_bucket);

  const std::string expected_json =
      R"({"total_anchors":1,"unique_gpu_vendors":1,"unique_backends":1,"by_vendor":[{"name":"GPU\"\\Vendor\b\f\n\r\t\u0007","count":1,"percentage":0.00}],"by_backend":[{"name":"Backend\"1","count":1,"percentage":0.00}]})";
  Require(prism::daemon::AnchorGpuSummaryToJson(custom) == expected_json,
          "AnchorGpuSummaryToJson must escape special chars and clamp "
          "non-finite percentages to 0.00");
}

}  // namespace

int main() {
  TestSyncStatusEmptyStore();
  TestSyncStatusProfileWithoutSnapshot();
  TestSyncStatusProfileWithSnapshot();
  TestSyncStatusMixedFleetAndAuditEvents();
  TestSyncStatusJsonEscapingAndNonFinite();

  TestAnchorGpuSummaryEmpty();
  TestAnchorGpuSummarySyntheticVendorsAndBackends();
  TestAnchorGpuSummaryBuiltinAnchors();
  TestAnchorGpuSummaryJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_sync_status_and_gpu_summary","status":"PASS"})"
            << "\n";
  return 0;
}
