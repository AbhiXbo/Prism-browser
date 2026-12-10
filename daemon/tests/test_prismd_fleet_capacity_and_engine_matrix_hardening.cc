// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Capacity Analyzer and
// Engine-to-Profile Coverage Matrix Aggregator

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "engine_matrix.h"
#include "fleet_capacity.h"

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
    if (uch < 0x20U) {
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
           ("prismd_fleet_cap_eng_matrix_harden_" + suffix + "_" +
            std::to_string(now) + "_" + std::to_string(++counter));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

prismd::AnchorSummary MakeAnchor(
    const std::string& anchor_id,
    const std::string& os_family = "windows",
    const std::string& gpu_renderer = "NVIDIA GeForce RTX 4080",
    const std::string& timezone = "UTC") {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = timezone;
  return anchor;
}

void WriteFileBytes(const std::filesystem::path& file_path,
                    const std::string& content) {
  std::filesystem::create_directories(file_path.parent_path());
  std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open test file for writing");
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  Require(out.good(), "failed to write test file bytes");
}

prismd::ProxyRelayConfig MakeRelayConfig(const std::string& profile_id,
                                         const std::string& scheme = "http",
                                         uint16_t upstream_port = 18080) {
  prismd::ProxyRelayConfig cfg;
  cfg.profile_id = profile_id;
  cfg.upstream_scheme = scheme;
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = upstream_port;
  return cfg;
}

void VerifyMatrixInvariants(const prismd::EngineProfileMatrix& matrix) {
  std::size_t profile_sum = 0;
  std::size_t binary_sum = 0;
  for (std::size_t i = 0; i < matrix.flavors.size(); ++i) {
    profile_sum += matrix.flavors[i].profile_count;
    binary_sum += matrix.flavors[i].registered_binaries;
    if (matrix.flavors[i].registered_binaries == 0) {
      Require(!matrix.flavors[i].has_valid_binary,
              "flavor with zero registered_binaries cannot have valid binary");
    }
    if (i > 0) {
      Require(matrix.flavors[i - 1].engine_flavor <
                  matrix.flavors[i].engine_flavor,
              "matrix flavors must be strictly sorted lexicographically");
    }
  }
  Require(profile_sum == matrix.total_active_profiles,
          "sum of flavor profile_count must equal total_active_profiles");
  Require(binary_sum == matrix.total_registered_engines,
          "sum of flavor registered_binaries must equal total_registered_engines");
}

void TestEmptyStores() {
  ScopedTempDir temp_dir("empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  const std::vector<prismd::AnchorSummary> empty_anchors;

  // 1. Default limits on completely empty stores
  {
    const prismd::FleetCapacityReport report =
        prismd::ComputeFleetCapacity(store, snapshots, relays, empty_anchors);
    Require(report.active_profiles == 0, "empty active_profiles == 0");
    Require(report.max_profiles == 250, "default max_profiles == 250");
    Require(report.profile_headroom == 250, "default profile_headroom == 250");
    Require(report.active_relays == 0, "empty active_relays == 0");
    Require(report.max_relays == 100, "default max_relays == 100");
    Require(report.relay_headroom == 100, "default relay_headroom == 100");
    Require(report.total_snapshots == 0, "empty total_snapshots == 0");
    Require(report.total_anchors == 0, "empty total_anchors == 0");
    Require(report.unused_anchors == 0, "empty unused_anchors == 0");
    Require(!report.saturated, "empty fleet with positive caps not saturated");

    const std::string json = prismd::FleetCapacityToJson(report);
    RequireNoRawControlChars(json, "FleetCapacityToJson(empty)");
    Require(
        json ==
            R"({"active_profiles":0,"max_profiles":250,"profile_headroom":250,"active_relays":0,"max_relays":100,"relay_headroom":100,"total_snapshots":0,"total_anchors":0,"unused_anchors":0,"saturated":false})",
        "empty default FleetCapacityToJson must match canonical JSON");
  }

  // 2. Zero limits on empty stores (0 >= 0 triggers saturation)
  {
    const prismd::FleetCapacityReport both_zero = prismd::ComputeFleetCapacity(
        store, snapshots, relays, empty_anchors, 0, 0);
    Require(both_zero.profile_headroom == 0 && both_zero.relay_headroom == 0,
            "zero caps must produce zero headroom");
    Require(both_zero.saturated,
            "zero caps on empty store must be saturated (0 >= 0)");
    Require(
        prismd::FleetCapacityToJson(both_zero) ==
            R"({"active_profiles":0,"max_profiles":0,"profile_headroom":0,"active_relays":0,"max_relays":0,"relay_headroom":0,"total_snapshots":0,"total_anchors":0,"unused_anchors":0,"saturated":true})",
        "zero-cap FleetCapacityToJson must match canonical JSON");

    const prismd::FleetCapacityReport prof_zero = prismd::ComputeFleetCapacity(
        store, snapshots, relays, empty_anchors, 0, 12);
    Require(prof_zero.profile_headroom == 0 && prof_zero.relay_headroom == 12 &&
                prof_zero.saturated,
            "max_profiles == 0 must saturate even when relay_headroom > 0");

    const prismd::FleetCapacityReport relay_zero = prismd::ComputeFleetCapacity(
        store, snapshots, relays, empty_anchors, 12, 0);
    Require(relay_zero.profile_headroom == 12 &&
                relay_zero.relay_headroom == 0 && relay_zero.saturated,
            "max_relays == 0 must saturate even when profile_headroom > 0");
  }

  // 3. Empty stores with non-empty anchor catalog -> all anchors unused
  {
    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("anc-win-1", "windows"),
        MakeAnchor("anc-win-1", "windows"),
        MakeAnchor("anc-mac-1", "macos"),
        MakeAnchor("", "linux"),
    };
    const prismd::FleetCapacityReport report =
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 20, 10);
    Require(report.total_anchors == 4 && report.unused_anchors == 4,
            "all anchors must be counted as unused when store has no profiles");
    Require(!report.saturated, "unused anchors must not trigger saturation");
  }

  // 4. Empty store BuildEngineProfileMatrix still seeds chromium & gecko
  {
    const prismd::EngineProfileMatrix matrix =
        prismd::BuildEngineProfileMatrix(store);
    VerifyMatrixInvariants(matrix);
    Require(matrix.total_active_profiles == 0, "empty total_active_profiles");
    Require(matrix.total_registered_engines == 0,
            "empty total_registered_engines");
    Require(matrix.flavors.size() == 2,
            "empty matrix must contain chromium and gecko baseline rows");
    Require(matrix.flavors[0].engine_flavor == "chromium" &&
                matrix.flavors[0].profile_count == 0 &&
                matrix.flavors[0].registered_binaries == 0 &&
                !matrix.flavors[0].has_valid_binary,
            "chromium baseline row should be all zeros");
    Require(matrix.flavors[1].engine_flavor == "gecko" &&
                matrix.flavors[1].profile_count == 0 &&
                matrix.flavors[1].registered_binaries == 0 &&
                !matrix.flavors[1].has_valid_binary,
            "gecko baseline row should be all zeros");
    Require(
        prismd::EngineProfileMatrixToJson(matrix) ==
            R"({"total_active_profiles":0,"total_registered_engines":0,"flavors":[{"engine_flavor":"chromium","profile_count":0,"registered_binaries":0,"has_valid_binary":false},{"engine_flavor":"gecko","profile_count":0,"registered_binaries":0,"has_valid_binary":false}]})",
        "empty EngineProfileMatrixToJson must match canonical JSON");
  }

  // 5. Direct EngineProfileMatrixToJson with zero flavor rows
  {
    const prismd::EngineProfileMatrix bare{};
    Require(
        prismd::EngineProfileMatrixToJson(bare) ==
            R"({"total_active_profiles":0,"total_registered_engines":0,"flavors":[]})",
        "default-constructed EngineProfileMatrixToJson must serialize empty flavors");
  }
}

