// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Tag Summary
// and Hardware Anchor Screen Resolution & DPR Summary Aggregator

#include <algorithm>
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
           ("prismd_tag_screen_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

bool HasRawControlChar(const std::string& json) {
  for (char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

void AssertFleetTagInvariants(const prismd::FleetTagSummary& summary) {
  Require(summary.tagged_profiles + summary.untagged_profiles ==
              summary.total_profiles,
          "tagged + untagged must equal total_profiles");
  Require(summary.unique_tags == summary.top_tags.size(),
          "unique_tags must match top_tags.size()");
  Require(std::isfinite(summary.tag_coverage_pct),
          "tag_coverage_pct must be finite");
  Require(summary.tag_coverage_pct >= 0.0 && summary.tag_coverage_pct <= 100.0,
          "tag_coverage_pct must be bounded in [0, 100]");

  if (summary.total_profiles == 0) {
    Require(std::fabs(summary.tag_coverage_pct - 0.0) < 1e-9,
            "zero profiles must have 0.0 tag_coverage_pct");
    Require(summary.top_tags.empty(), "zero profiles must have empty top_tags");
  } else {
    const double expected_cov =
        100.0 * static_cast<double>(summary.tagged_profiles) /
        static_cast<double>(summary.total_profiles);
    Require(std::fabs(summary.tag_coverage_pct - expected_cov) < 1e-9,
            "tag_coverage_pct must equal tagged_profiles / total_profiles * 100");
  }

  for (std::size_t i = 0; i < summary.top_tags.size(); ++i) {
    const auto& bucket = summary.top_tags[i];
    Require(!bucket.tag.empty(), "tag bucket label must be non-empty");
    Require(bucket.count >= 1 && bucket.count <= summary.tagged_profiles &&
                bucket.count <= summary.total_profiles,
            "tag bucket count must be in [1, tagged_profiles]");
    Require(std::isfinite(bucket.percentage),
            "tag bucket percentage must be finite");
    Require(bucket.percentage >= 0.0 && bucket.percentage <= 100.0,
            "tag bucket percentage must be bounded in [0, 100]");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(summary.total_profiles);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "tag bucket percentage must equal count / total_profiles * 100");
    if (i > 0) {
      const auto& prev = summary.top_tags[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.tag < bucket.tag),
              "top_tags must be sorted by count desc then tag asc");
    }
  }
}

void AssertAnchorScreenInvariants(const prismd::AnchorScreenSummary& summary) {
  Require(summary.unique_resolutions == summary.by_resolution.size(),
          "unique_resolutions must equal by_resolution.size()");
  Require(summary.unique_dprs == summary.by_dpr.size(),
          "unique_dprs must equal by_dpr.size()");
  Require(summary.unique_resolutions <= summary.total_anchors,
          "unique_resolutions must not exceed total_anchors");
  Require(summary.unique_dprs <= summary.total_anchors,
          "unique_dprs must not exceed total_anchors");

  auto check_buckets = [&](const std::vector<prismd::AnchorScreenBucket>& vec) {
    std::size_t count_sum = 0;
    double pct_sum = 0.0;
    for (std::size_t i = 0; i < vec.size(); ++i) {
      const auto& bucket = vec[i];
      Require(!bucket.label.empty(), "screen bucket label must be non-empty");
      Require(bucket.count >= 1 && bucket.count <= summary.total_anchors,
              "screen bucket count must be in [1, total_anchors]");
      Require(std::isfinite(bucket.percentage),
              "screen bucket percentage must be finite");
      Require(bucket.percentage > 0.0 && bucket.percentage <= 100.0,
              "screen bucket percentage must be bounded in (0, 100]");
      const double expected_pct =
          100.0 * static_cast<double>(bucket.count) /
          static_cast<double>(summary.total_anchors);
      Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
              "screen bucket percentage must equal count / total_anchors * 100");
      count_sum += bucket.count;
      pct_sum += bucket.percentage;
      if (i > 0) {
        const auto& prev = vec[i - 1];
        Require(prev.count > bucket.count ||
                    (prev.count == bucket.count && prev.label < bucket.label),
                "screen buckets must be sorted by count desc then label asc");
      }
    }
    Require(count_sum == summary.total_anchors,
            "sum of screen bucket counts must equal total_anchors");
    if (summary.total_anchors == 0) {
      Require(std::fabs(pct_sum - 0.0) < 1e-9,
              "empty screen bucket percentage sum must be 0.0");
    } else {
      Require(std::fabs(pct_sum - 100.0) < 1e-6,
              "non-empty screen bucket percentage sum must equal 100.0");
    }
  };

  check_buckets(summary.by_resolution);
  check_buckets(summary.by_dpr);
}

