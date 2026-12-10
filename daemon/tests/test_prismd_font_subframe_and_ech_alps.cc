// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Font & Subframe Coherence Inspector
// and Per-Profile ECH, ALPS, Early Hints, and NEL Isolation Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "font_subframe_coherence.h"
#include "network_ech_alps_status.h"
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
           ("prismd_font_subframe_ech_alps_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void WriteProfilesWal(const std::filesystem::path& data_dir,
                      const std::string& content) {
  std::filesystem::create_directories(data_dir);
  std::ofstream out(data_dir / "profiles.wal.tsv", std::ios::trunc);
  Require(out.is_open(), "failed to open profiles.wal.tsv for writing");
  out << content;
  out.close();
  Require(out.good(), "failed to write profiles.wal.tsv");
}

void TestFontSubframeCoherenceEmptyStore() {
  ScopedTempDir temp_dir("font_subframe_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::FontSubframeCoherenceReport report =
      prismd::BuildFontSubframeCoherenceReport(store);

  Require(report.os_bundled_fonts_enforced,
          "empty store os_bundled_fonts_enforced should be true");
  Require(report.max_exposed_fonts == 64,
          "empty store max_exposed_fonts should be 64");
  Require(report.subframe_commit_coarsened,
          "empty store subframe_commit_coarsened should be true");
  Require(report.offscreen_canvas_seeded,
          "empty store offscreen_canvas_seeded should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.coherent_profiles == 0,
          "empty store coherent_profiles should be 0");
  Require(std::fabs(report.coherence_pct - 100.0) < 1e-9,
          "empty store coherence_pct should be 100.0");

  const std::string expected_json =
      R"({"os_bundled_fonts_enforced":true,"max_exposed_fonts":64,"subframe_commit_coarsened":true,"offscreen_canvas_seeded":true,"total_profiles":0,"coherent_profiles":0,"coherence_pct":100.00})";
  Require(prismd::FontSubframeCoherenceReportToJson(report) == expected_json,
          "empty FontSubframeCoherenceReportToJson should match canonical JSON");
}

void TestFontSubframeCoherenceSingleProfile() {
  ScopedTempDir temp_dir("font_subframe_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "FontSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::FontSubframeCoherenceReport report =
      prismd::BuildFontSubframeCoherenceReport(store);

  Require(report.os_bundled_fonts_enforced,
          "single profile os_bundled_fonts_enforced should be true");
  Require(report.max_exposed_fonts == 64,
          "single profile max_exposed_fonts should be 64");
  Require(report.subframe_commit_coarsened,
          "single profile subframe_commit_coarsened should be true");
  Require(report.offscreen_canvas_seeded,
          "single profile offscreen_canvas_seeded should be true");
  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.coherent_profiles == 1,
          "single profile coherent_profiles should be 1");
  Require(std::fabs(report.coherence_pct - 100.0) < 1e-9,
          "single profile coherence_pct should be 100.0");

  const std::string expected_json =
      R"({"os_bundled_fonts_enforced":true,"max_exposed_fonts":64,"subframe_commit_coarsened":true,"offscreen_canvas_seeded":true,"total_profiles":1,"coherent_profiles":1,"coherence_pct":100.00})";
  Require(prismd::FontSubframeCoherenceReportToJson(report) == expected_json,
          "single-profile FontSubframeCoherenceReportToJson should match canonical JSON");
}

void TestFontSubframeCoherenceMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("font_subframe_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "FontAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "FontBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "FontGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::FontSubframeCoherenceReport populated =
      prismd::BuildFontSubframeCoherenceReport(store);
  Require(populated.os_bundled_fonts_enforced,
          "multi-profile os_bundled_fonts_enforced should be true");
  Require(populated.max_exposed_fonts == 64,
          "multi-profile max_exposed_fonts should be 64");
  Require(populated.subframe_commit_coarsened,
          "multi-profile subframe_commit_coarsened should be true");
  Require(populated.offscreen_canvas_seeded,
          "multi-profile offscreen_canvas_seeded should be true");
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.coherent_profiles == 3,
          "multi-profile coherent_profiles should be 3");
  Require(std::fabs(populated.coherence_pct - 100.0) < 1e-9,
          "multi-profile coherence_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"os_bundled_fonts_enforced":true,"max_exposed_fonts":64,"subframe_commit_coarsened":true,"offscreen_canvas_seeded":true,"total_profiles":3,"coherent_profiles":3,"coherence_pct":100.00})";
  Require(prismd::FontSubframeCoherenceReportToJson(populated) ==
              expected_populated_json,
          "multi-profile FontSubframeCoherenceReportToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::FontSubframeCoherenceReport after_delete =
      prismd::BuildFontSubframeCoherenceReport(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.coherent_profiles == 2,
          "after delete coherent_profiles should be 2");
  Require(std::fabs(after_delete.coherence_pct - 100.0) < 1e-9,
          "after delete coherence_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"os_bundled_fonts_enforced":true,"max_exposed_fonts":64,"subframe_commit_coarsened":true,"offscreen_canvas_seeded":true,"total_profiles":2,"coherent_profiles":2,"coherence_pct":100.00})";
  Require(prismd::FontSubframeCoherenceReportToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete FontSubframeCoherenceReportToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-f0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-f0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-f0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-f0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::FontSubframeCoherenceReport partial =
      prismd::BuildFontSubframeCoherenceReport(partial_store);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.coherent_profiles == 2,
          "partial WAL coherent_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.coherence_pct - (200.0 / 3.0)) < 1e-9,
          "partial WAL coherence_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"os_bundled_fonts_enforced":true,"max_exposed_fonts":64,"subframe_commit_coarsened":true,"offscreen_canvas_seeded":true,"total_profiles":3,"coherent_profiles":2,"coherence_pct":66.67})";
  Require(prismd::FontSubframeCoherenceReportToJson(partial) ==
              expected_partial_json,
          "partial FontSubframeCoherenceReportToJson should round coherence_pct to 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-z0000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-z0000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::FontSubframeCoherenceReport zero_cov =
      prismd::BuildFontSubframeCoherenceReport(zero_store);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.coherent_profiles == 0,
          "zero-coverage WAL coherent_profiles should be 0");
  Require(std::fabs(zero_cov.coherence_pct - 0.0) < 1e-9,
          "zero-coverage WAL coherence_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"os_bundled_fonts_enforced":true,"max_exposed_fonts":64,"subframe_commit_coarsened":true,"offscreen_canvas_seeded":true,"total_profiles":2,"coherent_profiles":0,"coherence_pct":0.00})";
  Require(prismd::FontSubframeCoherenceReportToJson(zero_cov) ==
              expected_zero_json,
          "zero-coverage FontSubframeCoherenceReportToJson should serialize 0.00");
}

void TestFontSubframeCoherenceToJsonCustomAndNonFinite() {
  prismd::FontSubframeCoherenceReport mixed{};
  mixed.os_bundled_fonts_enforced = false;
  mixed.max_exposed_fonts = 32;
  mixed.subframe_commit_coarsened = true;
  mixed.offscreen_canvas_seeded = false;
  mixed.total_profiles = 8;
  mixed.coherent_profiles = 6;
  mixed.coherence_pct = 75.5;

  const std::string expected_mixed =
      R"({"os_bundled_fonts_enforced":false,"max_exposed_fonts":32,"subframe_commit_coarsened":true,"offscreen_canvas_seeded":false,"total_profiles":8,"coherent_profiles":6,"coherence_pct":75.50})";
  Require(prismd::FontSubframeCoherenceReportToJson(mixed) == expected_mixed,
          "mixed FontSubframeCoherenceReportToJson should serialize all keys accurately");

  prismd::FontSubframeCoherenceReport all_false{};
  all_false.os_bundled_fonts_enforced = false;
  all_false.max_exposed_fonts = 0;
  all_false.subframe_commit_coarsened = false;
  all_false.offscreen_canvas_seeded = false;
  all_false.total_profiles = 5;
  all_false.coherent_profiles = 1;
  all_false.coherence_pct = 20.25;

  const std::string expected_all_false =
      R"({"os_bundled_fonts_enforced":false,"max_exposed_fonts":0,"subframe_commit_coarsened":false,"offscreen_canvas_seeded":false,"total_profiles":5,"coherent_profiles":1,"coherence_pct":20.25})";
  Require(prismd::FontSubframeCoherenceReportToJson(all_false) ==
              expected_all_false,
          "all-false FontSubframeCoherenceReportToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"os_bundled_fonts_enforced":false,"max_exposed_fonts":0,"subframe_commit_coarsened":false,"offscreen_canvas_seeded":false,"total_profiles":5,"coherent_profiles":1,"coherence_pct":0.00})";

  all_false.coherence_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::FontSubframeCoherenceReportToJson(all_false) ==
              expected_clamped,
          "FontSubframeCoherenceReportToJson must clamp NaN coherence_pct to 0.00");

  all_false.coherence_pct = std::numeric_limits<double>::infinity();
  Require(prismd::FontSubframeCoherenceReportToJson(all_false) ==
              expected_clamped,
          "FontSubframeCoherenceReportToJson must clamp +inf coherence_pct to 0.00");

  all_false.coherence_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::FontSubframeCoherenceReportToJson(all_false) ==
              expected_clamped,
          "FontSubframeCoherenceReportToJson must clamp -inf coherence_pct to 0.00");
}

void TestNetworkEchAlpsStatusEmptyStore() {
  ScopedTempDir temp_dir("ech_alps_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::NetworkEchAlpsStatus report =
      prismd::BuildNetworkEchAlpsStatus(store);

  Require(report.ech_config_partitioned,
          "empty store ech_config_partitioned should be true");
  Require(report.tls_alps_coherent,
          "empty store tls_alps_coherent should be true");
  Require(report.early_hints_103_isolated,
          "empty store early_hints_103_isolated should be true");
  Require(report.nel_reporting_suppressed,
          "empty store nel_reporting_suppressed should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.isolated_profiles == 0,
          "empty store isolated_profiles should be 0");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "empty store isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"ech_config_partitioned":true,"tls_alps_coherent":true,"early_hints_103_isolated":true,"nel_reporting_suppressed":true,"total_profiles":0,"isolated_profiles":0,"isolation_pct":100.00})";
  Require(prismd::NetworkEchAlpsStatusToJson(report) == expected_json,
          "empty NetworkEchAlpsStatusToJson should match canonical JSON");
}

void TestNetworkEchAlpsStatusSingleProfile() {
  ScopedTempDir temp_dir("ech_alps_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "EchAlpsSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::NetworkEchAlpsStatus report =
      prismd::BuildNetworkEchAlpsStatus(store);

  Require(report.ech_config_partitioned,
          "single profile ech_config_partitioned should be true");
  Require(report.tls_alps_coherent,
          "single profile tls_alps_coherent should be true");
  Require(report.early_hints_103_isolated,
          "single profile early_hints_103_isolated should be true");
  Require(report.nel_reporting_suppressed,
          "single profile nel_reporting_suppressed should be true");
  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.isolated_profiles == 1,
          "single profile isolated_profiles should be 1");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "single profile isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"ech_config_partitioned":true,"tls_alps_coherent":true,"early_hints_103_isolated":true,"nel_reporting_suppressed":true,"total_profiles":1,"isolated_profiles":1,"isolation_pct":100.00})";
  Require(prismd::NetworkEchAlpsStatusToJson(report) == expected_json,
          "single-profile NetworkEchAlpsStatusToJson should match canonical JSON");
}

void TestNetworkEchAlpsStatusMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("ech_alps_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "EchAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "EchBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "EchGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::NetworkEchAlpsStatus populated =
      prismd::BuildNetworkEchAlpsStatus(store);
  Require(populated.ech_config_partitioned,
          "multi-profile ech_config_partitioned should be true");
  Require(populated.tls_alps_coherent,
          "multi-profile tls_alps_coherent should be true");
  Require(populated.early_hints_103_isolated,
          "multi-profile early_hints_103_isolated should be true");
  Require(populated.nel_reporting_suppressed,
          "multi-profile nel_reporting_suppressed should be true");
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.isolated_profiles == 3,
          "multi-profile isolated_profiles should be 3");
  Require(std::fabs(populated.isolation_pct - 100.0) < 1e-9,
          "multi-profile isolation_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"ech_config_partitioned":true,"tls_alps_coherent":true,"early_hints_103_isolated":true,"nel_reporting_suppressed":true,"total_profiles":3,"isolated_profiles":3,"isolation_pct":100.00})";
  Require(prismd::NetworkEchAlpsStatusToJson(populated) ==
              expected_populated_json,
          "multi-profile NetworkEchAlpsStatusToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::NetworkEchAlpsStatus after_delete =
      prismd::BuildNetworkEchAlpsStatus(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.isolated_profiles == 2,
          "after delete isolated_profiles should be 2");
  Require(std::fabs(after_delete.isolation_pct - 100.0) < 1e-9,
          "after delete isolation_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"ech_config_partitioned":true,"tls_alps_coherent":true,"early_hints_103_isolated":true,"nel_reporting_suppressed":true,"total_profiles":2,"isolated_profiles":2,"isolation_pct":100.00})";
  Require(prismd::NetworkEchAlpsStatusToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete NetworkEchAlpsStatusToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-e0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-e0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-e0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-e0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::NetworkEchAlpsStatus partial =
      prismd::BuildNetworkEchAlpsStatus(partial_store);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.isolated_profiles == 2,
          "partial WAL isolated_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.isolation_pct - (200.0 / 3.0)) < 1e-9,
          "partial WAL isolation_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"ech_config_partitioned":true,"tls_alps_coherent":true,"early_hints_103_isolated":true,"nel_reporting_suppressed":true,"total_profiles":3,"isolated_profiles":2,"isolation_pct":66.67})";
  Require(prismd::NetworkEchAlpsStatusToJson(partial) == expected_partial_json,
          "partial NetworkEchAlpsStatusToJson should round isolation_pct to 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-n0000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-n0000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::NetworkEchAlpsStatus zero_cov =
      prismd::BuildNetworkEchAlpsStatus(zero_store);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.isolated_profiles == 0,
          "zero-coverage WAL isolated_profiles should be 0");
  Require(std::fabs(zero_cov.isolation_pct - 0.0) < 1e-9,
          "zero-coverage WAL isolation_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"ech_config_partitioned":true,"tls_alps_coherent":true,"early_hints_103_isolated":true,"nel_reporting_suppressed":true,"total_profiles":2,"isolated_profiles":0,"isolation_pct":0.00})";
  Require(prismd::NetworkEchAlpsStatusToJson(zero_cov) == expected_zero_json,
          "zero-coverage NetworkEchAlpsStatusToJson should serialize 0.00");
}

void TestNetworkEchAlpsStatusToJsonCustomAndNonFinite() {
  prismd::NetworkEchAlpsStatus mixed{};
  mixed.ech_config_partitioned = false;
  mixed.tls_alps_coherent = true;
  mixed.early_hints_103_isolated = false;
  mixed.nel_reporting_suppressed = true;
  mixed.total_profiles = 8;
  mixed.isolated_profiles = 6;
  mixed.isolation_pct = 75.5;

  const std::string expected_mixed =
      R"({"ech_config_partitioned":false,"tls_alps_coherent":true,"early_hints_103_isolated":false,"nel_reporting_suppressed":true,"total_profiles":8,"isolated_profiles":6,"isolation_pct":75.50})";
  Require(prismd::NetworkEchAlpsStatusToJson(mixed) == expected_mixed,
          "mixed NetworkEchAlpsStatusToJson should serialize all keys accurately");

  prismd::NetworkEchAlpsStatus all_false{};
  all_false.ech_config_partitioned = false;
  all_false.tls_alps_coherent = false;
  all_false.early_hints_103_isolated = false;
  all_false.nel_reporting_suppressed = false;
  all_false.total_profiles = 4;
  all_false.isolated_profiles = 1;
  all_false.isolation_pct = 25.25;

  const std::string expected_all_false =
      R"({"ech_config_partitioned":false,"tls_alps_coherent":false,"early_hints_103_isolated":false,"nel_reporting_suppressed":false,"total_profiles":4,"isolated_profiles":1,"isolation_pct":25.25})";
  Require(prismd::NetworkEchAlpsStatusToJson(all_false) == expected_all_false,
          "all-false NetworkEchAlpsStatusToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"ech_config_partitioned":false,"tls_alps_coherent":false,"early_hints_103_isolated":false,"nel_reporting_suppressed":false,"total_profiles":4,"isolated_profiles":1,"isolation_pct":0.00})";

  all_false.isolation_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::NetworkEchAlpsStatusToJson(all_false) == expected_clamped,
          "NetworkEchAlpsStatusToJson must clamp NaN isolation_pct to 0.00");

  all_false.isolation_pct = std::numeric_limits<double>::infinity();
  Require(prismd::NetworkEchAlpsStatusToJson(all_false) == expected_clamped,
          "NetworkEchAlpsStatusToJson must clamp +inf isolation_pct to 0.00");

  all_false.isolation_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::NetworkEchAlpsStatusToJson(all_false) == expected_clamped,
          "NetworkEchAlpsStatusToJson must clamp -inf isolation_pct to 0.00");
}

void TestDeterminismAcrossRepeatedCalls() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DetBeta", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DetGamma", "real-ubuntu24-rtx4060-de", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "determinism test profile ids should be non-empty");

  const prismd::FontSubframeCoherenceReport font_baseline =
      prismd::BuildFontSubframeCoherenceReport(store);
  const std::string font_json_baseline =
      prismd::FontSubframeCoherenceReportToJson(font_baseline);

  const prismd::NetworkEchAlpsStatus ech_baseline =
      prismd::BuildNetworkEchAlpsStatus(store);
  const std::string ech_json_baseline =
      prismd::NetworkEchAlpsStatusToJson(ech_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::FontSubframeCoherenceReport font_repeat =
        prismd::BuildFontSubframeCoherenceReport(store);
    Require(font_repeat.os_bundled_fonts_enforced ==
                font_baseline.os_bundled_fonts_enforced,
            "repeated FontSubframeCoherenceReport os_bundled_fonts_enforced must be deterministic");
    Require(font_repeat.max_exposed_fonts == font_baseline.max_exposed_fonts,
            "repeated FontSubframeCoherenceReport max_exposed_fonts must be deterministic");
    Require(font_repeat.subframe_commit_coarsened ==
                font_baseline.subframe_commit_coarsened,
            "repeated FontSubframeCoherenceReport subframe_commit_coarsened must be deterministic");
    Require(font_repeat.offscreen_canvas_seeded ==
                font_baseline.offscreen_canvas_seeded,
            "repeated FontSubframeCoherenceReport offscreen_canvas_seeded must be deterministic");
    Require(font_repeat.total_profiles == font_baseline.total_profiles,
            "repeated FontSubframeCoherenceReport total_profiles must be deterministic");
    Require(font_repeat.coherent_profiles == font_baseline.coherent_profiles,
            "repeated FontSubframeCoherenceReport coherent_profiles must be deterministic");
    Require(std::fabs(font_repeat.coherence_pct -
                      font_baseline.coherence_pct) < 1e-9,
            "repeated FontSubframeCoherenceReport coherence_pct must be deterministic");
    Require(prismd::FontSubframeCoherenceReportToJson(font_repeat) ==
                font_json_baseline,
            "repeated FontSubframeCoherenceReportToJson must be byte-for-byte deterministic");

    const prismd::NetworkEchAlpsStatus ech_repeat =
        prismd::BuildNetworkEchAlpsStatus(store);
    Require(ech_repeat.ech_config_partitioned ==
                ech_baseline.ech_config_partitioned,
            "repeated NetworkEchAlpsStatus ech_config_partitioned must be deterministic");
    Require(ech_repeat.tls_alps_coherent == ech_baseline.tls_alps_coherent,
            "repeated NetworkEchAlpsStatus tls_alps_coherent must be deterministic");
    Require(ech_repeat.early_hints_103_isolated ==
                ech_baseline.early_hints_103_isolated,
            "repeated NetworkEchAlpsStatus early_hints_103_isolated must be deterministic");
    Require(ech_repeat.nel_reporting_suppressed ==
                ech_baseline.nel_reporting_suppressed,
            "repeated NetworkEchAlpsStatus nel_reporting_suppressed must be deterministic");
    Require(ech_repeat.total_profiles == ech_baseline.total_profiles,
            "repeated NetworkEchAlpsStatus total_profiles must be deterministic");
    Require(ech_repeat.isolated_profiles == ech_baseline.isolated_profiles,
            "repeated NetworkEchAlpsStatus isolated_profiles must be deterministic");
    Require(std::fabs(ech_repeat.isolation_pct - ech_baseline.isolation_pct) <
                1e-9,
            "repeated NetworkEchAlpsStatus isolation_pct must be deterministic");
    Require(prismd::NetworkEchAlpsStatusToJson(ech_repeat) == ech_json_baseline,
            "repeated NetworkEchAlpsStatusToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestFontSubframeCoherenceEmptyStore();
  TestFontSubframeCoherenceSingleProfile();
  TestFontSubframeCoherenceMultiProfileDeletionAndCoverageMath();
  TestFontSubframeCoherenceToJsonCustomAndNonFinite();

  TestNetworkEchAlpsStatusEmptyStore();
  TestNetworkEchAlpsStatusSingleProfile();
  TestNetworkEchAlpsStatusMultiProfileDeletionAndCoverageMath();
  TestNetworkEchAlpsStatusToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_font_subframe_and_ech_alps","status":"PASS"})"
            << "\n";
  return 0;
}
