// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Profile Sync Readiness Status
// Aggregator and Hardware Anchor GPU Vendor/Backend Summary Aggregator

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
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
           ("prismd_ss_gpu_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void RequireNoRawControlChars(const std::string& json, const char* context) {
  for (const char ch : json) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U) {
      std::cerr << "FAIL: raw control byte 0x" << std::hex
                << static_cast<unsigned int>(uch) << std::dec << " in "
                << context << "\n";
      std::exit(1);
    }
  }
}

void RequireBoundedPct(double pct, const char* context) {
  if (!std::isfinite(pct) || pct < 0.0 || pct > 100.0) {
    std::cerr << "FAIL: out-of-bounds percentage (" << pct << ") in "
              << context << "\n";
    std::exit(1);
  }
}

void TestEmptyStoresAndAllDeletedFleet() {
  ScopedTempDir temp_dir("empty_and_deleted");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  // 1. Completely empty stores.
  const prismd::FleetSyncStatus empty_status =
      prismd::BuildFleetSyncStatus(store, snapshots, ledger);
  Require(empty_status.total_profiles == 0,
          "empty store total_profiles must be 0");
  Require(empty_status.sync_ready_count == 0,
          "empty store sync_ready_count must be 0");
  Require(empty_status.needs_snapshot_count == 0,
          "empty store needs_snapshot_count must be 0");
  Require(empty_status.total_snapshots == 0,
          "empty store total_snapshots must be 0");
  Require(empty_status.recent_sync_audit_events == 0,
          "empty store recent_sync_audit_events must be 0");
  RequireBoundedPct(empty_status.sync_readiness_pct, "empty store");
  Require(std::fabs(empty_status.sync_readiness_pct - 0.0) < 1e-9,
          "empty store sync_readiness_pct must be 0.0");
  Require(empty_status.profiles.empty(), "empty store profiles must be empty");

  const std::string expected_empty_sync_json =
      R"({"total_profiles":0,"sync_ready_count":0,"needs_snapshot_count":0,"total_snapshots":0,"recent_sync_audit_events":0,"sync_readiness_pct":0.00,"profiles":[]})";
  Require(prismd::FleetSyncStatusToJson(empty_status) ==
              expected_empty_sync_json,
          "empty FleetSyncStatusToJson must match canonical JSON");

  // 2. Fleet where every profile is deleted (even with snapshots) acts empty.
  const prismd::ProfileRecord p1 =
      store.CreateProfile("DeletedOne", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("DeletedTwo", "real-macos15-m3pro-us", "gecko");
  Require(snapshots.CreateSnapshot(p1, "snap-del-1").has_value(),
          "snapshot creation for p1 must succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-del-2").has_value(),
          "snapshot creation for p2 must succeed");
  Require(store.DeleteProfile(p1.id), "deleting p1 must succeed");
  Require(store.DeleteProfile(p2.id), "deleting p2 must succeed");

  const prismd::FleetSyncStatus all_deleted_status =
      prismd::BuildFleetSyncStatus(store, snapshots, ledger);
  Require(all_deleted_status.total_profiles == 0,
          "all-deleted total_profiles must be 0");
  Require(all_deleted_status.sync_ready_count == 0,
          "all-deleted sync_ready_count must be 0");
  Require(all_deleted_status.needs_snapshot_count == 0,
          "all-deleted needs_snapshot_count must be 0");
  Require(all_deleted_status.total_snapshots == 0,
          "all-deleted total_snapshots must exclude deleted profile snapshots");
  RequireBoundedPct(all_deleted_status.sync_readiness_pct, "all-deleted fleet");
  Require(std::fabs(all_deleted_status.sync_readiness_pct - 0.0) < 1e-9,
          "all-deleted sync_readiness_pct must be 0.0");
  Require(all_deleted_status.profiles.empty(),
          "all-deleted profiles vector must be empty");
  Require(prismd::FleetSyncStatusToJson(all_deleted_status) ==
              expected_empty_sync_json,
          "all-deleted FleetSyncStatusToJson must match empty canonical JSON");

  // 3. Empty anchor list for GPU summary.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prism::daemon::AnchorGpuSummary empty_gpu =
      prism::daemon::BuildAnchorGpuSummary(empty_anchors);
  Require(empty_gpu.total_anchors == 0, "empty GPU total_anchors must be 0");
  Require(empty_gpu.unique_gpu_vendors == 0,
          "empty GPU unique_gpu_vendors must be 0");
  Require(empty_gpu.unique_backends == 0,
          "empty GPU unique_backends must be 0");
  Require(empty_gpu.by_vendor.empty(), "empty GPU by_vendor must be empty");
  Require(empty_gpu.by_backend.empty(), "empty GPU by_backend must be empty");
  Require(
      prism::daemon::AnchorGpuSummaryToJson(empty_gpu) ==
          R"({"total_anchors":0,"unique_gpu_vendors":0,"unique_backends":0,"by_vendor":[],"by_backend":[]})",
      "empty AnchorGpuSummaryToJson must match canonical JSON");
}