void TestEmptyStoresAndOrphanMetadata() {
  ScopedTempDir temp_dir("empty_stores");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const prismd::FleetTagSummary empty_tag_summary =
      prismd::BuildFleetTagSummary(store, meta_store);
  AssertFleetTagInvariants(empty_tag_summary);
  Require(empty_tag_summary.total_profiles == 0,
          "empty store must report 0 total_profiles");
  const std::string expected_empty_tag_json =
      R"({"total_profiles":0,"tagged_profiles":0,"untagged_profiles":0,"unique_tags":0,"tag_coverage_pct":0.00,"top_tags":[]})";
  Require(prismd::FleetTagSummaryToJson(empty_tag_summary) ==
              expected_empty_tag_json,
          "empty FleetTagSummaryToJson must match canonical JSON");

  // Orphan metadata entries for non-existent profiles must not pollute summary.
  meta_store.SetMeta("ghost-profile-1", "orphan", "prod,vip", "no profile");
  meta_store.SetMeta("ghost-profile-2", "orphan", "beta", "no profile");
  const prismd::FleetTagSummary orphan_summary =
      prismd::BuildFleetTagSummary(store, meta_store);
  AssertFleetTagInvariants(orphan_summary);
  Require(orphan_summary.total_profiles == 0 &&
              orphan_summary.unique_tags == 0 &&
              orphan_summary.top_tags.empty(),
          "orphan metadata must not create phantom profiles or tags");

  // Empty anchor vector.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::AnchorScreenSummary empty_screen_summary =
      prismd::BuildAnchorScreenSummary(empty_anchors);
  AssertAnchorScreenInvariants(empty_screen_summary);
  const std::string expected_empty_screen_json =
      R"({"total_anchors":0,"unique_resolutions":0,"unique_dprs":0,"by_resolution":[],"by_dpr":[]})";
  Require(prismd::AnchorScreenSummaryToJson(empty_screen_summary) ==
              expected_empty_screen_json,
          "empty AnchorScreenSummaryToJson must match canonical JSON");
}

void TestPopulatedFleetTagsWhitespaceDedupeAndDeleted() {
  ScopedTempDir temp_dir("populated_tags");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "AlphaOps", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "BetaOps", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "GammaQA", "real-linux-rtx4080-de", "gecko");
  const prismd::ProfileRecord p4 = store.CreateProfile(
      "DeltaBlank", "real-linux-rtx4080-de", "gecko");
  const prismd::ProfileRecord p5 = store.CreateProfile(
      "EpsilonNoMeta", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_del = store.CreateProfile(
      "DeletedGhost", "real-windows11-rtx4070-us", "chromium");

  // Duplicate tags, leading/trailing whitespace, empty CSV segments, case sensitivity.
  meta_store.SetMeta(p1.id, "ops", "  prod , , eu , prod , \tprod\r\n ", "p1");
  meta_store.SetMeta(p2.id, "ops", "Prod, prod, apac", "p2");
  meta_store.SetMeta(p3.id, "qa", "eu, apac, , ", "p3");
  meta_store.SetMeta(p4.id, "qa", " , \t , \n ", "p4");
  meta_store.SetMeta(p_del.id, "trash", "prod, ghost_tag", "deleted");
  Require(store.DeleteProfile(p_del.id), "deleting p_del must succeed");

  const prismd::FleetTagSummary summary =
      prismd::BuildFleetTagSummary(store, meta_store);
  AssertFleetTagInvariants(summary);

  Require(summary.total_profiles == 5, "total_profiles should be 5");
  Require(summary.tagged_profiles == 3, "tagged_profiles should be 3");
  Require(summary.untagged_profiles == 2, "untagged_profiles should be 2");
  Require(summary.unique_tags == 4,
          "unique_tags should be 4 (apac, eu, prod, Prod)");
  Require(std::fabs(summary.tag_coverage_pct - 60.0) < 1e-9,
          "tag_coverage_pct should be 60.0");

  // Counts: apac=2, eu=2, prod=2, Prod=1. Tie-break lexicographically:
  // "apac" < "eu" < "prod" (ASCII 'a' < 'e' < 'p'), then "Prod" (count 1).
  Require(summary.top_tags.size() == 4, "top_tags must have 4 buckets");
  Require(summary.top_tags[0].tag == "apac" && summary.top_tags[0].count == 2 &&
              std::fabs(summary.top_tags[0].percentage - 40.0) < 1e-9,
          "bucket 0 must be apac (2, 40%)");
  Require(summary.top_tags[1].tag == "eu" && summary.top_tags[1].count == 2 &&
              std::fabs(summary.top_tags[1].percentage - 40.0) < 1e-9,
          "bucket 1 must be eu (2, 40%)");
  Require(summary.top_tags[2].tag == "prod" && summary.top_tags[2].count == 2 &&
              std::fabs(summary.top_tags[2].percentage - 40.0) < 1e-9,
          "bucket 2 must be prod (2, 40%)");
  Require(summary.top_tags[3].tag == "Prod" && summary.top_tags[3].count == 1 &&
              std::fabs(summary.top_tags[3].percentage - 20.0) < 1e-9,
          "bucket 3 must be Prod (1, 20%)");

  const std::string json = prismd::FleetTagSummaryToJson(summary);
  Require(json.find("ghost_tag") == std::string::npos,
          "deleted profile tags must not appear in JSON");
  Require(!HasRawControlChar(json), "JSON must not contain raw control chars");
}

