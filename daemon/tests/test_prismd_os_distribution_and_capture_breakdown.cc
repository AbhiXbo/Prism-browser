// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet OS Distribution Aggregator
// and Built-in Capture OS Family Breakdown

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "capture_os_breakdown.h"
#include "fleet_os_distribution.h"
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
           ("prismd_os_dist_cap_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetOsDistributionEmptyStore() {
  ScopedTempDir temp_dir("fleet_os_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");

  const prismd::FleetOsDistribution dist =
      prismd::BuildFleetOsDistribution(store, anchors);

  Require(dist.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(dist.resolved_profiles == 0,
          "empty store resolved_profiles should be 0");
  Require(dist.unresolved_profiles == 0,
          "empty store unresolved_profiles should be 0");
  Require(dist.unique_os_families == 0,
          "empty store unique_os_families should be 0");
  Require(dist.dominant_os == "none",
          "empty store dominant_os should be \"none\"");
  Require(dist.by_os.empty(),
          "empty store by_os should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"resolved_profiles":0,"unresolved_profiles":0,"unique_os_families":0,"dominant_os":"none","by_os":[]})";
  Require(prismd::FleetOsDistributionToJson(dist) == expected_json,
          "empty FleetOsDistributionToJson should match canonical JSON");
}

void TestFleetOsDistributionSingleResolvedRealAnchor() {
  ScopedTempDir temp_dir("fleet_os_single_real");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  const std::vector<prismd::AnchorSummary> real_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!real_anchors.empty(),
          "LoadBuiltinAnchors should return non-empty anchors");

  std::string expected_os;
  for (const auto& anchor : real_anchors) {
    if (anchor.anchor_id == "real-windows11-rtx4070-us") {
      expected_os = anchor.os_family;
      break;
    }
  }
  Require(!expected_os.empty(),
          "real-windows11-rtx4070-us anchor should exist in built-in samples");

  const prismd::ProfileRecord profile = store.CreateProfile(
      "WinWorkstation", "real-windows11-rtx4070-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");

  const prismd::FleetOsDistribution dist =
      prismd::BuildFleetOsDistribution(store, real_anchors);

  Require(dist.total_profiles == 1,
          "single resolved total_profiles should be 1");
  Require(dist.resolved_profiles == 1,
          "single resolved resolved_profiles should be 1");
  Require(dist.unresolved_profiles == 0,
          "single resolved unresolved_profiles should be 0");
  Require(dist.unique_os_families == 1,
          "single resolved unique_os_families should be 1");
  Require(dist.dominant_os == expected_os,
          "single resolved dominant_os should match real anchor os_family");
  Require(dist.by_os.size() == 1,
          "single resolved by_os should have 1 bucket");
  Require(dist.by_os[0].os_family == expected_os,
          "single resolved bucket os_family should match real anchor");
  Require(dist.by_os[0].count == 1,
          "single resolved bucket count should be 1");
  Require(std::fabs(dist.by_os[0].percentage - 100.0) < 1e-9,
          "single resolved bucket percentage should be 100.0");

  const std::string expected_json =
      "{\"total_profiles\":1,\"resolved_profiles\":1,"
      "\"unresolved_profiles\":0,\"unique_os_families\":1,"
      "\"dominant_os\":\"" +
      expected_os + "\",\"by_os\":[{\"os_family\":\"" + expected_os +
      "\",\"count\":1,\"percentage\":100.00}]}";
  Require(prismd::FleetOsDistributionToJson(dist) == expected_json,
          "single resolved FleetOsDistributionToJson should match canonical JSON");
}

void TestFleetOsDistributionResolvedUnresolvedAndDeleted() {
  ScopedTempDir temp_dir("fleet_os_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  const std::vector<prismd::AnchorSummary> real_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!real_anchors.empty(),
          "LoadBuiltinAnchors should return non-empty anchors");

  std::string win_os;
  for (const auto& anchor : real_anchors) {
    if (anchor.anchor_id == "real-windows11-rtx4070-us") {
      win_os = anchor.os_family;
      break;
    }
  }
  Require(!win_os.empty(),
          "real-windows11-rtx4070-us should exist in built-in samples");

  const prismd::ProfileRecord p_win1 = store.CreateProfile(
      "WinAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_win2 = store.CreateProfile(
      "WinBeta", "real-windows11-rtx4070-us", "gecko");
  const prismd::ProfileRecord p_unresolved = store.CreateProfile(
      "MissingAnchor", "nonexistent-anchor-id-404", "chromium");
  const prismd::ProfileRecord p_empty_anchor = store.CreateProfile(
      "EmptyAnchor", "", "chromium");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedWin", "real-windows11-rtx4070-us", "chromium");

  Require(!p_win1.id.empty() && !p_win2.id.empty() &&
              !p_unresolved.id.empty() && !p_empty_anchor.id.empty() &&
              !p_deleted.id.empty(),
          "all created profiles should have non-empty ids");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted should succeed");

  const prismd::FleetOsDistribution dist =
      prismd::BuildFleetOsDistribution(store, real_anchors);

  Require(dist.total_profiles == 4,
          "mixed total_profiles should be 4 (excluding deleted)");
  Require(dist.resolved_profiles == 2,
          "mixed resolved_profiles should be 2");
  Require(dist.unresolved_profiles == 2,
          "mixed unresolved_profiles should be 2");
  Require(dist.resolved_profiles + dist.unresolved_profiles ==
              dist.total_profiles,
          "resolved + unresolved must equal total_profiles");
  Require(dist.unique_os_families == 2,
          "mixed unique_os_families should be 2");
  Require(dist.by_os.size() == 2,
          "mixed by_os should have 2 buckets");

  // Both buckets have count 2 (50%), so tie-breaker sorts by os_family asc.
  const std::string first_os = (win_os < "unknown") ? win_os : "unknown";
  const std::string second_os = (win_os < "unknown") ? "unknown" : win_os;
  Require(dist.dominant_os == first_os,
          "dominant_os should match first sorted bucket on count tie");
  Require(dist.by_os[0].os_family == first_os && dist.by_os[0].count == 2 &&
              std::fabs(dist.by_os[0].percentage - 50.0) < 1e-9,
          "first bucket should have count 2 and percentage 50.0");
  Require(dist.by_os[1].os_family == second_os && dist.by_os[1].count == 2 &&
              std::fabs(dist.by_os[1].percentage - 50.0) < 1e-9,
          "second bucket should have count 2 and percentage 50.0");

  std::size_t count_sum = 0;
  double pct_sum = 0.0;
  for (const auto& bucket : dist.by_os) {
    count_sum += bucket.count;
    pct_sum += bucket.percentage;
  }
  Require(count_sum == dist.total_profiles,
          "sum of by_os counts must equal total_profiles");
  Require(std::fabs(pct_sum - 100.0) < 1e-6,
          "sum of by_os percentages must equal 100.0");

  const std::string expected_json =
      "{\"total_profiles\":4,\"resolved_profiles\":2,"
      "\"unresolved_profiles\":2,\"unique_os_families\":2,"
      "\"dominant_os\":\"" +
      first_os + "\",\"by_os\":[{\"os_family\":\"" + first_os +
      "\",\"count\":2,\"percentage\":50.00},{\"os_family\":\"" + second_os +
      "\",\"count\":2,\"percentage\":50.00}]}";
  Require(prismd::FleetOsDistributionToJson(dist) == expected_json,
          "mixed FleetOsDistributionToJson should match canonical JSON");
}

void TestFleetOsDistributionControlledMultiOsAndBlankAnchorOs() {
  ScopedTempDir temp_dir("fleet_os_controlled");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"a-mac", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"a-lin", "linux", "NVIDIA RTX 4080", "Europe/Berlin"},
      {"a-blank-os", "", "Unknown GPU", "UTC"},
  };

  store.CreateProfile("Mac1", "a-mac", "chromium");
  store.CreateProfile("Mac2", "a-mac", "gecko");
  store.CreateProfile("Lin1", "a-lin", "chromium");
  store.CreateProfile("BlankOsAnchor", "a-blank-os", "chromium");

  const prismd::FleetOsDistribution dist =
      prismd::BuildFleetOsDistribution(store, anchors);

  Require(dist.total_profiles == 4, "controlled total_profiles should be 4");
  Require(dist.resolved_profiles == 3,
          "controlled resolved_profiles should be 3");
  Require(dist.unresolved_profiles == 1,
          "anchor with empty os_family should count as unresolved");
  Require(dist.unique_os_families == 3,
          "controlled unique_os_families should be 3");
  Require(dist.dominant_os == "macos",
          "controlled dominant_os should be \"macos\"");

  Require(dist.by_os.size() == 3, "controlled by_os should have 3 buckets");
  Require(dist.by_os[0].os_family == "macos" && dist.by_os[0].count == 2 &&
              std::fabs(dist.by_os[0].percentage - 50.0) < 1e-9,
          "by_os[0] should be macos (2, 50%)");
  Require(dist.by_os[1].os_family == "linux" && dist.by_os[1].count == 1 &&
              std::fabs(dist.by_os[1].percentage - 25.0) < 1e-9,
          "by_os[1] should be linux (1, 25%)");
  Require(dist.by_os[2].os_family == "unknown" && dist.by_os[2].count == 1 &&
              std::fabs(dist.by_os[2].percentage - 25.0) < 1e-9,
          "by_os[2] should be unknown (1, 25%)");

  const std::string expected_json =
      R"({"total_profiles":4,"resolved_profiles":3,"unresolved_profiles":1,"unique_os_families":3,"dominant_os":"macos","by_os":[{"os_family":"macos","count":2,"percentage":50.00},{"os_family":"linux","count":1,"percentage":25.00},{"os_family":"unknown","count":1,"percentage":25.00}]})";
  Require(prismd::FleetOsDistributionToJson(dist) == expected_json,
          "controlled FleetOsDistributionToJson should match canonical JSON");
}