void TestSyncStatusPopulatedPrecedenceAndAuditWindow() {
  ScopedTempDir temp_dir("sync_populated_window");
  const std::filesystem::path profiles_dir = temp_dir.path / "profiles";
  std::filesystem::create_directories(profiles_dir);

  // Seed WAL entries in non-sorted profile_id order to verify sorting and
  // empty-anchor precedence rules:
  // - prof-z-noanchor-nosnap: no snapshot AND empty anchor -> "needs_snapshot"
  // - prof-m-noanchor-snap:   has snapshot AND empty anchor -> "missing_anchor"
  // - prof-a-ready-multi:     3 snapshots AND valid anchor  -> "ready"
  // - prof-b-ready-single:    1 snapshot AND valid anchor   -> "ready"
  // - prof-c-nosnap:          0 snapshots AND valid anchor  -> "needs_snapshot"
  {
    std::ofstream wal_out(profiles_dir / "profiles.wal.tsv",
                          std::ios::out | std::ios::binary);
    Require(wal_out.is_open(), "seeded profiles.wal.tsv must open");
    wal_out << "prof-z-noanchor-nosnap\tNoAnchorNoSnap\t\tchromium\t2026-12-08T00:00:00Z\t0\n";
    wal_out << "prof-m-noanchor-snap\tNoAnchorWithSnap\t\tgecko\t2026-12-08T00:00:01Z\t0\n";
    wal_out << "prof-c-nosnap\tValidAnchorNoSnap\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:02Z\t0\n";
    wal_out << "prof-b-ready-single\tReadySingle\treal-macos15-m3pro-us\tchromium\t2026-12-08T00:00:03Z\t0\n";
    wal_out << "prof-a-ready-multi\tReadyMulti\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:04Z\t0\n";
  }

  prismd::ProfileStore store(profiles_dir);
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const auto p_m = store.GetProfile("prof-m-noanchor-snap");
  const auto p_a = store.GetProfile("prof-a-ready-multi");
  const auto p_b = store.GetProfile("prof-b-ready-single");
  Require(p_m.has_value() && p_a.has_value() && p_b.has_value(),
          "seeded profiles must load from WAL");

  Require(snapshots.CreateSnapshot(*p_m, "m-snap-1").has_value(),
          "snapshot for prof-m must succeed");
  Require(snapshots.CreateSnapshot(*p_a, "a-snap-1").has_value(),
          "first snapshot for prof-a must succeed");
  Require(snapshots.CreateSnapshot(*p_a, "a-snap-2").has_value(),
          "second snapshot for prof-a must succeed");
  Require(snapshots.CreateSnapshot(*p_a, "a-snap-3").has_value(),
          "third snapshot for prof-a must succeed");
  Require(snapshots.CreateSnapshot(*p_b, "b-snap-1").has_value(),
          "snapshot for prof-b must succeed");

  // Exercise the 100-entry recent audit tail window:
  // Append 25 sync events, then 80 non-sync events, then 15 sync events (120
  // total). Only the last 100 entries are inspected: 5 from the first block +
  // 15 from the last block = 20 recent sync audit events.
  for (int i = 0; i < 25; ++i) {
    ledger.Append("OLD_SYNC_EVENT", "seq=" + std::to_string(i));
  }
  for (int i = 0; i < 80; ++i) {
    ledger.Append("proxy.relay.ping", "seq=" + std::to_string(i));
  }
  const std::vector<std::string> sync_variants = {
      "profile.Sync.ok",    "SNAPSHOT.verified", "vault.ExPoRt.done",
      "bundle.IMPORT.ok",   "daily.Backup.run",
  };
  for (int i = 0; i < 15; ++i) {
    ledger.Append(sync_variants[static_cast<std::size_t>(i) %
                                sync_variants.size()],
                  "tail=" + std::to_string(i));
  }

  const prismd::FleetSyncStatus status =
      prismd::BuildFleetSyncStatus(store, snapshots, ledger);

  Require(status.total_profiles == 5, "total_profiles must be 5");
  Require(status.sync_ready_count == 2, "sync_ready_count must be 2");
  Require(status.needs_snapshot_count == 2,
          "needs_snapshot_count must be 2 (including empty-anchor without snap)");
  Require(status.sync_ready_count + status.needs_snapshot_count <
              status.total_profiles,
          "ready + needs_snapshot must be strictly less than total when "
          "missing_anchor exists");
  Require(status.total_snapshots == 5,
          "total_snapshots must equal 1 + 3 + 1 = 5");
  Require(status.recent_sync_audit_events == 20,
          "recent_sync_audit_events must respect 100-event tail window (20)");
  RequireBoundedPct(status.sync_readiness_pct, "populated fleet");
  Require(std::fabs(status.sync_readiness_pct - 40.0) < 1e-9,
          "sync_readiness_pct must be 40.0 (2/5)");

  // Exact sorted order by profile_id.
  Require(status.profiles.size() == 5, "profiles must have 5 entries");
  Require(status.profiles[0].profile_id == "prof-a-ready-multi" &&
              status.profiles[0].snapshot_count == 3 &&
              status.profiles[0].sync_ready &&
              status.profiles[0].reason == "ready",
          "index 0 must be prof-a-ready-multi (ready, 3 snapshots)");
  Require(status.profiles[1].profile_id == "prof-b-ready-single" &&
              status.profiles[1].snapshot_count == 1 &&
              status.profiles[1].sync_ready &&
              status.profiles[1].reason == "ready",
          "index 1 must be prof-b-ready-single (ready, 1 snapshot)");
  Require(status.profiles[2].profile_id == "prof-c-nosnap" &&
              status.profiles[2].snapshot_count == 0 &&
              !status.profiles[2].has_snapshot &&
              !status.profiles[2].sync_ready &&
              status.profiles[2].reason == "needs_snapshot",
          "index 2 must be prof-c-nosnap (needs_snapshot)");
  Require(status.profiles[3].profile_id == "prof-m-noanchor-snap" &&
              status.profiles[3].snapshot_count == 1 &&
              status.profiles[3].has_snapshot &&
              !status.profiles[3].sync_ready &&
              status.profiles[3].reason == "missing_anchor",
          "index 3 must be prof-m-noanchor-snap (missing_anchor)");
  Require(status.profiles[4].profile_id == "prof-z-noanchor-nosnap" &&
              status.profiles[4].snapshot_count == 0 &&
              !status.profiles[4].has_snapshot &&
              !status.profiles[4].sync_ready &&
              status.profiles[4].reason == "needs_snapshot",
          "index 4 must be prof-z-noanchor-nosnap (needs_snapshot precedes "
          "missing_anchor)");

  const std::string json = prismd::FleetSyncStatusToJson(status);
  RequireNoRawControlChars(json, "populated FleetSyncStatusToJson");
  Require(json.find(R"("sync_readiness_pct":40.00)") != std::string::npos,
          "populated FleetSyncStatusToJson must format 40.00");
}

