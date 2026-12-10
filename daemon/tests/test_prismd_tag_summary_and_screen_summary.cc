// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Tag Summary
// and Hardware Anchor Screen Resolution & DPR Summary Aggregator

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
#include "anchor_screen_summary.h"
#include "fleet_tag_summary.h"
#include "profile_store.h"
#include "profile_tags.h"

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
           ("prismd_ts_ss_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetTagSummaryEmptyStore() {
  ScopedTempDir temp_dir("tag_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const prismd::FleetTagSummary summary =
      prismd::BuildFleetTagSummary(store, meta_store);

  Require(summary.total_profiles == 0, "empty store total_profiles should be 0");
  Require(summary.tagged_profiles == 0,
          "empty store tagged_profiles should be 0");
  Require(summary.untagged_profiles == 0,
          "empty store untagged_profiles should be 0");
  Require(summary.unique_tags == 0, "empty store unique_tags should be 0");
  Require(std::fabs(summary.tag_coverage_pct - 0.0) < 1e-9,
          "empty store tag_coverage_pct should be 0.0");
  Require(summary.top_tags.empty(), "empty store top_tags should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"tagged_profiles":0,"untagged_profiles":0,"unique_tags":0,"tag_coverage_pct":0.00,"top_tags":[]})";
  Require(prismd::FleetTagSummaryToJson(summary) == expected_json,
          "empty FleetTagSummaryToJson should match canonical JSON");
}

void TestFleetTagSummaryUntaggedProfiles() {
  ScopedTempDir temp_dir("tag_untagged");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "UntaggedNoMeta", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "UntaggedEmptyCsv", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "UntaggedWhitespaceCsv", "real-linux-rtx4080-de", "gecko");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedWithTags", "real-windows11-rtx4070-us", "chromium");

  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() &&
              !p_deleted.id.empty(),
          "created profiles should have non-empty ids");

  meta_store.SetMeta(p2.id, "default", "", "no tags");
  meta_store.SetMeta(p3.id, "default", "  , \t ,  ", "blank csv");
  meta_store.SetMeta(p_deleted.id, "archived", "prod,urgent", "deleted");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted should succeed");

  const prismd::FleetTagSummary summary =
      prismd::BuildFleetTagSummary(store, meta_store);

  Require(summary.total_profiles == 3,
          "untagged store total_profiles should be 3 (excluding deleted)");
  Require(summary.tagged_profiles == 0,
          "untagged store tagged_profiles should be 0");
  Require(summary.untagged_profiles == 3,
          "untagged store untagged_profiles should be 3");
  Require(summary.unique_tags == 0, "untagged store unique_tags should be 0");
  Require(std::fabs(summary.tag_coverage_pct - 0.0) < 1e-9,
          "untagged store tag_coverage_pct should be 0.0");
  Require(summary.top_tags.empty(), "untagged store top_tags should be empty");

  const std::string expected_json =
      R"({"total_profiles":3,"tagged_profiles":0,"untagged_profiles":3,"unique_tags":0,"tag_coverage_pct":0.00,"top_tags":[]})";
  Require(prismd::FleetTagSummaryToJson(summary) == expected_json,
          "untagged FleetTagSummaryToJson should match canonical JSON");
}