void TestPopulatedFleetsAndEngines() {
  ScopedTempDir temp_dir("populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  // Active profiles across chromium and gecko (unknown flavor falls back to
  // chromium, empty anchor_id falls back to windows-11-rtx3060)
  const prismd::ProfileRecord p1 =
      store.CreateProfile("Ops-Chrome-1", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Ops-Chrome-2", "anc-win-01", "chromium");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("Ops-Gecko-1", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p4 =
      store.CreateProfile("Ops-Fallback", "", "unknown-flavor");
  Require(p4.engine_flavor == "chromium",
          "CreateProfile should normalize unknown engine_flavor to chromium");
  Require(p4.anchor_id == "windows-11-rtx3060",
          "CreateProfile should default empty anchor_id to windows-11-rtx3060");

  // Soft-deleted profiles must be excluded from active_profiles & anchor usage
  const prismd::ProfileRecord p_del_chr =
      store.CreateProfile("Deleted-Chrome", "anc-deleted-only", "chromium");
  const prismd::ProfileRecord p_del_gck =
      store.CreateProfile("Deleted-Gecko", "anc-gecko-del", "gecko");
  Require(store.DeleteProfile(p_del_chr.id), "delete p_del_chr should succeed");
  Require(store.DeleteProfile(p_del_gck.id), "delete p_del_gck should succeed");

  // Snapshots on active profiles
  Require(snapshots.CreateSnapshot(p1, "snap-p1-a").has_value(),
          "p1 snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-p1-b").has_value(),
          "p1 snapshot 2 should succeed");
  Require(snapshots.CreateSnapshot(p3, "snap-p3-a").has_value(),
          "p3 snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p4, "snap-p4-a").has_value(),
          "p4 snapshot 1 should succeed");

  // Start two relays
  Require(relays.StartRelay(MakeRelayConfig(p1.id, "http", 18101)).has_value(),
          "relay 1 should start");
  Require(relays.StartRelay(MakeRelayConfig(p2.id, "socks5", 18102)).has_value(),
          "relay 2 should start");

  // Anchor catalog with used duplicates, unused duplicates, deleted-only, empty
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-01", "windows"),
      MakeAnchor("anc-win-01", "windows"),
      MakeAnchor("anc-mac-01", "macos"),
      MakeAnchor("anc-deleted-only", "linux"),
      MakeAnchor("anc-unused-01", "linux"),
      MakeAnchor("anc-unused-01", "linux"),
      MakeAnchor("", "windows"),
  };

  // Fleet capacity with 2 active relays at cap 2 -> saturated
  {
    const prismd::FleetCapacityReport report =
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 10, 2);
    Require(report.active_profiles == 4, "active_profiles should be 4");
    Require(report.max_profiles == 10, "max_profiles should be 10");
    Require(report.profile_headroom == 6, "profile_headroom should be 6");
    Require(report.active_relays == 2, "active_relays should be 2");
    Require(report.max_relays == 2, "max_relays should be 2");
    Require(report.relay_headroom == 0, "relay_headroom should be 0");
    Require(report.total_snapshots == 4, "total_snapshots should be 4");
    Require(report.total_anchors == 7, "total_anchors should be 7");
    Require(report.unused_anchors == 4,
            "unused_anchors should count deleted-only, both unused duplicates, "
            "and empty anchor_id");
    Require(report.saturated,
            "fleet must be saturated when active_relays == max_relays");
  }

  // Stop one relay and verify headroom recovers and saturation clears
  Require(relays.StopRelay(p2.id), "StopRelay should stop p2 relay");
  {
    const prismd::FleetCapacityReport report =
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 10, 2);
    Require(report.active_relays == 1, "active_relays should drop to 1");
    Require(report.relay_headroom == 1, "relay_headroom should recover to 1");
    Require(!report.saturated, "saturation should clear once below both caps");
  }
  relays.StopAll();

  // Register multiple engine binaries per flavor:
  // - chromium: v130 tampered + v131 intact -> registered=2, has_valid_binary=true
  // - gecko: v132 tampered + v133 removed -> registered=2, has_valid_binary=false
  // - invalid engine name or cpp_modules < 35 -> rejected, not counted
  const std::filesystem::path chr_v1 = temp_dir.path / "chromium-130.bin";
  const std::filesystem::path chr_v2 = temp_dir.path / "chromium-131.bin";
  const std::filesystem::path gck_v1 = temp_dir.path / "gecko-132.bin";
  const std::filesystem::path gck_v2 = temp_dir.path / "gecko-133.bin";

  WriteFileBytes(chr_v1, "CHROMIUM_130_ORIG");
  WriteFileBytes(chr_v2, "CHROMIUM_131_ORIG");
  WriteFileBytes(gck_v1, "GECKO_132_ORIG");
  WriteFileBytes(gck_v2, "GECKO_133_ORIG");

  Require(store.RegisterEngine("chromium", "130.0", chr_v1.string(), 35),
          "register chromium 130.0");
  Require(store.RegisterEngine("chromium", "131.0", chr_v2.string(), 35),
          "register chromium 131.0");
  Require(store.RegisterEngine("gecko", "132.0", gck_v1.string(), 35),
          "register gecko 132.0");
  Require(store.RegisterEngine("gecko", "133.0", gck_v2.string(), 35),
          "register gecko 133.0");
  Require(!store.RegisterEngine("blink-canary", "1.0", chr_v1.string(), 35),
          "unsupported engine name must be rejected");
  Require(!store.RegisterEngine("chromium", "132.0", chr_v1.string(), 10),
          "engine with cpp_modules < 35 must be rejected");

  // Tamper chromium v1 (v2 remains valid), tamper gecko v1, delete gecko v2
  WriteFileBytes(chr_v1, "CHROMIUM_130_TAMPERED");
  WriteFileBytes(gck_v1, "GECKO_132_TAMPERED");
  std::error_code ec;
  Require(std::filesystem::remove(gck_v2, ec) && !ec,
          "removing gecko v2 binary should succeed");

  const prismd::EngineProfileMatrix matrix =
      prismd::BuildEngineProfileMatrix(store);
  VerifyMatrixInvariants(matrix);

  Require(matrix.total_active_profiles == 4, "total_active_profiles == 4");
  Require(matrix.total_registered_engines == 4,
          "total_registered_engines == 4");
  Require(matrix.flavors.size() == 2,
          "expected 2 sorted flavors: chromium and gecko");

  Require(matrix.flavors[0].engine_flavor == "chromium" &&
              matrix.flavors[0].profile_count == 3 &&
              matrix.flavors[0].registered_binaries == 2 &&
              matrix.flavors[0].has_valid_binary,
          "chromium should remain valid when at least one binary is intact");
  Require(matrix.flavors[1].engine_flavor == "gecko" &&
              matrix.flavors[1].profile_count == 1 &&
              matrix.flavors[1].registered_binaries == 2 &&
              !matrix.flavors[1].has_valid_binary,
          "gecko should be invalid when all binaries are tampered or missing");

  const std::string json = prismd::EngineProfileMatrixToJson(matrix);
  RequireNoRawControlChars(json, "EngineProfileMatrixToJson(populated)");
  Require(
      json ==
          R"({"total_active_profiles":4,"total_registered_engines":4,"flavors":[{"engine_flavor":"chromium","profile_count":3,"registered_binaries":2,"has_valid_binary":true},{"engine_flavor":"gecko","profile_count":1,"registered_binaries":2,"has_valid_binary":false}]})",
      "populated EngineProfileMatrixToJson must match canonical JSON");

  // Re-registering gecko 132.0 updates SHA-256 in place without duplicating
  Require(store.RegisterEngine("gecko", "132.0", gck_v1.string(), 35),
          "re-registering gecko 132.0 should update digest in place");
  const prismd::EngineProfileMatrix refreshed =
      prismd::BuildEngineProfileMatrix(store);
  VerifyMatrixInvariants(refreshed);
  Require(refreshed.total_registered_engines == 4,
          "re-registration must not inflate total_registered_engines");
  Require(refreshed.flavors[1].engine_flavor == "gecko" &&
              refreshed.flavors[1].registered_binaries == 2 &&
              refreshed.flavors[1].has_valid_binary,
          "re-registered gecko 132.0 must restore has_valid_binary == true");
}