void TestFleetOsDistributionToJsonEscapingAndNonFinite() {
  prismd::FleetOsDistribution custom{};
  custom.total_profiles = 2;
  custom.resolved_profiles = 1;
  custom.unresolved_profiles = 1;
  custom.unique_os_families = 2;
  custom.dominant_os = "os\"\\\b\f\n\r\t";
  custom.dominant_os.push_back('\x07');

  prismd::FleetOsBucket b1{};
  b1.os_family = custom.dominant_os;
  b1.count = 1;
  b1.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.by_os.push_back(b1);

  prismd::FleetOsBucket b2{};
  b2.os_family = "inf\"os\\x";
  b2.count = 1;
  b2.percentage = std::numeric_limits<double>::infinity();
  custom.by_os.push_back(b2);

  const std::string expected_json =
      R"({"total_profiles":2,"resolved_profiles":1,"unresolved_profiles":1,"unique_os_families":2,"dominant_os":"os\"\\\b\f\n\r\t\u0007","by_os":[{"os_family":"os\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00},{"os_family":"inf\"os\\x","count":1,"percentage":0.00}]})";
  Require(prismd::FleetOsDistributionToJson(custom) == expected_json,
          "FleetOsDistributionToJson must escape special chars and clamp non-finite doubles to 0.00");
}