void TestGpuSummaryClassificationWordBoundariesAndAllBranches() {
  // Exercise every vendor branch, every backend branch, empty strings, case
  // insensitivity, and false-positive word-boundary guards ("dramatic" has
  // "ati", "ramdisk" has "amd", "warmup" has "arm", "goggles" has "gles").
  const std::vector<prismd::AnchorSummary> anchors = {
      {"a01", "windows", "GeForce GTX 1660 D3D11", "UTC"},
      {"a02", "windows", "Quadro P4000 Direct3D12", "UTC"},
      {"a03", "windows", "NVIDIA RTX 4090 d3d9", "UTC"},
      {"a04", "linux", "ATI Mobility FireGL OpenGL 4.6", "UTC"},
      {"a05", "linux", "AMD RDNA3 WebGPU", "UTC"},
      {"a06", "windows", "Intel UHD Graphics 770 Direct3D9", "UTC"},
      {"a07", "windows", "Iris Plus Graphics Vulkan", "UTC"},
      {"a08", "macos", "Apple M4 Max Metal", "UTC"},
      {"a09", "android", "Adreno 740 GLES 3.2", "UTC"},
      {"a10", "android", "Mali-G78 OpenGL ES 3.2", "UTC"},
      {"a11", "linux", "ARM Immortalis-G715 Vulkan", "UTC"},
      {"a12", "linux", "Mesa llvmpipe (LLVM 17.0)", "UTC"},
      {"a13", "linux", "dramatic ramdisk warmup goggles renderer", "UTC"},
      {"a14", "linux", "", "UTC"},
  };

  const prism::daemon::AnchorGpuSummary summary =
      prism::daemon::BuildAnchorGpuSummary(anchors);

  Require(summary.total_anchors == 14, "total_anchors must be 14");
  Require(summary.unique_gpu_vendors == 7,
          "all 7 vendor buckets must be represented");
  Require(summary.unique_backends == 10,
          "all 10 backend buckets must be represented");

  auto find_bucket = [](const std::vector<prism::daemon::AnchorGpuBucket>& list,
                        const std::string& name) -> std::size_t {
    for (const auto& b : list) {
      if (b.name == name) {
        return b.count;
      }
    }
    return 0;
  };

  // Vendor counts:
  // NVIDIA: 3 (a01, a02, a03)
  // Other: 3 (a12 llvmpipe, a13 false-positive tokens, a14 empty)
  // AMD: 2 (a04, a05)
  // ARM/Mali: 2 (a10, a11)
  // Intel: 2 (a06, a07)
  // Apple: 1 (a08)
  // Qualcomm/Adreno: 1 (a09)
  Require(find_bucket(summary.by_vendor, "NVIDIA") == 3, "NVIDIA count = 3");
  Require(find_bucket(summary.by_vendor, "Other") == 3,
          "Other vendor count = 3 (including word-boundary non-matches)");
  Require(find_bucket(summary.by_vendor, "AMD") == 2, "AMD count = 2");
  Require(find_bucket(summary.by_vendor, "ARM/Mali") == 2,
          "ARM/Mali count = 2");
  Require(find_bucket(summary.by_vendor, "Intel") == 2, "Intel count = 2");
  Require(find_bucket(summary.by_vendor, "Apple") == 1, "Apple count = 1");
  Require(find_bucket(summary.by_vendor, "Qualcomm/Adreno") == 1,
          "Qualcomm/Adreno count = 1");

  // Backend counts:
  // Direct3D9: 2 (a03, a06)
  // OpenGL ES: 2 (a09 GLES, a10 OpenGL ES)
  // Other: 2 (a13 goggles != gles, a14 empty)
  // Vulkan: 2 (a07, a11)
  // Direct3D11: 1 (a01)
  // Direct3D12: 1 (a02)
  // Metal: 1 (a08)
  // OpenGL: 1 (a04)
  // Software: 1 (a12 llvmpipe)
  // WebGPU: 1 (a05)
  Require(find_bucket(summary.by_backend, "Direct3D9") == 2,
          "Direct3D9 count = 2");
  Require(find_bucket(summary.by_backend, "OpenGL ES") == 2,
          "OpenGL ES count = 2");
  Require(find_bucket(summary.by_backend, "Other") == 2,
          "Other backend count = 2 (goggles must not match gles)");
  Require(find_bucket(summary.by_backend, "Vulkan") == 2, "Vulkan count = 2");
  Require(find_bucket(summary.by_backend, "Direct3D11") == 1,
          "Direct3D11 count = 1");
  Require(find_bucket(summary.by_backend, "Direct3D12") == 1,
          "Direct3D12 count = 1");
  Require(find_bucket(summary.by_backend, "Metal") == 1, "Metal count = 1");
  Require(find_bucket(summary.by_backend, "OpenGL") == 1, "OpenGL count = 1");
  Require(find_bucket(summary.by_backend, "Software") == 1,
          "Software count = 1");
  Require(find_bucket(summary.by_backend, "WebGPU") == 1, "WebGPU count = 1");

  // Verify bounded ratios, exact sums, and strict ordering.
  std::size_t vendor_count_sum = 0;
  double vendor_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_vendor.size(); ++i) {
    const auto& b = summary.by_vendor[i];
    RequireBoundedPct(b.percentage, "by_vendor");
    Require(b.count > 0, "vendor bucket count must be > 0");
    vendor_count_sum += b.count;
    vendor_pct_sum += b.percentage;
    if (i > 0) {
      const auto& prev = summary.by_vendor[i - 1];
      Require(prev.count > b.count ||
                  (prev.count == b.count && prev.name < b.name),
              "by_vendor must be sorted count desc, name asc");
    }
  }
  Require(vendor_count_sum == summary.total_anchors,
          "vendor counts must sum to total_anchors");
  Require(std::fabs(vendor_pct_sum - 100.0) < 1e-6,
          "vendor percentages must sum to 100.0");

  std::size_t backend_count_sum = 0;
  double backend_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_backend.size(); ++i) {
    const auto& b = summary.by_backend[i];
    RequireBoundedPct(b.percentage, "by_backend");
    Require(b.count > 0, "backend bucket count must be > 0");
    backend_count_sum += b.count;
    backend_pct_sum += b.percentage;
    if (i > 0) {
      const auto& prev = summary.by_backend[i - 1];
      Require(prev.count > b.count ||
                  (prev.count == b.count && prev.name < b.name),
              "by_backend must be sorted count desc, name asc");
    }
  }
  Require(backend_count_sum == summary.total_anchors,
          "backend counts must sum to total_anchors");
  Require(std::fabs(backend_pct_sum - 100.0) < 1e-6,
          "backend percentages must sum to 100.0");
}