void TestEdgeCases() {
  // 1. Saturation boundaries, over-capacity clamping (no unsigned underflow),
  //    case-sensitive anchor matching, and large caps
  {
    ScopedTempDir temp_dir("edge_cap");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
    prismd::ProxyRelayManager relays;

    const prismd::ProfileRecord p1 =
        store.CreateProfile("Case-Upper", "ANC-CASE-01", "chromium");
    const prismd::ProfileRecord p2 =
        store.CreateProfile("Default-Anchor", "", "gecko");
    const prismd::ProfileRecord p3 =
        store.CreateProfile("Normal-Anchor", "anc-ok", "chromium");

    Require(relays.StartRelay(MakeRelayConfig(p1.id, "http", 18201)).has_value(),
            "start relay p1");
    Require(relays.StartRelay(MakeRelayConfig(p2.id, "http", 18202)).has_value(),
            "start relay p2");
    (void)p3;

    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("anc-case-01", "windows"),  // lowercase != ANC-CASE-01
        MakeAnchor("", "linux"),               // empty anchor_id always unused
        MakeAnchor("anc-ok", "macos"),         // exact match
    };

    // Just below both caps: 3 < 4 profiles, 2 < 3 relays
    {
      const prismd::FleetCapacityReport r =
          prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 4, 3);
      Require(r.active_profiles == 3 && r.profile_headroom == 1,
              "just-below profile headroom should be 1");
      Require(r.active_relays == 2 && r.relay_headroom == 1,
              "just-below relay headroom should be 1");
      Require(r.total_anchors == 3 && r.unused_anchors == 2,
              "case-mismatched and empty anchors must remain unused");
      Require(!r.saturated, "just-below both caps must not be saturated");
    }

    // Both over capacity simultaneously: 3 > 1 profiles, 2 > 1 relays
    {
      const prismd::FleetCapacityReport r =
          prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 1, 1);
      Require(r.active_profiles == 3 && r.max_profiles == 1 &&
                  r.profile_headroom == 0,
              "over-capacity profile_headroom must clamp to 0 without underflow");
      Require(r.active_relays == 2 && r.max_relays == 1 &&
                  r.relay_headroom == 0,
              "over-capacity relay_headroom must clamp to 0 without underflow");
      Require(r.saturated, "over-capacity fleet must be saturated");
    }

    // Large caps
    {
      const prismd::FleetCapacityReport r = prismd::ComputeFleetCapacity(
          store, snapshots, relays, anchors, 1000000, 500000);
      Require(r.profile_headroom == 999997, "large profile_headroom exact");
      Require(r.relay_headroom == 499998, "large relay_headroom exact");
      Require(!r.saturated, "large caps should not be saturated");
    }

    relays.StopAll();
  }

  // 2. Engine matrix edge cases: all deleted, binary restoration, and
  //    WAL-loaded custom / case-sensitive / empty engine_flavor rows
  {
    ScopedTempDir temp_dir("edge_eng");
    const std::filesystem::path store_dir = temp_dir.path / "profiles";
    prismd::ProfileStore store(store_dir);

    const prismd::ProfileRecord p_del =
        store.CreateProfile("Only-Deleted", "anc-1", "chromium");
    Require(store.DeleteProfile(p_del.id), "delete only profile");

    const prismd::EngineProfileMatrix after_all_deleted =
        prismd::BuildEngineProfileMatrix(store);
    VerifyMatrixInvariants(after_all_deleted);
    Require(after_all_deleted.total_active_profiles == 0 &&
                after_all_deleted.flavors.size() == 2,
            "all-deleted store must keep chromium and gecko with zero counts");

    // Binary integrity recovery after deletion and restoration
    const std::filesystem::path bin = temp_dir.path / "gecko-restore.bin";
    const std::string original_bytes = "PRISM_GECKO_EXACT_BYTES_V1";
    WriteFileBytes(bin, original_bytes);
    Require(store.RegisterEngine("gecko", "134.0", bin.string(), 35),
            "register gecko 134.0");

    std::error_code ec;
    Require(std::filesystem::remove(bin, ec) && !ec, "remove gecko binary");
    const prismd::EngineProfileMatrix missing_bin =
        prismd::BuildEngineProfileMatrix(store);
    Require(missing_bin.flavors[1].engine_flavor == "gecko" &&
                missing_bin.flavors[1].registered_binaries == 1 &&
                !missing_bin.flavors[1].has_valid_binary,
            "missing binary on disk must report has_valid_binary == false");

    WriteFileBytes(bin, original_bytes);
    const prismd::EngineProfileMatrix restored_bin =
        prismd::BuildEngineProfileMatrix(store);
    Require(restored_bin.flavors[1].engine_flavor == "gecko" &&
                restored_bin.flavors[1].registered_binaries == 1 &&
                restored_bin.flavors[1].has_valid_binary,
            "restored binary with original bytes must report has_valid_binary == true");

    // WAL-loaded custom, case-sensitive, empty, and deleted custom flavors:
    // ordering must be "" < "Chromium" < "chromium" < "gecko" < "webkit"
    // and deleted custom flavor "servo" must be excluded.
    const std::filesystem::path wal_dir = temp_dir.path / "wal_custom";
    WriteFileBytes(
        wal_dir / "profiles.wal.tsv",
        "prof-empty01\tEmpty\tanc-1\t\t2026-12-08T00:00:00Z\t0\n"
        "prof-upper01\tUpper\tanc-2\tChromium\t2026-12-08T00:00:00Z\t0\n"
        "prof-webkt01\tWebKit\tanc-3\twebkit\t2026-12-08T00:00:00Z\t0\n"
        "prof-servo01\tServoDel\tanc-4\tservo\t2026-12-08T00:00:00Z\t1\n");

    prismd::ProfileStore wal_store(wal_dir);
    const prismd::EngineProfileMatrix edge_matrix =
        prismd::BuildEngineProfileMatrix(wal_store);
    VerifyMatrixInvariants(edge_matrix);
    Require(edge_matrix.total_active_profiles == 3,
            "expected 3 active profiles from WAL (deleted servo excluded)");
    Require(edge_matrix.flavors.size() == 5,
            "expected 5 sorted flavors: empty, Chromium, chromium, gecko, webkit");
    Require(edge_matrix.flavors[0].engine_flavor.empty() &&
                edge_matrix.flavors[0].profile_count == 1,
            "empty engine_flavor should sort first");
    Require(edge_matrix.flavors[1].engine_flavor == "Chromium" &&
                edge_matrix.flavors[1].profile_count == 1,
            "uppercase Chromium must remain distinct from lowercase chromium");
    Require(edge_matrix.flavors[2].engine_flavor == "chromium" &&
                edge_matrix.flavors[2].profile_count == 0,
            "seeded lowercase chromium should have 0 active profiles");
    Require(edge_matrix.flavors[3].engine_flavor == "gecko" &&
                edge_matrix.flavors[3].profile_count == 0,
            "seeded gecko should have 0 active profiles");
    Require(edge_matrix.flavors[4].engine_flavor == "webkit" &&
                edge_matrix.flavors[4].profile_count == 1,
            "webkit should sort last");
  }
}