void TestCaptureOsBreakdownEmptyAnchors() {
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::CaptureOsBreakdown breakdown =
      prismd::BuildCaptureOsBreakdown(empty_anchors);

  Require(breakdown.total_builtin_captures == 0,
          "empty anchors total_builtin_captures should be 0");
  Require(breakdown.unique_os_families == 0,
          "empty anchors unique_os_families should be 0");
  Require(breakdown.by_os.empty(),
          "empty anchors by_os should be empty");

  const std::string expected_json =
      R"({"total_builtin_captures":0,"unique_os_families":0,"by_os":[]})";
  Require(prismd::CaptureOsBreakdownToJson(breakdown) == expected_json,
          "empty CaptureOsBreakdownToJson should match canonical JSON");
}

void TestCaptureOsBreakdownRealBuiltinAnchors() {
  const std::vector<prismd::AnchorSummary> real_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!real_anchors.empty(),
          "LoadBuiltinAnchors(\"../../tools/capture/samples\") should return non-empty anchors");

  const prismd::CaptureOsBreakdown breakdown =
      prismd::BuildCaptureOsBreakdown(real_anchors);

  Require(breakdown.total_builtin_captures == real_anchors.size(),
          "real anchors total_builtin_captures must equal loaded anchor count");
  Require(breakdown.unique_os_families >= 4,
          "real anchors unique_os_families must be >= 4");
  Require(breakdown.by_os.size() == breakdown.unique_os_families,
          "by_os size must equal unique_os_families");

  std::size_t bucket_count_sum = 0;
  double bucket_pct_sum = 0.0;
  for (std::size_t i = 0; i < breakdown.by_os.size(); ++i) {
    const auto& bucket = breakdown.by_os[i];
    Require(!bucket.os_family.empty(),
            "by_os bucket os_family must be non-empty");
    Require(bucket.count > 0, "by_os bucket count must be > 0");
    Require(bucket.percentage > 0.0 && bucket.percentage <= 100.0,
            "by_os bucket percentage must be in (0, 100]");
    bucket_count_sum += bucket.count;
    bucket_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = breakdown.by_os[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count &&
                   prev.os_family < bucket.os_family),
              "by_os must be sorted by count desc then os_family asc");
    }
  }
  Require(bucket_count_sum == breakdown.total_builtin_captures,
          "sum of by_os bucket counts must equal total_builtin_captures");
  Require(std::fabs(bucket_pct_sum - 100.0) < 1e-6,
          "sum of by_os bucket percentages must equal 100.0");

  const std::string json = prismd::CaptureOsBreakdownToJson(breakdown);
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "real CaptureOsBreakdownToJson must return a JSON object");
  Require(json.find("\"total_builtin_captures\":" +
                    std::to_string(breakdown.total_builtin_captures)) !=
              std::string::npos,
          "real JSON must contain total_builtin_captures");
  Require(json.find("\"unique_os_families\":" +
                    std::to_string(breakdown.unique_os_families)) !=
              std::string::npos,
          "real JSON must contain unique_os_families");
  Require(json.find("\"by_os\":[") != std::string::npos,
          "real JSON must contain by_os array");
  Require(json.find("\"os_family\":\"" + breakdown.by_os[0].os_family + "\"") !=
              std::string::npos,
          "real JSON must contain top by_os os_family");
}