void TestFleetTagSummaryTaggedMultipleTagsAndOrdering() {
  ScopedTempDir temp_dir("tag_multiple");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "TaggedOne", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "TaggedTwo", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "TaggedThree", "real-linux-rtx4080-de", "gecko");
  const prismd::ProfileRecord p4 = store.CreateProfile(
      "UntaggedFour", "real-linux-rtx4080-de", "gecko");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedFive", "real-windows11-rtx4070-us", "chromium");

  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() &&
              !p4.id.empty() && !p_deleted.id.empty(),
          "all created profiles should have non-empty ids");

  // Duplicate tag within p1 should be deduplicated per profile; whitespace trimmed.
  meta_store.SetMeta(p1.id, "ops", "prod, eu, prod", "p1");
  meta_store.SetMeta(p2.id, "ops", "  prod ,  alpha , ", "p2");
  meta_store.SetMeta(p3.id, "qa", "zeta, alpha", "p3");
  meta_store.SetMeta(p_deleted.id, "trash", "prod, deleted_only", "p5");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted should succeed");

  const prismd::FleetTagSummary summary =
      prismd::BuildFleetTagSummary(store, meta_store);

  Require(summary.total_profiles == 4,
          "mixed total_profiles should be 4 (excluding deleted)");
  Require(summary.tagged_profiles == 3, "mixed tagged_profiles should be 3");
  Require(summary.untagged_profiles == 1,
          "mixed untagged_profiles should be 1");
  Require(summary.unique_tags == 4,
          "mixed unique_tags should be 4 (alpha, prod, eu, zeta)");
  Require(std::fabs(summary.tag_coverage_pct - 75.0) < 1e-9,
          "mixed tag_coverage_pct should be 75.0");

  // Deterministic order: count desc, then tag asc
  // alpha (2, 50%), prod (2, 50%), eu (1, 25%), zeta (1, 25%)
  Require(summary.top_tags.size() == 4, "top_tags should have 4 buckets");
  Require(summary.top_tags[0].tag == "alpha" &&
              summary.top_tags[0].count == 2 &&
              std::fabs(summary.top_tags[0].percentage - 50.0) < 1e-9,
          "first tag bucket should be alpha (2, 50%)");
  Require(summary.top_tags[1].tag == "prod" &&
              summary.top_tags[1].count == 2 &&
              std::fabs(summary.top_tags[1].percentage - 50.0) < 1e-9,
          "second tag bucket should be prod (2, 50%)");
  Require(summary.top_tags[2].tag == "eu" &&
              summary.top_tags[2].count == 1 &&
              std::fabs(summary.top_tags[2].percentage - 25.0) < 1e-9,
          "third tag bucket should be eu (1, 25%)");
  Require(summary.top_tags[3].tag == "zeta" &&
              summary.top_tags[3].count == 1 &&
              std::fabs(summary.top_tags[3].percentage - 25.0) < 1e-9,
          "fourth tag bucket should be zeta (1, 25%)");

  const std::string expected_json =
      R"({"total_profiles":4,"tagged_profiles":3,"untagged_profiles":1,"unique_tags":4,"tag_coverage_pct":75.00,"top_tags":[{"tag":"alpha","count":2,"percentage":50.00},{"tag":"prod","count":2,"percentage":50.00},{"tag":"eu","count":1,"percentage":25.00},{"tag":"zeta","count":1,"percentage":25.00}]})";
  Require(prismd::FleetTagSummaryToJson(summary) == expected_json,
          "mixed FleetTagSummaryToJson should match canonical JSON");
}

void TestFleetTagSummaryToJsonEscapingAndNonFinite() {
  prismd::FleetTagSummary custom{};
  custom.total_profiles = 2;
  custom.tagged_profiles = 1;
  custom.untagged_profiles = 1;
  custom.unique_tags = 2;
  custom.tag_coverage_pct = std::numeric_limits<double>::quiet_NaN();

  prismd::FleetTagBucket b1{};
  b1.tag = "t\"\\\b\f\n\r\t";
  b1.tag.push_back('\x07');
  b1.count = 1;
  b1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::FleetTagBucket b2{};
  b2.tag = "ok";
  b2.count = 1;
  b2.percentage = std::numeric_limits<double>::infinity();

  custom.top_tags = {b1, b2};

  const std::string expected_json =
      R"({"total_profiles":2,"tagged_profiles":1,"untagged_profiles":1,"unique_tags":2,"tag_coverage_pct":0.00,"top_tags":[{"tag":"t\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00},{"tag":"ok","count":1,"percentage":0.00}]})";
  Require(prismd::FleetTagSummaryToJson(custom) == expected_json,
          "FleetTagSummaryToJson must escape special chars and clamp non-finite doubles to 0.00");
}

void TestAnchorScreenSummaryEmptyVector() {
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::AnchorScreenSummary summary =
      prismd::BuildAnchorScreenSummary(empty_anchors);

  Require(summary.total_anchors == 0, "empty total_anchors should be 0");
  Require(summary.unique_resolutions == 0,
          "empty unique_resolutions should be 0");
  Require(summary.unique_dprs == 0, "empty unique_dprs should be 0");
  Require(summary.by_resolution.empty(),
          "empty by_resolution should be empty");
  Require(summary.by_dpr.empty(), "empty by_dpr should be empty");

  const std::string expected_json =
      R"({"total_anchors":0,"unique_resolutions":0,"unique_dprs":0,"by_resolution":[],"by_dpr":[]})";
  Require(prismd::AnchorScreenSummaryToJson(summary) == expected_json,
          "empty AnchorScreenSummaryToJson should match canonical JSON");
}