void TestJsonEscaping() {
  // 1. Exhaustive control-character sweep (0x00..0x1f), quotes, backslashes,
  //    and valid UTF-8 in EngineProfileMatrixToJson
  {
    std::string all_controls;
    all_controls.reserve(32);
    for (unsigned int c = 0; c < 0x20U; ++c) {
      all_controls.push_back(static_cast<char>(c));
    }

    prismd::EngineProfileMatrix custom{};
    custom.total_active_profiles = 3;
    custom.total_registered_engines = 2;

    prismd::EngineFlavorRow row1{};
    row1.engine_flavor = all_controls;
    row1.profile_count = 1;
    row1.registered_binaries = 1;
    row1.has_valid_binary = true;

    prismd::EngineFlavorRow row2{};
    row2.engine_flavor = std::string(R"(flavor"with\slash/<>& café 日本語)");
    row2.profile_count = 2;
    row2.registered_binaries = 1;
    row2.has_valid_binary = false;

    custom.flavors.push_back(row1);
    custom.flavors.push_back(row2);

    const std::string json = prismd::EngineProfileMatrixToJson(custom);
    RequireNoRawControlChars(json, "EngineProfileMatrixToJson(all_controls)");

    const std::string expected_controls =
        R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r\u000e\u000f)"
        R"(\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f)";
    const std::string expected =
        std::string(
            R"({"total_active_profiles":3,"total_registered_engines":2,"flavors":[{"engine_flavor":")") +
        expected_controls +
        R"(","profile_count":1,"registered_binaries":1,"has_valid_binary":true},{"engine_flavor":"flavor\"with\\slash/<>& café 日本語","profile_count":2,"registered_binaries":1,"has_valid_binary":false}]})";

    Require(json == expected,
            "EngineProfileMatrixToJson must escape all 0x00..0x1f control "
            "bytes, quotes, and backslashes while preserving UTF-8");
  }

  // 2. End-to-end escaping through WAL-loaded ProfileStore -> BuildEngineProfileMatrix
  {
    ScopedTempDir temp_dir("json_esc_e2e");
    const std::filesystem::path wal_dir = temp_dir.path / "profiles";

    std::string special_flavor = "eng\"\\";
    special_flavor.push_back('\b');
    special_flavor.push_back('\f');
    special_flavor.push_back('\x1b');
    special_flavor.append("-café");

    WriteFileBytes(
        wal_dir / "profiles.wal.tsv",
        "prof-esc0001\tEsc-Profile\tanc-esc\t" + special_flavor +
            "\t2026-12-08T00:00:00Z\t0\n");

    prismd::ProfileStore store(wal_dir);
    const prismd::EngineProfileMatrix matrix =
        prismd::BuildEngineProfileMatrix(store);
    VerifyMatrixInvariants(matrix);

    const std::string json = prismd::EngineProfileMatrixToJson(matrix);
    RequireNoRawControlChars(json, "EngineProfileMatrixToJson(e2e)");
    Require(
        json.find(R"("engine_flavor":"eng\"\\\b\f\u001b-café","profile_count":1,"registered_binaries":0,"has_valid_binary":false)") !=
            std::string::npos,
        "end-to-end EngineProfileMatrixToJson must escape special flavor from store");
  }

  // 3. FleetCapacityToJson numeric/boolean formatting has no control chars
  {
    prismd::FleetCapacityReport r{};
    r.active_profiles = 42;
    r.max_profiles = 42;
    r.profile_headroom = 0;
    r.active_relays = 7;
    r.max_relays = 100;
    r.relay_headroom = 93;
    r.total_snapshots = 19;
    r.total_anchors = 12;
    r.unused_anchors = 5;
    r.saturated = true;

    const std::string json = prismd::FleetCapacityToJson(r);
    RequireNoRawControlChars(json, "FleetCapacityToJson(custom)");
    Require(
        json ==
            R"({"active_profiles":42,"max_profiles":42,"profile_headroom":0,"active_relays":7,"max_relays":100,"relay_headroom":93,"total_snapshots":19,"total_anchors":12,"unused_anchors":5,"saturated":true})",
        "FleetCapacityToJson must serialize exact canonical keys and values");
  }
}

