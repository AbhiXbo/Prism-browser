// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Snapshot Coverage Summary
// and Engine Patch Series Summary Aggregator

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "engine_patch_summary.h"
#include "fleet_snapshot_coverage.h"
#include "profile_snapshot.h"
#include "profile_store.h"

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
           ("prismd_snap_cov_patch_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetSnapshotCoverageEmptyStore() {
  ScopedTempDir temp_dir("snapshot_cov_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::FleetSnapshotCoverage cov =
      prismd::BuildFleetSnapshotCoverage(store, snapshots);

  Require(cov.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(cov.covered_profiles == 0,
          "empty store covered_profiles should be 0");
  Require(cov.uncovered_profiles == 0,
          "empty store uncovered_profiles should be 0");
  Require(cov.total_snapshots == 0,
          "empty store total_snapshots should be 0");
  Require(std::fabs(cov.avg_snapshots_per_profile - 0.0) < 1e-9,
          "empty store avg_snapshots_per_profile should be 0.0");
  Require(std::fabs(cov.coverage_pct - 0.0) < 1e-9,
          "empty store coverage_pct should be 0.0");
  Require(cov.uncovered_profile_ids.empty(),
          "empty store uncovered_profile_ids should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"covered_profiles":0,"uncovered_profiles":0,"total_snapshots":0,"avg_snapshots_per_profile":0.00,"coverage_pct":0.00,"uncovered_profile_ids":[]})";
  Require(prismd::FleetSnapshotCoverageToJson(cov) == expected_json,
          "empty FleetSnapshotCoverageToJson should match canonical JSON");
}

void TestFleetSnapshotCoverageUncoveredProfiles() {
  ScopedTempDir temp_dir("snapshot_cov_uncovered");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "UncoveredAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "UncoveredBeta", "real-windows11-rtx4070-us", "gecko");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedProfile", "real-windows11-rtx4070-us", "chromium");

  Require(!p1.id.empty() && !p2.id.empty() && !p_deleted.id.empty(),
          "created profile ids should be non-empty");
  Require(store.DeleteProfile(p_deleted.id),
          "DeleteProfile should succeed");

  const prismd::FleetSnapshotCoverage cov =
      prismd::BuildFleetSnapshotCoverage(store, snapshots);

  Require(cov.total_profiles == 2,
          "uncovered store total_profiles should be 2 (excluding deleted)");
  Require(cov.covered_profiles == 0,
          "uncovered store covered_profiles should be 0");
  Require(cov.uncovered_profiles == 2,
          "uncovered store uncovered_profiles should be 2");
  Require(cov.total_snapshots == 0,
          "uncovered store total_snapshots should be 0");
  Require(std::fabs(cov.avg_snapshots_per_profile - 0.0) < 1e-9,
          "uncovered store avg_snapshots_per_profile should be 0.0");
  Require(std::fabs(cov.coverage_pct - 0.0) < 1e-9,
          "uncovered store coverage_pct should be 0.0");
  Require(cov.uncovered_profile_ids.size() == 2,
          "uncovered_profile_ids should contain 2 entries");

  std::vector<std::string> expected_ids = {p1.id, p2.id};
  std::sort(expected_ids.begin(), expected_ids.end());
  Require(cov.uncovered_profile_ids == expected_ids,
          "uncovered_profile_ids should be sorted ascending and exclude deleted");

  const std::string expected_json =
      std::string(
          R"({"total_profiles":2,"covered_profiles":0,"uncovered_profiles":2,"total_snapshots":0,"avg_snapshots_per_profile":0.00,"coverage_pct":0.00,"uncovered_profile_ids":[")") +
      expected_ids[0] + R"(",")" + expected_ids[1] + R"("]})";
  Require(prismd::FleetSnapshotCoverageToJson(cov) == expected_json,
          "uncovered FleetSnapshotCoverageToJson should match canonical JSON");
}

