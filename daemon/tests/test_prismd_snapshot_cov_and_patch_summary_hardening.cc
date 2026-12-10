// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Snapshot Coverage Summary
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

bool HasRawControlChar(const std::string& json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_snap_cov_patch_harden_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestEmptyStores() {
  ScopedTempDir temp_dir("empty_stores");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::FleetSnapshotCoverage cov =
      prismd::BuildFleetSnapshotCoverage(store, snapshots);

  Require(cov.total_profiles == 0, "empty store total_profiles should be 0");
  Require(cov.covered_profiles == 0,
          "empty store covered_profiles should be 0");
  Require(cov.uncovered_profiles == 0,
          "empty store uncovered_profiles should be 0");
  Require(cov.total_snapshots == 0, "empty store total_snapshots should be 0");
  Require(std::isfinite(cov.avg_snapshots_per_profile) &&
              std::fabs(cov.avg_snapshots_per_profile - 0.0) < 1e-9,
          "empty store avg_snapshots_per_profile should be finite 0.0");
  Require(std::isfinite(cov.coverage_pct) && cov.coverage_pct >= 0.0 &&
              cov.coverage_pct <= 100.0 &&
              std::fabs(cov.coverage_pct - 0.0) < 1e-9,
          "empty store coverage_pct should be bounded 0.0");
  Require(cov.uncovered_profile_ids.empty(),
          "empty store uncovered_profile_ids should be empty");

  const std::string cov_json = prismd::FleetSnapshotCoverageToJson(cov);
  Require(!HasRawControlChar(cov_json),
          "empty FleetSnapshotCoverageToJson must not contain control chars");
  Require(cov_json.find("\"total_profiles\":0") != std::string::npos,
          "empty FleetSnapshotCoverageToJson should report total_profiles 0");
  Require(cov_json.find("\"coverage_pct\":0.00") != std::string::npos,
          "empty FleetSnapshotCoverageToJson should report coverage_pct 0.00");
  Require(cov_json.find("\"uncovered_profile_ids\":[]") != std::string::npos,
          "empty FleetSnapshotCoverageToJson should have empty uncovered array");

  // Empty, missing, and non-regular-file engine directories.
  const prismd::EnginePatchSummary empty_path_summary =
      prismd::BuildEnginePatchSummary("");
  Require(!empty_path_summary.chromium_series_present &&
              !empty_path_summary.gecko_series_present,
          "empty engine_dir should report both series absent");
  Require(empty_path_summary.chromium_patches == 0 &&
              empty_path_summary.gecko_patches == 0 &&
              empty_path_summary.total_patches == 0,
          "empty engine_dir should report zero patches");

  const std::filesystem::path missing_engine = temp_dir.path / "missing_engine";
  const prismd::EnginePatchSummary missing_summary =
      prismd::BuildEnginePatchSummary(missing_engine.string());
  Require(!missing_summary.chromium_series_present &&
              !missing_summary.gecko_series_present &&
              missing_summary.total_patches == 0,
          "missing engine_dir should report zero patches and absent series");

  // Directories named series.txt / series (not regular files) must be ignored.
  const std::filesystem::path bogus_engine = temp_dir.path / "bogus_engine";
  std::filesystem::create_directories(bogus_engine / "chromium_patches" /
                                      "series.txt");
  std::filesystem::create_directories(bogus_engine / "gecko_patches" /
                                      "series");
  const prismd::EnginePatchSummary bogus_summary =
      prismd::BuildEnginePatchSummary(bogus_engine.string());
  Require(!bogus_summary.chromium_series_present &&
              !bogus_summary.gecko_series_present &&
              bogus_summary.total_patches == 0,
          "directory entries named series.txt/series must not count as files");

  const std::string patch_json =
      prismd::EnginePatchSummaryToJson(empty_path_summary);
  Require(!HasRawControlChar(patch_json),
          "empty EnginePatchSummaryToJson must not contain control chars");
  Require(patch_json.find("\"total_patches\":0") != std::string::npos,
          "empty EnginePatchSummaryToJson should report total_patches 0");
}

void TestPopulatedStoresAndBoundedCoverage() {
  ScopedTempDir temp_dir("populated_bounded");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  std::vector<prismd::ProfileRecord> active;
  for (int i = 0; i < 5; ++i) {
    const prismd::ProfileRecord rec = store.CreateProfile(
        "HardeningProfile_" + std::to_string(i), "real-windows11-rtx4070-us",
        (i % 2 == 0) ? "chromium" : "gecko");
    Require(!rec.id.empty(), "created active profile id should be non-empty");
    active.push_back(rec);
  }

  // Deleted profile with snapshots must not skew totals or coverage_pct.
  const prismd::ProfileRecord deleted_prof = store.CreateProfile(
      "DeletedWithMultipleSnaps", "real-windows11-rtx4070-us", "chromium");
  Require(snapshots.CreateSnapshot(deleted_prof, "del-1").has_value(),
          "snapshot 1 for deleted profile should succeed");
  Require(snapshots.CreateSnapshot(deleted_prof, "del-2").has_value(),
          "snapshot 2 for deleted profile should succeed");
  Require(store.DeleteProfile(deleted_prof.id),
          "DeleteProfile should succeed for deleted_prof");

  // Step 0: 0 of 5 covered (0.0%).
  {
    const prismd::FleetSnapshotCoverage cov =
        prismd::BuildFleetSnapshotCoverage(store, snapshots);
    Require(cov.total_profiles == 5, "step 0 total_profiles should be 5");
    Require(cov.covered_profiles == 0, "step 0 covered_profiles should be 0");
    Require(cov.uncovered_profiles == 5,
            "step 0 uncovered_profiles should be 5");
    Require(cov.total_snapshots == 0, "step 0 total_snapshots should be 0");
    Require(std::isfinite(cov.coverage_pct) && cov.coverage_pct >= 0.0 &&
                cov.coverage_pct <= 100.0 &&
                std::fabs(cov.coverage_pct - 0.0) < 1e-9,
            "step 0 coverage_pct should be bounded 0.0");
    Require(std::is_sorted(cov.uncovered_profile_ids.begin(),
                           cov.uncovered_profile_ids.end()),
            "step 0 uncovered_profile_ids should be sorted");
    Require(std::find(cov.uncovered_profile_ids.begin(),
                      cov.uncovered_profile_ids.end(),
                      deleted_prof.id) == cov.uncovered_profile_ids.end(),
            "deleted profile must not appear in uncovered_profile_ids");
  }

  // Incrementally cover profiles 0..4, with multiple snapshots on some profiles.
  std::size_t expected_snaps = 0;
  for (std::size_t i = 0; i < active.size(); ++i) {
    const std::size_t snaps_to_add = (i == 0) ? 3U : ((i == 2) ? 2U : 1U);
    for (std::size_t s = 0; s < snaps_to_add; ++s) {
      Require(snapshots
                  .CreateSnapshot(active[i], "snap-" + std::to_string(i) + "-" +
                                                 std::to_string(s))
                  .has_value(),
              "CreateSnapshot should succeed for active profile");
      ++expected_snaps;
    }

    const prismd::FleetSnapshotCoverage cov =
        prismd::BuildFleetSnapshotCoverage(store, snapshots);
    const std::size_t expected_covered = i + 1;
    const std::size_t expected_uncovered = active.size() - expected_covered;
    const double expected_pct =
        100.0 * static_cast<double>(expected_covered) /
        static_cast<double>(active.size());
    const double expected_avg =
        static_cast<double>(expected_snaps) /
        static_cast<double>(active.size());

    Require(cov.total_profiles == active.size(),
            "incremental total_profiles should remain 5");
    Require(cov.covered_profiles == expected_covered,
            "incremental covered_profiles mismatch");
    Require(cov.uncovered_profiles == expected_uncovered,
            "incremental uncovered_profiles mismatch");
    Require(cov.covered_profiles + cov.uncovered_profiles == cov.total_profiles,
            "covered + uncovered must equal total_profiles");
    Require(cov.uncovered_profile_ids.size() == expected_uncovered,
            "uncovered_profile_ids size mismatch");
    Require(std::is_sorted(cov.uncovered_profile_ids.begin(),
                           cov.uncovered_profile_ids.end()),
            "uncovered_profile_ids must remain sorted");
    Require(cov.total_snapshots == expected_snaps,
            "incremental total_snapshots mismatch");
    Require(std::isfinite(cov.coverage_pct) && cov.coverage_pct >= 0.0 &&
                cov.coverage_pct <= 100.0,
            "coverage_pct must always stay bounded in [0.0, 100.0]");
    Require(std::fabs(cov.coverage_pct - expected_pct) < 1e-9,
            "incremental coverage_pct mismatch");
    Require(std::isfinite(cov.avg_snapshots_per_profile) &&
                std::fabs(cov.avg_snapshots_per_profile - expected_avg) < 1e-9,
            "incremental avg_snapshots_per_profile mismatch");

    const std::string json = prismd::FleetSnapshotCoverageToJson(cov);
    Require(!HasRawControlChar(json),
            "populated FleetSnapshotCoverageToJson must have no control chars");
  }

  // Populated engine patch summary: empty-but-present file + populated file.
  const std::filesystem::path engine_root = temp_dir.path / "engine_populated";
  std::filesystem::create_directories(engine_root / "chromium_patches");
  std::filesystem::create_directories(engine_root / "gecko_patches");
  {
    std::ofstream ofs(engine_root / "chromium_patches" / "series.txt",
                      std::ios::binary);
    ofs << "# Only comments and whitespace\r\n   \t \n  # comment 2\n";
  }
  {
    std::ofstream ofs(engine_root / "gecko_patches" / "series",
                      std::ios::binary);
    ofs << "# Gecko patches\n";
    ofs << "0001-a.patch\r\n";
    ofs << "  0002-b.patch  \n";
    ofs << "\n";
    ofs << "0003-c.patch\n";
  }

  const prismd::EnginePatchSummary populated_patches =
      prismd::BuildEnginePatchSummary(engine_root.string());
  Require(populated_patches.chromium_series_present,
          "present comment-only chromium series.txt should set present=true");
  Require(populated_patches.chromium_patches == 0,
          "comment-only chromium series.txt should count 0 patches");
  Require(populated_patches.gecko_series_present,
          "populated gecko series should set present=true");
  Require(populated_patches.gecko_patches == 3,
          "populated gecko series should count 3 patches");
  Require(populated_patches.total_patches == 3,
          "total_patches should equal chromium_patches + gecko_patches");

  const std::string patch_json =
      prismd::EnginePatchSummaryToJson(populated_patches);
  Require(!HasRawControlChar(patch_json),
          "populated EnginePatchSummaryToJson must have no control chars");
  Require(patch_json.find("\"chromium_series_present\":true") !=
              std::string::npos,
          "EnginePatchSummaryToJson should serialize chromium_series_present");
  Require(patch_json.find("\"gecko_patches\":3") != std::string::npos,
          "EnginePatchSummaryToJson should serialize gecko_patches");
}

void TestJsonEscapingAndNonFinite() {
  prismd::FleetSnapshotCoverage custom{};
  custom.total_profiles = 3;
  custom.covered_profiles = 1;
  custom.uncovered_profiles = 2;
  custom.total_snapshots = 2;
  custom.avg_snapshots_per_profile = std::numeric_limits<double>::quiet_NaN();
  custom.coverage_pct = -std::numeric_limits<double>::infinity();

  std::string tricky_a = "prof-\"quoted\"\\slash\b\f\n\r\t";
  tricky_a.push_back('\x01');
  tricky_a.push_back('\x07');
  tricky_a.push_back('\x1f');

  std::string tricky_b("nul");
  tricky_b.push_back('\0');
  tricky_b.append("end\\\"");

  custom.uncovered_profile_ids.push_back(tricky_a);
  custom.uncovered_profile_ids.push_back(tricky_b);

  const std::string json = prismd::FleetSnapshotCoverageToJson(custom);
  Require(!HasRawControlChar(json),
          "FleetSnapshotCoverageToJson must not emit any raw control chars");
  Require(json.find("\\\"quoted\\\"") != std::string::npos,
          "FleetSnapshotCoverageToJson must escape double quotes");
  Require(json.find("\\\\slash") != std::string::npos,
          "FleetSnapshotCoverageToJson must escape backslashes");
  Require(json.find("\\\\\\\"") != std::string::npos,
          "FleetSnapshotCoverageToJson must escape backslash followed by quote");
  Require(json.find("nan") == std::string::npos &&
              json.find("NaN") == std::string::npos &&
              json.find("inf") == std::string::npos &&
              json.find("Inf") == std::string::npos,
          "FleetSnapshotCoverageToJson must not emit NaN or Inf");
  Require(json.find("\"avg_snapshots_per_profile\":0.00") != std::string::npos,
          "non-finite avg_snapshots_per_profile should clamp to 0.00");
  Require(json.find("\"coverage_pct\":0.00") != std::string::npos,
          "non-finite coverage_pct should clamp to 0.00");
}

void TestDeterminism() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DetBeta", "real-windows11-rtx4070-us", "gecko");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DetGamma", "real-windows11-rtx4070-us", "chromium");
  Require(snapshots.CreateSnapshot(p1, "det-snap-1").has_value(),
          "determinism snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "det-snap-2").has_value(),
          "determinism snapshot 2 should succeed");
  Require(!p2.id.empty() && !p3.id.empty(),
          "determinism profile ids should be non-empty");

  const prismd::FleetSnapshotCoverage baseline_cov =
      prismd::BuildFleetSnapshotCoverage(store, snapshots);
  const std::string baseline_cov_json =
      prismd::FleetSnapshotCoverageToJson(baseline_cov);

  for (int iter = 0; iter < 5; ++iter) {
    const prismd::FleetSnapshotCoverage cov =
        prismd::BuildFleetSnapshotCoverage(store, snapshots);
    const std::string json = prismd::FleetSnapshotCoverageToJson(cov);
    Require(cov.total_profiles == baseline_cov.total_profiles &&
                cov.covered_profiles == baseline_cov.covered_profiles &&
                cov.uncovered_profiles == baseline_cov.uncovered_profiles &&
                cov.total_snapshots == baseline_cov.total_snapshots &&
                cov.uncovered_profile_ids ==
                    baseline_cov.uncovered_profile_ids &&
                std::fabs(cov.avg_snapshots_per_profile -
                          baseline_cov.avg_snapshots_per_profile) < 1e-12 &&
                std::fabs(cov.coverage_pct - baseline_cov.coverage_pct) < 1e-12,
            "BuildFleetSnapshotCoverage must be deterministic across calls");
    Require(json == baseline_cov_json,
            "FleetSnapshotCoverageToJson must be deterministic across calls");
  }

  // Determinism for BuildEnginePatchSummary & EnginePatchSummaryToJson.
  const std::filesystem::path engine_root = temp_dir.path / "engine_det";
  std::filesystem::create_directories(engine_root / "chromium_patches");
  std::filesystem::create_directories(engine_root / "gecko_patches");
  {
    std::ofstream ofs(engine_root / "chromium_patches" / "series.txt",
                      std::ios::binary);
    ofs << "0001-det-c1.patch\n0002-det-c2.patch\n";
  }
  {
    std::ofstream ofs(engine_root / "gecko_patches" / "series",
                      std::ios::binary);
    ofs << "0001-det-g1.patch\n";
  }

  const prismd::EnginePatchSummary baseline_syn =
      prismd::BuildEnginePatchSummary(engine_root.string());
  const std::string baseline_syn_json =
      prismd::EnginePatchSummaryToJson(baseline_syn);

  const prismd::EnginePatchSummary baseline_repo =
      prismd::BuildEnginePatchSummary("../../engine");
  const std::string baseline_repo_json =
      prismd::EnginePatchSummaryToJson(baseline_repo);

  Require(baseline_repo.total_patches ==
              baseline_repo.chromium_patches + baseline_repo.gecko_patches,
          "repo engine total_patches should equal chromium + gecko");

  for (int iter = 0; iter < 5; ++iter) {
    const prismd::EnginePatchSummary syn =
        prismd::BuildEnginePatchSummary(engine_root.string());
    Require(syn.chromium_patches == baseline_syn.chromium_patches &&
                syn.gecko_patches == baseline_syn.gecko_patches &&
                syn.total_patches == baseline_syn.total_patches &&
                syn.chromium_series_present ==
                    baseline_syn.chromium_series_present &&
                syn.gecko_series_present == baseline_syn.gecko_series_present,
            "synthetic BuildEnginePatchSummary must be deterministic");
    Require(prismd::EnginePatchSummaryToJson(syn) == baseline_syn_json,
            "synthetic EnginePatchSummaryToJson must be deterministic");

    const prismd::EnginePatchSummary repo =
        prismd::BuildEnginePatchSummary("../../engine");
    Require(repo.chromium_patches == baseline_repo.chromium_patches &&
                repo.gecko_patches == baseline_repo.gecko_patches &&
                repo.total_patches == baseline_repo.total_patches &&
                repo.chromium_series_present ==
                    baseline_repo.chromium_series_present &&
                repo.gecko_series_present == baseline_repo.gecko_series_present,
            "repo BuildEnginePatchSummary must be deterministic");
    Require(prismd::EnginePatchSummaryToJson(repo) == baseline_repo_json,
            "repo EnginePatchSummaryToJson must be deterministic");
  }
}

}  // namespace

int main() {
  TestEmptyStores();
  TestPopulatedStoresAndBoundedCoverage();
  TestJsonEscapingAndNonFinite();
  TestDeterminism();

  std::cout
      << R"({"suite":"prismd_snapshot_cov_and_patch_summary_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
