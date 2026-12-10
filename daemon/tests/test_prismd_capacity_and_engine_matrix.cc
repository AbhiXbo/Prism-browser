// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Capacity Analyzer and Engine-to-Profile
// Coverage Matrix Aggregator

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

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_capacity_engine_matrix_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

prismd::AnchorSummary MakeAnchor(const std::string& anchor_id,
                                 const std::string& os_family = "windows",
                                 const std::string& gpu_renderer =
                                     "NVIDIA GeForce RTX 4080",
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
  std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open test file for writing");
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  Require(out.good(), "failed to write test file bytes");
}

void TestFleetCapacityEmptyHeadroom() {
  ScopedTempDir temp_dir("cap_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  const std::vector<prismd::AnchorSummary> anchors;

  const prismd::FleetCapacityReport report =
      prismd::ComputeFleetCapacity(store, snapshots, relays, anchors);

  Require(report.active_profiles == 0, "empty active_profiles should be 0");
  Require(report.max_profiles == 250, "default max_profiles should be 250");
  Require(report.profile_headroom == 250,
          "empty profile_headroom should equal max_profiles (250)");
  Require(report.active_relays == 0, "empty active_relays should be 0");
  Require(report.max_relays == 100, "default max_relays should be 100");
  Require(report.relay_headroom == 100,
          "empty relay_headroom should equal max_relays (100)");
  Require(report.total_snapshots == 0, "empty total_snapshots should be 0");
  Require(report.total_anchors == 0, "empty total_anchors should be 0");
  Require(report.unused_anchors == 0, "empty unused_anchors should be 0");
  Require(!report.saturated, "empty fleet should not be saturated");

  Require(
      prismd::FleetCapacityToJson(report) ==
          R"({"active_profiles":0,"max_profiles":250,"profile_headroom":250,"active_relays":0,"max_relays":100,"relay_headroom":100,"total_snapshots":0,"total_anchors":0,"unused_anchors":0,"saturated":false})",
      "empty FleetCapacityToJson should match canonical JSON");
}

void TestFleetCapacityPopulatedProfilesSnapshotsAndUnusedAnchors() {
  ScopedTempDir temp_dir("cap_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 =
      store.CreateProfile("Alpha", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Beta", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("Gamma", "anc-win-01", "chromium");
  const prismd::ProfileRecord p_deleted =
      store.CreateProfile("Archived", "anc-deleted-only", "chromium");
  Require(store.DeleteProfile(p_deleted.id),
          "DeleteProfile should succeed for archived profile");
  (void)p3;

  Require(snapshots.CreateSnapshot(p1, "snap-1").has_value(),
          "first snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-2").has_value(),
          "second snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-3").has_value(),
          "first snapshot for p2 should succeed");

  prismd::ProxyRelayConfig relay_cfg;
  relay_cfg.profile_id = p1.id;
  relay_cfg.upstream_scheme = "http";
  relay_cfg.upstream_host = "127.0.0.1";
  relay_cfg.upstream_port = 18080;
  Require(relays.StartRelay(relay_cfg).has_value(),
          "StartRelay should start loopback relay for p1");

  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-01", "windows"),
      MakeAnchor("anc-mac-01", "macos"),
      MakeAnchor("anc-deleted-only", "linux"),
      MakeAnchor("anc-unused-01", "linux"),
      MakeAnchor("", "windows"),
  };

  const prismd::FleetCapacityReport report =
      prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 10, 5);

  relays.StopAll();

  Require(report.active_profiles == 3,
          "active_profiles should count only non-deleted profiles (expected 3)");
  Require(report.max_profiles == 10, "max_profiles should be 10");
  Require(report.profile_headroom == 7, "profile_headroom should be 7");
  Require(report.active_relays == 1, "active_relays should be 1");
  Require(report.max_relays == 5, "max_relays should be 5");
  Require(report.relay_headroom == 4, "relay_headroom should be 4");
  Require(report.total_snapshots == 3, "total_snapshots should be 3");
  Require(report.total_anchors == 5, "total_anchors should be 5");
  Require(report.unused_anchors == 3,
          "unused_anchors should count deleted-only, unused, and empty anchors");
  Require(!report.saturated, "fleet below limits should not be saturated");

  Require(
      prismd::FleetCapacityToJson(report) ==
          R"({"active_profiles":3,"max_profiles":10,"profile_headroom":7,"active_relays":1,"max_relays":5,"relay_headroom":4,"total_snapshots":3,"total_anchors":5,"unused_anchors":3,"saturated":false})",
      "populated FleetCapacityToJson should match canonical JSON");
}