void TestFleetSnapshotCoverageMixedAndFullCoverage() {
  ScopedTempDir temp_dir("snapshot_cov_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CoveredTwoSnaps", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "CoveredOneSnap", "real-windows11-rtx4070-us", "gecko");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "UncoveredOne", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p4 = store.CreateProfile(
      "UncoveredTwo", "real-windows11-rtx4070-us", "gecko");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedWithSnap", "real-windows11-rtx4070-us", "chromium");

  Require(snapshots.CreateSnapshot(p1, "snap-1").has_value(),
          "first snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-2").has_value(),
          "second snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-1").has_value(),
          "first snapshot for p2 should succeed");
  Require(snapshots.CreateSnapshot(p_deleted, "snap-deleted").has_value(),
          "snapshot for deleted profile should succeed before deletion");
  Require(store.DeleteProfile(p_deleted.id),
          "DeleteProfile should succeed for p_deleted");

  // Part A: Mixed coverage (2 of 4 covered, 3 total snapshots -> avg 0.75, 50%)
  const prismd::FleetSnapshotCoverage mixed =
      prismd::BuildFleetSnapshotCoverage(store, snapshots);

  Require(mixed.total_profiles == 4,
          "mixed coverage total_profiles should be 4 (excluding deleted)");
  Require(mixed.covered_profiles == 2,
          "mixed coverage covered_profiles should be 2");
  Require(mixed.uncovered_profiles == 2,
          "mixed coverage uncovered_profiles should be 2");
  Require(mixed.total_snapshots == 3,
          "mixed coverage total_snapshots should be 3 (excluding deleted)");
  Require(std::fabs(mixed.avg_snapshots_per_profile - 0.75) < 1e-9,
          "mixed coverage avg_snapshots_per_profile should be 0.75");
  Require(std::fabs(mixed.coverage_pct - 50.0) < 1e-9,
          "mixed coverage coverage_pct should be 50.0");

  std::vector<std::string> expected_uncovered = {p3.id, p4.id};
  std::sort(expected_uncovered.begin(), expected_uncovered.end());
  Require(mixed.uncovered_profile_ids == expected_uncovered,
          "mixed coverage uncovered_profile_ids should list p3 and p4 sorted");

  const std::string expected_mixed_json =
      std::string(
          R"({"total_profiles":4,"covered_profiles":2,"uncovered_profiles":2,"total_snapshots":3,"avg_snapshots_per_profile":0.75,"coverage_pct":50.00,"uncovered_profile_ids":[")") +
      expected_uncovered[0] + R"(",")" + expected_uncovered[1] + R"("]})";
  Require(prismd::FleetSnapshotCoverageToJson(mixed) == expected_mixed_json,
          "mixed FleetSnapshotCoverageToJson should match canonical JSON");

  // Part B: Full coverage after snapshotting p3 and p4 (4 of 4, 5 snapshots -> avg 1.25, 100%)
  Require(snapshots.CreateSnapshot(p3, "snap-p3").has_value(),
          "snapshot for p3 should succeed");
  Require(snapshots.CreateSnapshot(p4, "snap-p4").has_value(),
          "snapshot for p4 should succeed");

  const prismd::FleetSnapshotCoverage full =
      prismd::BuildFleetSnapshotCoverage(store, snapshots);

  Require(full.total_profiles == 4,
          "full coverage total_profiles should be 4");
  Require(full.covered_profiles == 4,
          "full coverage covered_profiles should be 4");
  Require(full.uncovered_profiles == 0,
          "full coverage uncovered_profiles should be 0");
  Require(full.total_snapshots == 5,
          "full coverage total_snapshots should be 5");
  Require(std::fabs(full.avg_snapshots_per_profile - 1.25) < 1e-9,
          "full coverage avg_snapshots_per_profile should be 1.25");
  Require(std::fabs(full.coverage_pct - 100.0) < 1e-9,
          "full coverage coverage_pct should be 100.0");
  Require(full.uncovered_profile_ids.empty(),
          "full coverage uncovered_profile_ids should be empty");

  const std::string expected_full_json =
      R"({"total_profiles":4,"covered_profiles":4,"uncovered_profiles":0,"total_snapshots":5,"avg_snapshots_per_profile":1.25,"coverage_pct":100.00,"uncovered_profile_ids":[]})";
  Require(prismd::FleetSnapshotCoverageToJson(full) == expected_full_json,
          "full FleetSnapshotCoverageToJson should match canonical JSON");
}