void TestDeterminism() {
  // 1. ComputeFleetCapacity determinism across repeated calls & anchor permutations
  {
    ScopedTempDir temp_dir("det_cap");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
    prismd::ProxyRelayManager relays;

    const prismd::ProfileRecord p1 =
        store.CreateProfile("Det-1", "anc-a", "chromium");
    const prismd::ProfileRecord p2 =
        store.CreateProfile("Det-2", "anc-c", "gecko");
    Require(snapshots.CreateSnapshot(p1, "s1").has_value(), "det snap 1");
    Require(snapshots.CreateSnapshot(p2, "s2").has_value(), "det snap 2");
    Require(relays.StartRelay(MakeRelayConfig(p1.id, "http", 18301)).has_value(),
            "det relay 1");

    const std::vector<prismd::AnchorSummary> anchors_a = {
        MakeAnchor("anc-a", "windows"),
        MakeAnchor("anc-b", "macos"),
        MakeAnchor("anc-c", "linux"),
        MakeAnchor("anc-d", "android"),
        MakeAnchor("", "linux"),
    };
    const std::vector<prismd::AnchorSummary> anchors_b(anchors_a.rbegin(),
                                                       anchors_a.rend());
    std::vector<prismd::AnchorSummary> anchors_c = anchors_a;
    std::rotate(anchors_c.begin(), anchors_c.begin() + 2, anchors_c.end());

    const std::string j1 = prismd::FleetCapacityToJson(
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors_a, 25, 10));
    const std::string j2 = prismd::FleetCapacityToJson(
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors_a, 25, 10));
    const std::string j3 = prismd::FleetCapacityToJson(
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors_b, 25, 10));
    const std::string j4 = prismd::FleetCapacityToJson(
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors_c, 25, 10));

    relays.StopAll();

    Require(j1 == j2, "repeated ComputeFleetCapacity calls must be identical");
    Require(j1 == j3 && j1 == j4,
            "ComputeFleetCapacity JSON must be invariant to anchor ordering");
  }

  // 2. BuildEngineProfileMatrix determinism across repeated calls & reversed
  //    profile/engine insertion order in independent stores
  {
    ScopedTempDir temp_dir("det_eng");
    const std::filesystem::path chr_bin_1 = temp_dir.path / "det-chr-1.bin";
    const std::filesystem::path chr_bin_2 = temp_dir.path / "det-chr-2.bin";
    const std::filesystem::path gck_bin = temp_dir.path / "det-gck.bin";
    WriteFileBytes(chr_bin_1, "DET_CHROMIUM_BIN_130");
    WriteFileBytes(chr_bin_2, "DET_CHROMIUM_BIN_131");
    WriteFileBytes(gck_bin, "DET_GECKO_BIN_133");

    const std::filesystem::path dir_a = temp_dir.path / "store_a";
    WriteFileBytes(
        dir_a / "profiles.wal.tsv",
        "prof-a000001\tA1\tanc-1\tchromium\t2026-12-08T00:00:00Z\t0\n"
        "prof-a000002\tA2\tanc-2\tgecko\t2026-12-08T00:00:00Z\t0\n"
        "prof-a000003\tA3\tanc-3\twebkit\t2026-12-08T00:00:00Z\t0\n"
        "prof-a000004\tA4\tanc-4\talpha-engine\t2026-12-08T00:00:00Z\t0\n");
    prismd::ProfileStore store_a(dir_a);
    Require(store_a.RegisterEngine("chromium", "130.0", chr_bin_1.string(), 35),
            "store_a register chromium 130.0");
    Require(store_a.RegisterEngine("chromium", "131.0", chr_bin_2.string(), 35),
            "store_a register chromium 131.0");
    Require(store_a.RegisterEngine("gecko", "133.0", gck_bin.string(), 35),
            "store_a register gecko 133.0");

    const std::filesystem::path dir_b = temp_dir.path / "store_b";
    WriteFileBytes(
        dir_b / "profiles.wal.tsv",
        "prof-b000004\tB4\tanc-4\talpha-engine\t2026-12-08T00:00:00Z\t0\n"
        "prof-b000003\tB3\tanc-3\twebkit\t2026-12-08T00:00:00Z\t0\n"
        "prof-b000002\tB2\tanc-2\tgecko\t2026-12-08T00:00:00Z\t0\n"
        "prof-b000001\tB1\tanc-1\tchromium\t2026-12-08T00:00:00Z\t0\n");
    prismd::ProfileStore store_b(dir_b);
    Require(store_b.RegisterEngine("gecko", "133.0", gck_bin.string(), 35),
            "store_b register gecko 133.0");
    Require(store_b.RegisterEngine("chromium", "131.0", chr_bin_2.string(), 35),
            "store_b register chromium 131.0");
    Require(store_b.RegisterEngine("chromium", "130.0", chr_bin_1.string(), 35),
            "store_b register chromium 130.0");

    const std::string m1 =
        prismd::EngineProfileMatrixToJson(prismd::BuildEngineProfileMatrix(store_a));
    const std::string m2 =
        prismd::EngineProfileMatrixToJson(prismd::BuildEngineProfileMatrix(store_a));
    const std::string m3 =
        prismd::EngineProfileMatrixToJson(prismd::BuildEngineProfileMatrix(store_b));

    Require(m1 == m2, "repeated BuildEngineProfileMatrix calls must be identical");
    Require(m1 == m3,
            "BuildEngineProfileMatrix JSON must be invariant to insertion order");
  }
}

}  // namespace

int main() {
  TestEmptyStores();
  TestPopulatedFleetsAndEngines();
  TestEdgeCases();
  TestJsonEscaping();
  TestDeterminism();

  std::cout
      << R"({"suite":"prismd_fleet_capacity_and_engine_matrix_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