void TestPopulatedAnchorScreensAllOsHeuristics() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"  MacBook-Pro-M3  ", "  MaCoS ", "Apple M3", "America/Los_Angeles"},
      {"mac-studio-ultra", "OSX", "Apple M2 Ultra", "America/New_York"},
      {"mac-air-m2", "darwin", "Apple M2", "Europe/London"},
      {"win-rtx3080-us", "win64", "NVIDIA RTX 3080", "America/Chicago"},
      {"win-office", "Win32", "Intel Iris Xe", "America/New_York"},
      {"win-amd-gaming", "windows", "AMD RX 7900 XT", "Europe/Berlin"},
      {"fedora-4k-ws", "Fedora", "AMD Radeon", "Europe/Paris"},
      {"debian-std", "debian", "Intel UHD", "UTC"},
      {"android-tablet-11", "Android", "Adreno 730", "Asia/Seoul"},
      {"android-pixel-9", "android", "Mali-G715", "Asia/Tokyo"},
      {"iphone-16", "iOS", "Apple GPU", "America/New_York"},
      {"ipad-pro", "iPadOS", "Apple M4", "America/New_York"},
      {"chromebook-14", "CrOS", "Intel UHD", "America/Denver"},
      {"mystery-bsd", "openbsd", "Mesa", "UTC"},
      {"empty-os", "   ", "", "UTC"},
  };

  const prismd::AnchorScreenSummary summary =
      prismd::BuildAnchorScreenSummary(anchors);
  AssertAnchorScreenInvariants(summary);

  Require(summary.total_anchors == 15, "total_anchors must be 15");
  // Expected resolutions:
  // 1512x982: 2 (MacBook-Pro-M3, mac-studio-ultra)
  // 1440x900: 1 (mac-air-m2)
  // 2560x1440: 2 (win-rtx3080-us, win-amd-gaming)
  // 1920x1080: 2 (win-office, debian-std)
  // 3840x2160: 1 (fedora-4k-ws)
  // 1280x800: 1 (android-tablet-11)
  // 412x915: 1 (android-pixel-9)
  // 390x844: 1 (iphone-16)
  // 1024x1366: 1 (ipad-pro)
  // 1366x768: 1 (chromebook-14)
  // unknown: 2 (mystery-bsd, empty-os)
  Require(summary.unique_resolutions == 11,
          "unique_resolutions should be 11 across all heuristic branches");
  // Expected DPRs:
  // 2.0x: 6 (3 macOS + 1 linux 4k + 1 android tablet + 1 ipados)
  // 1.0x: 5 (3 windows + 1 debian std + 1 cros)
  // 3.0x: 2 (1 android phone + 1 ios)
  // unknown: 2 (openbsd + empty-os)
  Require(summary.unique_dprs == 4, "unique_dprs should be 4");
  Require(summary.by_dpr[0].label == "2.0x" && summary.by_dpr[0].count == 6,
          "top DPR bucket should be 2.0x with count 6");
  Require(summary.by_dpr[1].label == "1.0x" && summary.by_dpr[1].count == 5,
          "second DPR bucket should be 1.0x with count 5");
  Require(summary.by_dpr[2].label == "3.0x" && summary.by_dpr[2].count == 2,
          "third DPR bucket should be 3.0x with count 2");
  Require(summary.by_dpr[3].label == "unknown" && summary.by_dpr[3].count == 2,
          "fourth DPR bucket should be unknown with count 2");

  // Also validate against shipped builtin anchors.
  const std::vector<prismd::AnchorSummary> builtin =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!builtin.empty(), "builtin anchor catalog must not be empty");
  const prismd::AnchorScreenSummary builtin_summary =
      prismd::BuildAnchorScreenSummary(builtin);
  AssertAnchorScreenInvariants(builtin_summary);
}