void TestAnchorScreenSummaryControlledAnchors() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"real-win11-rtx4070-us", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"real-win11-uhd-us", "Windows", "Intel UHD 770", "America/Chicago"},
      {"real-mac15-m3pro-us", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"real-mac15-m2air-us", "darwin", "Apple M2", "America/New_York"},
      {"real-linux-std-de", "linux", "AMD Radeon", "Europe/Berlin"},
      {"real-linux-hidpi-de", "ubuntu", "AMD Radeon", "Europe/Berlin"},
      {"real-android-phone-jp", "android", "Adreno 740", "Asia/Tokyo"},
      {"real-unknown-os", "freebsd", "Mesa", "UTC"},
  };

  const prismd::AnchorScreenSummary summary =
      prismd::BuildAnchorScreenSummary(anchors);

  Require(summary.total_anchors == 8, "controlled total_anchors should be 8");
  Require(summary.unique_resolutions == 7,
          "controlled unique_resolutions should be 7");
  Require(summary.unique_dprs == 4, "controlled unique_dprs should be 4");

  Require(summary.by_resolution.size() == 7,
          "controlled by_resolution should have 7 buckets");
  Require(summary.by_resolution[0].label == "1920x1080" &&
              summary.by_resolution[0].count == 2 &&
              std::fabs(summary.by_resolution[0].percentage - 25.0) < 1e-9,
          "first resolution bucket should be 1920x1080 (2, 25%)");
  Require(summary.by_resolution[1].label == "1440x900" &&
              summary.by_resolution[1].count == 1 &&
              std::fabs(summary.by_resolution[1].percentage - 12.5) < 1e-9,
          "second resolution bucket should be 1440x900 (1, 12.5%)");
  Require(summary.by_resolution[2].label == "1512x982" &&
              summary.by_resolution[2].count == 1,
          "third resolution bucket should be 1512x982 (1)");
  Require(summary.by_resolution[3].label == "2560x1440" &&
              summary.by_resolution[3].count == 1,
          "fourth resolution bucket should be 2560x1440 (1)");
  Require(summary.by_resolution[4].label == "3840x2160" &&
              summary.by_resolution[4].count == 1,
          "fifth resolution bucket should be 3840x2160 (1)");
  Require(summary.by_resolution[5].label == "412x915" &&
              summary.by_resolution[5].count == 1,
          "sixth resolution bucket should be 412x915 (1)");
  Require(summary.by_resolution[6].label == "unknown" &&
              summary.by_resolution[6].count == 1,
          "seventh resolution bucket should be unknown (1)");

  Require(summary.by_dpr.size() == 4,
          "controlled by_dpr should have 4 buckets");
  Require(summary.by_dpr[0].label == "1.0x" &&
              summary.by_dpr[0].count == 3 &&
              std::fabs(summary.by_dpr[0].percentage - 37.5) < 1e-9,
          "first DPR bucket should be 1.0x (3, 37.5%)");
  Require(summary.by_dpr[1].label == "2.0x" &&
              summary.by_dpr[1].count == 3 &&
              std::fabs(summary.by_dpr[1].percentage - 37.5) < 1e-9,
          "second DPR bucket should be 2.0x (3, 37.5%)");
  Require(summary.by_dpr[2].label == "3.0x" &&
              summary.by_dpr[2].count == 1 &&
              std::fabs(summary.by_dpr[2].percentage - 12.5) < 1e-9,
          "third DPR bucket should be 3.0x (1, 12.5%)");
  Require(summary.by_dpr[3].label == "unknown" &&
              summary.by_dpr[3].count == 1 &&
              std::fabs(summary.by_dpr[3].percentage - 12.5) < 1e-9,
          "fourth DPR bucket should be unknown (1, 12.5%)");

  const std::string expected_json =
      R"({"total_anchors":8,"unique_resolutions":7,"unique_dprs":4,"by_resolution":[{"label":"1920x1080","count":2,"percentage":25.00},{"label":"1440x900","count":1,"percentage":12.50},{"label":"1512x982","count":1,"percentage":12.50},{"label":"2560x1440","count":1,"percentage":12.50},{"label":"3840x2160","count":1,"percentage":12.50},{"label":"412x915","count":1,"percentage":12.50},{"label":"unknown","count":1,"percentage":12.50}],"by_dpr":[{"label":"1.0x","count":3,"percentage":37.50},{"label":"2.0x","count":3,"percentage":37.50},{"label":"3.0x","count":1,"percentage":12.50},{"label":"unknown","count":1,"percentage":12.50}]})";
  Require(prismd::AnchorScreenSummaryToJson(summary) == expected_json,
          "controlled AnchorScreenSummaryToJson should match canonical JSON");
}