void TestCaptureOsBreakdownControlledAndTieBreaking() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"win-1", "windows", "RTX 4070", "America/New_York"},
      {"win-2", "windows", "RTX 4090", "America/Chicago"},
      {"lin-1", "linux", "Intel UHD", "Europe/Berlin"},
      {"lin-2", "linux", "AMD RX 7900", "Europe/Paris"},
      {"mac-1", "macos", "Apple M3 Pro", "America/Los_Angeles"},
  };

  const prismd::CaptureOsBreakdown breakdown =
      prismd::BuildCaptureOsBreakdown(anchors);

  Require(breakdown.total_builtin_captures == 5,
          "controlled total_builtin_captures should be 5");
  Require(breakdown.unique_os_families == 3,
          "controlled unique_os_families should be 3");
  Require(breakdown.by_os.size() == 3,
          "controlled by_os size should be 3");

  // linux (2) precedes windows (2) alphabetically on count tie.
  Require(breakdown.by_os[0].os_family == "linux" &&
              breakdown.by_os[0].count == 2 &&
              std::fabs(breakdown.by_os[0].percentage - 40.0) < 1e-9,
          "by_os[0] should be linux (2, 40%)");
  Require(breakdown.by_os[1].os_family == "windows" &&
              breakdown.by_os[1].count == 2 &&
              std::fabs(breakdown.by_os[1].percentage - 40.0) < 1e-9,
          "by_os[1] should be windows (2, 40%)");
  Require(breakdown.by_os[2].os_family == "macos" &&
              breakdown.by_os[2].count == 1 &&
              std::fabs(breakdown.by_os[2].percentage - 20.0) < 1e-9,
          "by_os[2] should be macos (1, 20%)");

  const std::string expected_json =
      R"({"total_builtin_captures":5,"unique_os_families":3,"by_os":[{"os_family":"linux","count":2,"percentage":40.00},{"os_family":"windows","count":2,"percentage":40.00},{"os_family":"macos","count":1,"percentage":20.00}]})";
  Require(prismd::CaptureOsBreakdownToJson(breakdown) == expected_json,
          "controlled CaptureOsBreakdownToJson should match canonical JSON");
}

void TestCaptureOsBreakdownToJsonEscapingAndNonFinite() {
  prismd::CaptureOsBreakdown custom{};
  custom.total_builtin_captures = 2;
  custom.unique_os_families = 2;

  prismd::CaptureOsBucket b1{};
  b1.os_family = "os\"\\\b\f\n\r\t";
  b1.os_family.push_back('\x07');
  b1.count = 1;
  b1.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.by_os.push_back(b1);

  prismd::CaptureOsBucket b2{};
  b2.os_family = "neg\"inf\\y";
  b2.count = 1;
  b2.percentage = -std::numeric_limits<double>::infinity();
  custom.by_os.push_back(b2);

  const std::string expected_json =
      R"({"total_builtin_captures":2,"unique_os_families":2,"by_os":[{"os_family":"os\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00},{"os_family":"neg\"inf\\y","count":1,"percentage":0.00}]})";
  Require(prismd::CaptureOsBreakdownToJson(custom) == expected_json,
          "CaptureOsBreakdownToJson must escape special chars and clamp non-finite doubles to 0.00");
}

}  // namespace

int main() {
  TestFleetOsDistributionEmptyStore();
  TestFleetOsDistributionSingleResolvedRealAnchor();
  TestFleetOsDistributionResolvedUnresolvedAndDeleted();
  TestFleetOsDistributionControlledMultiOsAndBlankAnchorOs();
  TestFleetOsDistributionToJsonEscapingAndNonFinite();

  TestCaptureOsBreakdownEmptyAnchors();
  TestCaptureOsBreakdownRealBuiltinAnchors();
  TestCaptureOsBreakdownControlledAndTieBreaking();
  TestCaptureOsBreakdownToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_os_distribution_and_capture_breakdown","status":"PASS"})"
            << "\n";
  return 0;
}