void TestJsonEscapingAndNonFiniteSanitization() {
  // 1. FleetTagSummaryToJson escaping + non-finite values.
  prismd::FleetTagSummary tag_custom{};
  tag_custom.total_profiles = 3;
  tag_custom.tagged_profiles = 3;
  tag_custom.untagged_profiles = 0;
  tag_custom.unique_tags = 3;
  tag_custom.tag_coverage_pct = -std::numeric_limits<double>::infinity();

  prismd::FleetTagBucket tb1{};
  tb1.tag = "inj\",\"count\":999\\path\b\f\n\r\t";
  tb1.tag.push_back('\x01');
  tb1.tag.push_back('\x1f');
  tb1.count = 2;
  tb1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::FleetTagBucket tb2{};
  tb2.tag = "pos-inf";
  tb2.count = 1;
  tb2.percentage = std::numeric_limits<double>::infinity();

  prismd::FleetTagBucket tb3{};
  tb3.tag = "neg-inf";
  tb3.count = 1;
  tb3.percentage = -std::numeric_limits<double>::infinity();

  tag_custom.top_tags = {tb1, tb2, tb3};

  const std::string tag_json = prismd::FleetTagSummaryToJson(tag_custom);
  Require(!HasRawControlChar(tag_json),
          "FleetTagSummaryToJson must escape all control chars < 0x20");
  const std::string expected_tag_json =
      R"({"total_profiles":3,"tagged_profiles":3,"untagged_profiles":0,"unique_tags":3,"tag_coverage_pct":0.00,"top_tags":[{"tag":"inj\",\"count\":999\\path\b\f\n\r\t\u0001\u001f","count":2,"percentage":0.00},{"tag":"pos-inf","count":1,"percentage":0.00},{"tag":"neg-inf","count":1,"percentage":0.00}]})";
  Require(tag_json == expected_tag_json,
          "FleetTagSummaryToJson escaping and non-finite sanitization mismatch");

  // 2. AnchorScreenSummaryToJson escaping + non-finite values.
  prismd::AnchorScreenSummary screen_custom{};
  screen_custom.total_anchors = 2;
  screen_custom.unique_resolutions = 2;
  screen_custom.unique_dprs = 2;

  prismd::AnchorScreenBucket rb1{};
  rb1.label = "1920\"x\\1080\b\f\n\r\t";
  rb1.label.push_back('\x02');
  rb1.label.push_back('\x1b');
  rb1.count = 1;
  rb1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::AnchorScreenBucket rb2{};
  rb2.label = "neg-inf-res";
  rb2.count = 1;
  rb2.percentage = -std::numeric_limits<double>::infinity();

  prismd::AnchorScreenBucket db1{};
  db1.label = "2.0x\"\\\n\t";
  db1.label.push_back('\x07');
  db1.count = 1;
  db1.percentage = std::numeric_limits<double>::infinity();

  prismd::AnchorScreenBucket db2{};
  db2.label = "1.5x";
  db2.count = 1;
  db2.percentage = 50.0;

  screen_custom.by_resolution = {rb1, rb2};
  screen_custom.by_dpr = {db1, db2};

  const std::string screen_json =
      prismd::AnchorScreenSummaryToJson(screen_custom);
  Require(!HasRawControlChar(screen_json),
          "AnchorScreenSummaryToJson must escape all control chars < 0x20");
  const std::string expected_screen_json =
      R"({"total_anchors":2,"unique_resolutions":2,"unique_dprs":2,"by_resolution":[{"label":"1920\"x\\1080\b\f\n\r\t\u0002\u001b","count":1,"percentage":0.00},{"label":"neg-inf-res","count":1,"percentage":0.00}],"by_dpr":[{"label":"2.0x\"\\\n\t\u0007","count":1,"percentage":0.00},{"label":"1.5x","count":1,"percentage":50.00}]})";
  Require(screen_json == expected_screen_json,
          "AnchorScreenSummaryToJson escaping and non-finite sanitization mismatch");
}