void TestExhaustiveJsonEscapingAndNonFiniteSanitization() {
  // Build a string containing all control characters 0x00..0x1F plus quotes,
  // backslashes, and UTF-8 bytes.
  std::string nasty;
  for (unsigned int ch = 0; ch < 0x20U; ++ch) {
    nasty.push_back(static_cast<char>(ch));
  }
  nasty += R"("\/café)";

  const std::string expected_escaped =
      R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r\u000e\u000f\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f\"\\/café)";

  // 1. FleetSyncStatusToJson escaping + NaN / +Inf / -Inf sanitization.
  for (const double bad_pct : {std::numeric_limits<double>::quiet_NaN(),
                               std::numeric_limits<double>::infinity(),
                               -std::numeric_limits<double>::infinity()}) {
    prismd::FleetSyncStatus status{};
    status.total_profiles = 1;
    status.sync_ready_count = 0;
    status.needs_snapshot_count = 1;
    status.total_snapshots = 0;
    status.recent_sync_audit_events = 0;
    status.sync_readiness_pct = bad_pct;

    prismd::ProfileSyncStatusEntry entry{};
    entry.profile_id = nasty;
    entry.name = nasty;
    entry.snapshot_count = 0;
    entry.has_snapshot = false;
    entry.has_proxy = false;
    entry.sync_ready = false;
    entry.reason = nasty;
    status.profiles.push_back(entry);

    const std::string json = prismd::FleetSyncStatusToJson(status);
    RequireNoRawControlChars(json, "FleetSyncStatusToJson nasty");
    const std::string expected =
        R"({"total_profiles":1,"sync_ready_count":0,"needs_snapshot_count":1,"total_snapshots":0,"recent_sync_audit_events":0,"sync_readiness_pct":0.00,"profiles":[{"profile_id":")" +
        expected_escaped + R"(","name":")" + expected_escaped +
        R"(","snapshot_count":0,"has_snapshot":false,"has_proxy":false,"sync_ready":false,"reason":")" +
        expected_escaped + R"("}]})";
    Require(json == expected,
            "FleetSyncStatusToJson must escape all 0x00..0x1F control bytes "
            "and clamp non-finite sync_readiness_pct to 0.00");
  }

  // 2. AnchorGpuSummaryToJson escaping + NaN / +Inf / -Inf sanitization.
  prism::daemon::AnchorGpuSummary gpu{};
  gpu.total_anchors = 3;
  gpu.unique_gpu_vendors = 3;
  gpu.unique_backends = 1;
  gpu.by_vendor.push_back(
      {nasty, 1, std::numeric_limits<double>::quiet_NaN()});
  gpu.by_vendor.push_back(
      {"PosInf\"\\", 1, std::numeric_limits<double>::infinity()});
  gpu.by_vendor.push_back(
      {"NegInf\n\t", 1, -std::numeric_limits<double>::infinity()});
  gpu.by_backend.push_back(
      {nasty, 3, -std::numeric_limits<double>::quiet_NaN()});

  const std::string gpu_json = prism::daemon::AnchorGpuSummaryToJson(gpu);
  RequireNoRawControlChars(gpu_json, "AnchorGpuSummaryToJson nasty");
  const std::string expected_gpu =
      R"({"total_anchors":3,"unique_gpu_vendors":3,"unique_backends":1,"by_vendor":[{"name":")" +
      expected_escaped +
      R"(","count":1,"percentage":0.00},{"name":"PosInf\"\\","count":1,"percentage":0.00},{"name":"NegInf\n\t","count":1,"percentage":0.00}],"by_backend":[{"name":")" +
      expected_escaped + R"(","count":3,"percentage":0.00}]})";
  Require(gpu_json == expected_gpu,
          "AnchorGpuSummaryToJson must escape all 0x00..0x1F control bytes and "
          "clamp NaN/+Inf/-Inf percentages to 0.00");
}