void TestAnchorScreenSummaryRealBuiltinAnchors() {
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors(\"../../tools/capture/samples\") should return non-empty anchors");

  const prismd::AnchorScreenSummary summary =
      prismd::BuildAnchorScreenSummary(anchors);

  Require(summary.total_anchors == anchors.size(),
          "real anchors total_anchors should match loaded anchor count");
  Require(summary.unique_resolutions == summary.by_resolution.size(),
          "unique_resolutions should equal by_resolution.size()");
  Require(summary.unique_dprs == summary.by_dpr.size(),
          "unique_dprs should equal by_dpr.size()");
  Require(summary.unique_resolutions > 0,
          "real anchors unique_resolutions should be > 0");
  Require(summary.unique_dprs > 0,
          "real anchors unique_dprs should be > 0");
  Require(summary.unique_resolutions <= summary.total_anchors,
          "unique_resolutions must not exceed total_anchors");
  Require(summary.unique_dprs <= summary.total_anchors,
          "unique_dprs must not exceed total_anchors");

  std::size_t res_count_sum = 0;
  double res_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_resolution.size(); ++i) {
    const auto& bucket = summary.by_resolution[i];
    Require(!bucket.label.empty(), "resolution bucket label must be non-empty");
    Require(bucket.count > 0, "resolution bucket count must be > 0");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(summary.total_anchors);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "resolution bucket percentage should match count / total_anchors * 100");
    res_count_sum += bucket.count;
    res_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_resolution[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.label < bucket.label),
              "by_resolution must be sorted by count desc then label asc");
    }
  }
  Require(res_count_sum == summary.total_anchors,
          "sum of by_resolution bucket counts must equal total_anchors");
  Require(std::fabs(res_pct_sum - 100.0) < 1e-6,
          "sum of by_resolution percentages must equal 100.0");

  std::size_t dpr_count_sum = 0;
  double dpr_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_dpr.size(); ++i) {
    const auto& bucket = summary.by_dpr[i];
    Require(!bucket.label.empty(), "DPR bucket label must be non-empty");
    Require(bucket.count > 0, "DPR bucket count must be > 0");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(summary.total_anchors);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "DPR bucket percentage should match count / total_anchors * 100");
    dpr_count_sum += bucket.count;
    dpr_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_dpr[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.label < bucket.label),
              "by_dpr must be sorted by count desc then label asc");
    }
  }
  Require(dpr_count_sum == summary.total_anchors,
          "sum of by_dpr bucket counts must equal total_anchors");
  Require(std::fabs(dpr_pct_sum - 100.0) < 1e-6,
          "sum of by_dpr percentages must equal 100.0");

  const std::string json = prismd::AnchorScreenSummaryToJson(summary);
  const std::string expected_prefix =
      "{\"total_anchors\":" + std::to_string(summary.total_anchors) +
      ",\"unique_resolutions\":" + std::to_string(summary.unique_resolutions) +
      ",\"unique_dprs\":" + std::to_string(summary.unique_dprs) +
      ",\"by_resolution\":[";
  Require(json.find(expected_prefix) == 0,
          "real anchors AnchorScreenSummaryToJson should start with expected counts");
  Require(json.find(",\"by_dpr\":[") != std::string::npos,
          "real anchors AnchorScreenSummaryToJson should include by_dpr array");
  Require(json.back() == '}',
          "real anchors AnchorScreenSummaryToJson should end with closing brace");

  for (const auto& bucket : summary.by_resolution) {
    Require(json.find("\"" + bucket.label + "\"") != std::string::npos,
            "real anchors JSON must contain each resolution bucket label");
  }
  for (const auto& bucket : summary.by_dpr) {
    Require(json.find("\"" + bucket.label + "\"") != std::string::npos,
            "real anchors JSON must contain each DPR bucket label");
  }
}

void TestAnchorScreenSummaryToJsonEscapingAndNonFinite() {
  prismd::AnchorScreenSummary custom{};
  custom.total_anchors = 1;
  custom.unique_resolutions = 1;
  custom.unique_dprs = 1;

  prismd::AnchorScreenBucket res{};
  res.label = "res\"\\\b\f\n\r\t";
  res.label.push_back('\x07');
  res.count = 1;
  res.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.by_resolution.push_back(res);

  prismd::AnchorScreenBucket dpr{};
  dpr.label = "dpr/\"2\"\\x";
  dpr.count = 1;
  dpr.percentage = std::numeric_limits<double>::infinity();
  custom.by_dpr.push_back(dpr);

  const std::string expected_json =
      R"({"total_anchors":1,"unique_resolutions":1,"unique_dprs":1,"by_resolution":[{"label":"res\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00}],"by_dpr":[{"label":"dpr/\"2\"\\x","count":1,"percentage":0.00}]})";
  Require(prismd::AnchorScreenSummaryToJson(custom) == expected_json,
          "AnchorScreenSummaryToJson must escape special chars and clamp non-finite doubles to 0.00");
}

}  // namespace

int main() {
  TestFleetTagSummaryEmptyStore();
  TestFleetTagSummaryUntaggedProfiles();
  TestFleetTagSummaryTaggedMultipleTagsAndOrdering();
  TestFleetTagSummaryToJsonEscapingAndNonFinite();

  TestAnchorScreenSummaryEmptyVector();
  TestAnchorScreenSummaryControlledAnchors();
  TestAnchorScreenSummaryRealBuiltinAnchors();
  TestAnchorScreenSummaryToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_tag_summary_and_screen_summary","status":"PASS"})"
            << "\n";
  return 0;
}