void TestBoundedRatiosAcrossFleetSizes() {
  // Single profile, 100% coverage with multiple tags.
  {
    ScopedTempDir temp_dir("bounded_single");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

    const auto p = store.CreateProfile("Solo", "real-win11-us", "chromium");
    meta_store.SetMeta(p.id, "solo", "t1,t2,t3,t1", "multi");

    const auto summary = prismd::BuildFleetTagSummary(store, meta_store);
    AssertFleetTagInvariants(summary);
    Require(std::fabs(summary.tag_coverage_pct - 100.0) < 1e-9,
            "single tagged profile must have 100% coverage");
    for (const auto& b : summary.top_tags) {
      Require(std::fabs(b.percentage - 100.0) < 1e-9,
              "each tag on single profile must have 100% bounded ratio");
    }
  }

  // 17 profiles (prime denominator for repeating decimals) with overlapping tags.
  {
    ScopedTempDir temp_dir("bounded_prime");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

    for (std::size_t i = 0; i < 17; ++i) {
      const auto p = store.CreateProfile(
          "Fleet-" + std::to_string(i), "real-win11-us", "chromium");
      if (i % 3 == 0) {
        meta_store.SetMeta(p.id, "g", "common,mod3", "");
      } else if (i % 3 == 1) {
        meta_store.SetMeta(p.id, "g", "common,mod1", "");
      }
      // i % 3 == 2 left untagged.
    }

    const auto summary = prismd::BuildFleetTagSummary(store, meta_store);
    AssertFleetTagInvariants(summary);
    Require(summary.total_profiles == 17, "prime fleet total_profiles == 17");
    Require(summary.tagged_profiles == 12, "prime fleet tagged_profiles == 12");
    Require(summary.untagged_profiles == 5,
            "prime fleet untagged_profiles == 5");
  }

  // 13 anchors (prime denominator) to verify bounded ratios and 100% sum.
  std::vector<prismd::AnchorSummary> prime_anchors;
  prime_anchors.reserve(13);
  for (std::size_t i = 0; i < 13; ++i) {
    if (i < 5) {
      prime_anchors.push_back({"win-std-" + std::to_string(i), "windows",
                               "Intel UHD", "UTC"});
    } else if (i < 9) {
      prime_anchors.push_back({"mac-pro-" + std::to_string(i), "macos",
                               "Apple M3 Pro", "UTC"});
    } else if (i < 12) {
      prime_anchors.push_back({"android-" + std::to_string(i), "android",
                               "Adreno", "UTC"});
    } else {
      prime_anchors.push_back({"unknown-" + std::to_string(i), "plan9",
                               "VESA", "UTC"});
    }
  }
  const auto screen_summary = prismd::BuildAnchorScreenSummary(prime_anchors);
  AssertAnchorScreenInvariants(screen_summary);
}