void TestBoundedRatiosAcrossFleetSizes() {
  ScopedTempDir temp_dir("bounded_ratios");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  // Create 7 profiles (prime denominator) and progressively snapshot them
  // from 0/7 through 7/7, checking exact bounds and monotonicity.
  std::vector<prismd::ProfileRecord> created;
  for (int i = 0; i < 7; ++i) {
    created.push_back(store.CreateProfile("FleetP" + std::to_string(i),
                                          "real-windows11-rtx4070-us",
                                          "chromium"));
  }

  double prev_pct = -1.0;
  for (std::size_t ready = 0; ready <= created.size(); ++ready) {
    if (ready > 0) {
      Require(
          snapshots.CreateSnapshot(created[ready - 1], "snap-ratio").has_value(),
          "snapshot creation in ratio sweep must succeed");
    }
    const prismd::FleetSyncStatus status =
        prismd::BuildFleetSyncStatus(store, snapshots, ledger);
    Require(status.total_profiles == 7, "ratio sweep total_profiles must be 7");
    Require(status.sync_ready_count == ready,
            "ratio sweep sync_ready_count must match");
    Require(status.needs_snapshot_count == (7 - ready),
            "ratio sweep needs_snapshot_count must match");
    RequireBoundedPct(status.sync_readiness_pct, "ratio sweep");
    Require(status.sync_readiness_pct > prev_pct,
            "sync_readiness_pct must strictly increase as profiles become ready");
    const double expected_pct = 100.0 * static_cast<double>(ready) / 7.0;
    Require(std::fabs(status.sync_readiness_pct - expected_pct) < 1e-9,
            "sync_readiness_pct must match exact ready/total ratio");
    prev_pct = status.sync_readiness_pct;
  }
  Require(std::fabs(prev_pct - 100.0) < 1e-9,
          "full fleet sync_readiness_pct must reach 100.0");
}