void TestFleetCapacitySaturationBoundaries() {
  ScopedTempDir temp_dir("cap_saturation");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 =
      store.CreateProfile("One", "anc-1", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Two", "anc-2", "gecko");
  (void)p2;

  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-1"),
      MakeAnchor("anc-2"),
  };

  // Exact profile saturation: active_profiles == max_profiles (2 == 2)
  {
    const prismd::FleetCapacityReport report =
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 2, 10);
    Require(report.active_profiles == 2, "active_profiles should be 2");
    Require(report.max_profiles == 2, "max_profiles should be 2");
    Require(report.profile_headroom == 0,
            "profile_headroom should be 0 at saturation boundary");
    Require(report.relay_headroom == 10, "relay_headroom should be 10");
    Require(report.saturated,
            "fleet must be saturated when active_profiles == max_profiles");
    Require(
        prismd::FleetCapacityToJson(report) ==
            R"({"active_profiles":2,"max_profiles":2,"profile_headroom":0,"active_relays":0,"max_relays":10,"relay_headroom":10,"total_snapshots":0,"total_anchors":2,"unused_anchors":0,"saturated":true})",
        "exact-boundary saturated FleetCapacityToJson should match canonical JSON");
  }

  // Over-capacity profiles: active_profiles > max_profiles (2 > 1)
  {
    const prismd::FleetCapacityReport report =
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 1, 10);
    Require(report.active_profiles == 2, "active_profiles should be 2");
    Require(report.max_profiles == 1, "max_profiles should be 1");
    Require(report.profile_headroom == 0,
            "profile_headroom must clamp to 0 when active_profiles > max_profiles");
    Require(report.saturated,
            "fleet must be saturated when active_profiles > max_profiles");
  }

  // Relay saturation boundary: active_relays == max_relays (1 == 1)
  {
    prismd::ProxyRelayConfig relay_cfg;
    relay_cfg.profile_id = p1.id;
    relay_cfg.upstream_scheme = "socks5";
    relay_cfg.upstream_host = "127.0.0.1";
    relay_cfg.upstream_port = 11080;
    Require(relays.StartRelay(relay_cfg).has_value(),
            "StartRelay should succeed for relay saturation check");

    const prismd::FleetCapacityReport report =
        prismd::ComputeFleetCapacity(store, snapshots, relays, anchors, 10, 1);
    relays.StopAll();

    Require(report.active_profiles == 2, "active_profiles should be 2");
    Require(report.profile_headroom == 8, "profile_headroom should be 8");
    Require(report.active_relays == 1, "active_relays should be 1");
    Require(report.relay_headroom == 0, "relay_headroom should be 0");
    Require(report.saturated,
            "fleet must be saturated when active_relays >= max_relays");
  }
}