void TestFleetSnapshotCoverageToJsonEscapingAndNonFinite() {
  prismd::FleetSnapshotCoverage custom{};
  custom.total_profiles = 2;
  custom.covered_profiles = 1;
  custom.uncovered_profiles = 1;
  custom.total_snapshots = 1;
  custom.avg_snapshots_per_profile = std::numeric_limits<double>::quiet_NaN();
  custom.coverage_pct = std::numeric_limits<double>::infinity();

  std::string tricky_id = "id\"\\\b\f\n\r\t";
  tricky_id.push_back('\x07');
  custom.uncovered_profile_ids.push_back(tricky_id);

  const std::string expected_json =
      R"({"total_profiles":2,"covered_profiles":1,"uncovered_profiles":1,"total_snapshots":1,"avg_snapshots_per_profile":0.00,"coverage_pct":0.00,"uncovered_profile_ids":["id\"\\\b\f\n\r\t\u0007"]})";
  Require(prismd::FleetSnapshotCoverageToJson(custom) == expected_json,
          "FleetSnapshotCoverageToJson must escape control chars and clamp non-finite doubles to 0.00");
}

void TestEnginePatchSummaryMissingAndEmptyDirectory() {
  const std::string expected_empty_json =
      R"({"chromium_patches":0,"gecko_patches":0,"total_patches":0,"chromium_series_present":false,"gecko_series_present":false})";

  // Empty engine_dir string
  const prismd::EnginePatchSummary empty_arg =
      prismd::BuildEnginePatchSummary("");
  Require(!empty_arg.chromium_series_present,
          "empty engine_dir chromium_series_present should be false");
  Require(!empty_arg.gecko_series_present,
          "empty engine_dir gecko_series_present should be false");
  Require(empty_arg.chromium_patches == 0,
          "empty engine_dir chromium_patches should be 0");
  Require(empty_arg.gecko_patches == 0,
          "empty engine_dir gecko_patches should be 0");
  Require(empty_arg.total_patches == 0,
          "empty engine_dir total_patches should be 0");
  Require(prismd::EnginePatchSummaryToJson(empty_arg) == expected_empty_json,
          "empty engine_dir EnginePatchSummaryToJson should match canonical JSON");

  // Missing directory path
  ScopedTempDir temp_dir("engine_patch_missing");
  const std::filesystem::path missing_dir = temp_dir.path / "no_such_engine";
  const prismd::EnginePatchSummary missing =
      prismd::BuildEnginePatchSummary(missing_dir.string());
  Require(!missing.chromium_series_present,
          "missing directory chromium_series_present should be false");
  Require(!missing.gecko_series_present,
          "missing directory gecko_series_present should be false");
  Require(missing.chromium_patches == 0,
          "missing directory chromium_patches should be 0");
  Require(missing.gecko_patches == 0,
          "missing directory gecko_patches should be 0");
  Require(missing.total_patches == 0,
          "missing directory total_patches should be 0");
  Require(prismd::EnginePatchSummaryToJson(missing) == expected_empty_json,
          "missing directory EnginePatchSummaryToJson should match canonical JSON");
}