void TestDeterminismAcrossRepeatsAndPermutations() {
  // 1. FleetSyncStatus repeated-call determinism.
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord p1 =
      store.CreateProfile("DetOne", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("DetTwo", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("DetThree", "real-windows11-rtx4070-us", "chromium");
  Require(snapshots.CreateSnapshot(p1, "det-s1").has_value(),
          "det-s1 snapshot must succeed");
  Require(snapshots.CreateSnapshot(p3, "det-s3a").has_value(),
          "det-s3a snapshot must succeed");
  Require(snapshots.CreateSnapshot(p3, "det-s3b").has_value(),
          "det-s3b snapshot must succeed");
  ledger.Append("profile.sync.ok", "p=" + p1.id);
  ledger.Append("snapshot.created", "p=" + p3.id);

  const std::string baseline_sync_json = prismd::FleetSyncStatusToJson(
      prismd::BuildFleetSyncStatus(store, snapshots, ledger));
  for (int iter = 0; iter < 5; ++iter) {
    const std::string next_json = prismd::FleetSyncStatusToJson(
        prismd::BuildFleetSyncStatus(store, snapshots, ledger));
    Require(next_json == baseline_sync_json,
            "repeated BuildFleetSyncStatus + FleetSyncStatusToJson must be "
            "byte-for-byte deterministic");
  }

  // 2. AnchorGpuSummary permutation-invariance determinism (including ties).
  std::vector<prismd::AnchorSummary> anchors = {
      {"id-1", "windows", "NVIDIA GeForce RTX 4070 Direct3D11", "UTC"},
      {"id-2", "windows", "AMD Radeon RX 7900 Direct3D12", "UTC"},
      {"id-3", "windows", "Intel Iris Xe Direct3D11", "UTC"},
      {"id-4", "macos", "Apple M3 Pro Metal", "UTC"},
      {"id-5", "android", "Qualcomm Adreno 750 OpenGL ES", "UTC"},
      {"id-6", "android", "ARM Mali-G720 Vulkan", "UTC"},
      {"id-7", "linux", "Google SwiftShader", "UTC"},
      {"id-8", "linux", "NVIDIA RTX 4080 Vulkan", "UTC"},
      {"id-9", "linux", "AMD Radeon Pro Vulkan", "UTC"},
  };

  const std::string baseline_gpu_json = prism::daemon::AnchorGpuSummaryToJson(
      prism::daemon::BuildAnchorGpuSummary(anchors));

  // Reversed order.
  std::vector<prismd::AnchorSummary> reversed(anchors.rbegin(), anchors.rend());
  Require(prism::daemon::AnchorGpuSummaryToJson(
              prism::daemon::BuildAnchorGpuSummary(reversed)) ==
              baseline_gpu_json,
          "reversed anchor vector must produce identical GPU summary JSON");

  // Deterministic PRNG shuffles.
  std::mt19937 rng(0x5EED1234U);
  for (int trial = 0; trial < 10; ++trial) {
    std::vector<prismd::AnchorSummary> shuffled = anchors;
    std::shuffle(shuffled.begin(), shuffled.end(), rng);
    const std::string shuffled_json = prism::daemon::AnchorGpuSummaryToJson(
        prism::daemon::BuildAnchorGpuSummary(shuffled));
    Require(shuffled_json == baseline_gpu_json,
            "shuffled anchor vector must produce identical GPU summary JSON");
  }
}

}  // namespace

int main() {
  TestEmptyStoresAndAllDeletedFleet();
  TestSyncStatusPopulatedPrecedenceAndAuditWindow();
  TestGpuSummaryClassificationWordBoundariesAndAllBranches();
  TestExhaustiveJsonEscapingAndNonFiniteSanitization();
  TestBoundedRatiosAcrossFleetSizes();
  TestDeterminismAcrossRepeatsAndPermutations();

  std::cout
      << R"({"suite":"prismd_sync_status_and_gpu_summary_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