void TestEngineMatrixEmptyStoreIncludesChromiumAndGecko() {
  ScopedTempDir temp_dir("eng_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::EngineProfileMatrix matrix =
      prismd::BuildEngineProfileMatrix(store);

  Require(matrix.total_active_profiles == 0,
          "empty total_active_profiles should be 0");
  Require(matrix.total_registered_engines == 0,
          "empty total_registered_engines should be 0");
  Require(matrix.flavors.size() == 2,
          "empty store must still include chromium and gecko rows");

  Require(matrix.flavors[0].engine_flavor == "chromium",
          "first flavor row should be chromium");
  Require(matrix.flavors[0].profile_count == 0,
          "empty chromium profile_count should be 0");
  Require(matrix.flavors[0].registered_binaries == 0,
          "empty chromium registered_binaries should be 0");
  Require(!matrix.flavors[0].has_valid_binary,
          "empty chromium has_valid_binary should be false");

  Require(matrix.flavors[1].engine_flavor == "gecko",
          "second flavor row should be gecko");
  Require(matrix.flavors[1].profile_count == 0,
          "empty gecko profile_count should be 0");
  Require(matrix.flavors[1].registered_binaries == 0,
          "empty gecko registered_binaries should be 0");
  Require(!matrix.flavors[1].has_valid_binary,
          "empty gecko has_valid_binary should be false");

  Require(
      prismd::EngineProfileMatrixToJson(matrix) ==
          R"({"total_active_profiles":0,"total_registered_engines":0,"flavors":[{"engine_flavor":"chromium","profile_count":0,"registered_binaries":0,"has_valid_binary":false},{"engine_flavor":"gecko","profile_count":0,"registered_binaries":0,"has_valid_binary":false}]})",
      "empty EngineProfileMatrixToJson should match canonical JSON");
}

void TestEngineMatrixPopulatedFlavorsAndDeletedExclusion() {
  ScopedTempDir temp_dir("eng_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord c1 =
      store.CreateProfile("Chrome-1", "anc-1", "chromium");
  const prismd::ProfileRecord c2 =
      store.CreateProfile("Chrome-2", "anc-2", "chromium");
  const prismd::ProfileRecord g1 =
      store.CreateProfile("Gecko-1", "anc-3", "gecko");
  const prismd::ProfileRecord c_del =
      store.CreateProfile("Chrome-Deleted", "anc-1", "chromium");
  const prismd::ProfileRecord g_del =
      store.CreateProfile("Gecko-Deleted", "anc-3", "gecko");
  (void)c1;
  (void)c2;
  (void)g1;

  Require(store.DeleteProfile(c_del.id),
          "DeleteProfile should succeed for c_del");
  Require(store.DeleteProfile(g_del.id),
          "DeleteProfile should succeed for g_del");

  const std::filesystem::path chromium_bin = temp_dir.path / "chromium-131.bin";
  const std::filesystem::path gecko_bin = temp_dir.path / "gecko-133.bin";
  WriteFileBytes(chromium_bin, "PRISM_CHROMIUM_131_VALID_BINARY");
  WriteFileBytes(gecko_bin, "PRISM_GECKO_133_INITIAL_BINARY");

  Require(store.RegisterEngine("chromium", "131.0", chromium_bin.string(), 35),
          "RegisterEngine should succeed for chromium");
  Require(store.RegisterEngine("gecko", "133.0", gecko_bin.string(), 35),
          "RegisterEngine should succeed for gecko");

  // Tamper with gecko binary so integrity verification fails for gecko
  WriteFileBytes(gecko_bin, "PRISM_GECKO_133_TAMPERED_BINARY");

  const prismd::EngineProfileMatrix matrix =
      prismd::BuildEngineProfileMatrix(store);

  Require(matrix.total_active_profiles == 3,
          "total_active_profiles should exclude all deleted profiles (expected 3)");
  Require(matrix.total_registered_engines == 2,
          "total_registered_engines should be 2");
  Require(matrix.flavors.size() == 2,
          "matrix should contain chromium and gecko rows");

  Require(matrix.flavors[0].engine_flavor == "chromium",
          "flavors[0] should be chromium");
  Require(matrix.flavors[0].profile_count == 2,
          "chromium profile_count should be 2");
  Require(matrix.flavors[0].registered_binaries == 1,
          "chromium registered_binaries should be 1");
  Require(matrix.flavors[0].has_valid_binary,
          "chromium has_valid_binary should be true for intact binary");

  Require(matrix.flavors[1].engine_flavor == "gecko",
          "flavors[1] should be gecko");
  Require(matrix.flavors[1].profile_count == 1,
          "gecko profile_count should be 1");
  Require(matrix.flavors[1].registered_binaries == 1,
          "gecko registered_binaries should be 1");
  Require(!matrix.flavors[1].has_valid_binary,
          "gecko has_valid_binary should be false after binary tampering");

  Require(
      prismd::EngineProfileMatrixToJson(matrix) ==
          R"({"total_active_profiles":3,"total_registered_engines":2,"flavors":[{"engine_flavor":"chromium","profile_count":2,"registered_binaries":1,"has_valid_binary":true},{"engine_flavor":"gecko","profile_count":1,"registered_binaries":1,"has_valid_binary":false}]})",
      "populated EngineProfileMatrixToJson should match canonical JSON");
}

void TestEngineMatrixToJsonEscaping() {
  prismd::EngineProfileMatrix custom{};
  custom.total_active_profiles = 1;
  custom.total_registered_engines = 1;

  prismd::EngineFlavorRow row{};
  row.engine_flavor = "eng\"\\\b\f\n\r\t";
  row.engine_flavor.push_back('\x07');
  row.profile_count = 1;
  row.registered_binaries = 1;
  row.has_valid_binary = true;
  custom.flavors.push_back(row);

  Require(
      prismd::EngineProfileMatrixToJson(custom) ==
          R"({"total_active_profiles":1,"total_registered_engines":1,"flavors":[{"engine_flavor":"eng\"\\\b\f\n\r\t\u0007","profile_count":1,"registered_binaries":1,"has_valid_binary":true}]})",
      "EngineProfileMatrixToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestFleetCapacityEmptyHeadroom();
  TestFleetCapacityPopulatedProfilesSnapshotsAndUnusedAnchors();
  TestFleetCapacitySaturationBoundaries();

  TestEngineMatrixEmptyStoreIncludesChromiumAndGecko();
  TestEngineMatrixPopulatedFlavorsAndDeletedExclusion();
  TestEngineMatrixToJsonEscaping();

  std::cout
      << R"({"suite":"prismd_capacity_and_engine_matrix","status":"PASS"})"
      << "\n";
  return 0;
}