void TestEnginePatchSummarySyntheticSeriesFiles() {
  ScopedTempDir temp_dir("engine_patch_synthetic");
  const std::filesystem::path engine_root = temp_dir.path / "engine";
  std::filesystem::create_directories(engine_root / "chromium_patches");

  {
    std::ofstream ofs(engine_root / "chromium_patches" / "series.txt",
                      std::ios::binary);
    ofs << "# Chromium patch series header\n";
    ofs << "   # Indented comment line\n";
    ofs << "\n";
    ofs << "   \t  \n";
    ofs << "0001-canvas-fingerprint-anchor.patch\n";
    ofs << "  0002-webgl-vendor-override.patch  \r\n";
  }

  // Only Chromium series present
  const prismd::EnginePatchSummary chromium_only =
      prismd::BuildEnginePatchSummary(engine_root.string());
  Require(chromium_only.chromium_series_present,
          "synthetic chromium_series_present should be true");
  Require(!chromium_only.gecko_series_present,
          "synthetic gecko_series_present should be false when absent");
  Require(chromium_only.chromium_patches == 2,
          "synthetic chromium_patches should ignore comments/blanks and equal 2");
  Require(chromium_only.gecko_patches == 0,
          "synthetic gecko_patches should be 0 when absent");
  Require(chromium_only.total_patches == 2,
          "synthetic total_patches should equal 2");
  Require(
      prismd::EnginePatchSummaryToJson(chromium_only) ==
          R"({"chromium_patches":2,"gecko_patches":0,"total_patches":2,"chromium_series_present":true,"gecko_series_present":false})",
      "chromium-only EnginePatchSummaryToJson should match canonical JSON");

  // Add Gecko series file
  std::filesystem::create_directories(engine_root / "gecko_patches");
  {
    std::ofstream ofs(engine_root / "gecko_patches" / "series",
                      std::ios::binary);
    ofs << "# Gecko patch series\n";
    ofs << "0001-gecko-canvas.patch\n";
    ofs << "0002-gecko-audio.patch\n";
    ofs << "  0003-gecko-fonts.patch\n";
  }

  const prismd::EnginePatchSummary both =
      prismd::BuildEnginePatchSummary(engine_root.string());
  Require(both.chromium_series_present,
          "synthetic both chromium_series_present should be true");
  Require(both.gecko_series_present,
          "synthetic both gecko_series_present should be true");
  Require(both.chromium_patches == 2,
          "synthetic both chromium_patches should be 2");
  Require(both.gecko_patches == 3,
          "synthetic both gecko_patches should be 3");
  Require(both.total_patches == 5,
          "synthetic both total_patches should equal chromium + gecko (5)");
  Require(
      prismd::EnginePatchSummaryToJson(both) ==
          R"({"chromium_patches":2,"gecko_patches":3,"total_patches":5,"chromium_series_present":true,"gecko_series_present":true})",
      "both-present EnginePatchSummaryToJson should match canonical JSON");
}

void TestEnginePatchSummaryRepositoryEngineDir() {
  const prismd::EnginePatchSummary summary =
      prismd::BuildEnginePatchSummary("../../engine");

  Require(summary.chromium_series_present,
          "../../engine chromium_series_present should be true");
  Require(summary.gecko_series_present,
          "../../engine gecko_series_present should be true");
  Require(summary.chromium_patches > 0,
          "../../engine chromium_patches should be greater than 0");
  Require(summary.gecko_patches > 0,
          "../../engine gecko_patches should be greater than 0");
  Require(summary.total_patches ==
              summary.chromium_patches + summary.gecko_patches,
          "../../engine total_patches should equal chromium_patches + gecko_patches");

  const std::string expected_json =
      std::string(R"({"chromium_patches":)") +
      std::to_string(summary.chromium_patches) +
      R"(,"gecko_patches":)" + std::to_string(summary.gecko_patches) +
      R"(,"total_patches":)" + std::to_string(summary.total_patches) +
      R"(,"chromium_series_present":true,"gecko_series_present":true})";
  Require(prismd::EnginePatchSummaryToJson(summary) == expected_json,
          "../../engine EnginePatchSummaryToJson should match canonical JSON");
}

}  // namespace

int main() {
  TestFleetSnapshotCoverageEmptyStore();
  TestFleetSnapshotCoverageUncoveredProfiles();
  TestFleetSnapshotCoverageMixedAndFullCoverage();
  TestFleetSnapshotCoverageToJsonEscapingAndNonFinite();

  TestEnginePatchSummaryMissingAndEmptyDirectory();
  TestEnginePatchSummarySyntheticSeriesFiles();
  TestEnginePatchSummaryRepositoryEngineDir();

  std::cout
      << R"({"suite":"prismd_snapshot_coverage_and_patch_summary","status":"PASS"})"
      << "\n";
  return 0;
}