void TestDeterminismAcrossRunsAndPermutations() {
  // 1. Fleet tag summary determinism: repeated runs + permuted creation/tag order.
  ScopedTempDir dir_a("det_a");
  ScopedTempDir dir_b("det_b");

  prismd::ProfileStore store_a(dir_a.path / "profiles");
  prismd::ProfileMetaStore meta_a(dir_a.path / "meta");
  const auto a1 = store_a.CreateProfile("P1", "anchor-1", "chromium");
  const auto a2 = store_a.CreateProfile("P2", "anchor-2", "gecko");
  const auto a3 = store_a.CreateProfile("P3", "anchor-3", "chromium");
  meta_a.SetMeta(a1.id, "g", "zeta, alpha, mid", "");
  meta_a.SetMeta(a2.id, "g", "alpha, beta", "");
  meta_a.SetMeta(a3.id, "g", "", "");

  prismd::ProfileStore store_b(dir_b.path / "profiles");
  prismd::ProfileMetaStore meta_b(dir_b.path / "meta");
  const auto b3 = store_b.CreateProfile("P3", "anchor-3", "chromium");
  const auto b2 = store_b.CreateProfile("P2", "anchor-2", "gecko");
  const auto b1 = store_b.CreateProfile("P1", "anchor-1", "chromium");
  meta_b.SetMeta(b2.id, "g", "beta, alpha, beta", "");
  meta_b.SetMeta(b1.id, "g", "mid, zeta, alpha", "");
  meta_b.SetMeta(b3.id, "g", "   ", "");

  const std::string tag_json_a1 =
      prismd::FleetTagSummaryToJson(prismd::BuildFleetTagSummary(store_a, meta_a));
  const std::string tag_json_a2 =
      prismd::FleetTagSummaryToJson(prismd::BuildFleetTagSummary(store_a, meta_a));
  const std::string tag_json_b =
      prismd::FleetTagSummaryToJson(prismd::BuildFleetTagSummary(store_b, meta_b));

  Require(tag_json_a1 == tag_json_a2,
          "repeated FleetTagSummary builds must be byte-for-byte identical");
  Require(tag_json_a1 == tag_json_b,
          "permuted profile/tag insertion order must yield identical FleetTagSummary JSON");

  // 2. Anchor screen summary determinism: forward vs reversed vs rotated input.
  std::vector<prismd::AnchorSummary> anchors = {
      {"win-rtx4070", "windows", "RTX 4070", "America/New_York"},
      {"mac-m3-pro", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"linux-hidpi", "linux", "AMD", "Europe/Berlin"},
      {"linux-std", "ubuntu", "Intel", "Europe/Berlin"},
      {"android-phone", "android", "Adreno", "Asia/Tokyo"},
      {"ios-phone", "ios", "Apple", "America/New_York"},
      {"unknown-dev", "haiku", "Mesa", "UTC"},
  };

  const std::string screen_json_fwd1 =
      prismd::AnchorScreenSummaryToJson(prismd::BuildAnchorScreenSummary(anchors));
  const std::string screen_json_fwd2 =
      prismd::AnchorScreenSummaryToJson(prismd::BuildAnchorScreenSummary(anchors));
  Require(screen_json_fwd1 == screen_json_fwd2,
          "repeated AnchorScreenSummary builds must be byte-for-byte identical");

  std::vector<prismd::AnchorSummary> reversed_anchors(anchors.rbegin(),
                                                      anchors.rend());
  const std::string screen_json_rev = prismd::AnchorScreenSummaryToJson(
      prismd::BuildAnchorScreenSummary(reversed_anchors));
  Require(screen_json_fwd1 == screen_json_rev,
          "reversed anchor vector must yield identical AnchorScreenSummary JSON");

  std::vector<prismd::AnchorSummary> rotated_anchors = anchors;
  std::rotate(rotated_anchors.begin(), rotated_anchors.begin() + 3,
              rotated_anchors.end());
  const std::string screen_json_rot = prismd::AnchorScreenSummaryToJson(
      prismd::BuildAnchorScreenSummary(rotated_anchors));
  Require(screen_json_fwd1 == screen_json_rot,
          "rotated anchor vector must yield identical AnchorScreenSummary JSON");

  // Builtin anchors determinism under reversal.
  const std::vector<prismd::AnchorSummary> builtin =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  std::vector<prismd::AnchorSummary> builtin_rev(builtin.rbegin(),
                                                 builtin.rend());
  Require(prismd::AnchorScreenSummaryToJson(
              prismd::BuildAnchorScreenSummary(builtin)) ==
              prismd::AnchorScreenSummaryToJson(
                  prismd::BuildAnchorScreenSummary(builtin_rev)),
          "builtin anchors screen summary must be invariant under reversal");
}

}  // namespace

int main() {
  TestEmptyStoresAndOrphanMetadata();
  TestPopulatedFleetTagsWhitespaceDedupeAndDeleted();
  TestPopulatedAnchorScreensAllOsHeuristics();
  TestJsonEscapingAndNonFiniteSanitization();
  TestBoundedRatiosAcrossFleetSizes();
  TestDeterminismAcrossRunsAndPermutations();

  std::cout << R"({"suite":"prismd_tag_and_screen_summary_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
