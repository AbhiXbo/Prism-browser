// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 edge-case unit tests for anchor_recommender.h and anchor_compat.h.

#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "anchor_compat.h"
#include "anchor_recommender.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

void TestRecommendAnchorsEmptyCatalog() {
  const std::vector<prismd::AnchorSummary> empty_catalog;

  REQUIRE(prismd::RecommendAnchors(empty_catalog, "", "").empty());
  REQUIRE(prismd::RecommendAnchors(empty_catalog, "windows", "rtx", 5).empty());
  REQUIRE(prismd::RecommendAnchors(empty_catalog, "", "", 0).empty());
}

void TestRecommendAnchorsUnknownOsAndUnmatchedGpu() {
  const std::vector<prismd::AnchorSummary> catalog = {
      {"win-rtx-4070", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"mac-m4-pro", "macos", "Apple M4 Pro", "America/Los_Angeles"},
      {"lin-rx-7800", "linux", "AMD Radeon RX 7800 XT", "Europe/Berlin"},
  };

  // Unknown OS family returns empty.
  REQUIRE(prismd::RecommendAnchors(catalog, "solaris", "", 5).empty());
  REQUIRE(prismd::RecommendAnchors(catalog, "freebsd", "rtx", 5).empty());

  // Partial OS prefix does not match (EqualsIgnoreCase requires exact OS match).
  REQUIRE(prismd::RecommendAnchors(catalog, "win", "", 5).empty());

  // Valid OS with unmatched GPU keyword returns empty.
  REQUIRE(prismd::RecommendAnchors(catalog, "windows", "radeon", 5).empty());

  // GPU keyword longer than any renderer string returns empty.
  REQUIRE(prismd::RecommendAnchors(
              catalog, "windows",
              "NVIDIA GeForce RTX 4070 Super Ti Ultra Founders Edition Overclocked", 5)
              .empty());
}

void TestRecommendAnchorsRankingStabilityAndLimits() {
  const std::vector<prismd::AnchorSummary> catalog = {
      {"win-rtx-4090", "Windows", "NVIDIA GeForce RTX 4090", "America/Chicago"},
      {"win-rtx-3060", "windows", "NVIDIA GeForce RTX 3060", "America/Denver"},
      {"win-rtx-4070", "WINDOWS", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"win-rtx-4080", "windows", "NVIDIA GeForce RTX 4080", "America/Phoenix"},
      {"win-rtx-4060", "windows", "NVIDIA GeForce RTX 4060", "America/Detroit"},
      {"win-rtx-3080", "windows", "NVIDIA GeForce RTX 3080", "America/Los_Angeles"},
      {"win-rtx-3070", "windows", "NVIDIA GeForce RTX 3070", "America/Boise"},
      {"mac-m4-pro", "macos", "Apple M4 Pro", "America/Los_Angeles"},
  };

  // Default limit is 5, case-insensitive OS and GPU filtering, sorted ascending by anchor_id.
  const auto default_limited = prismd::RecommendAnchors(catalog, "WiNdOwS", "rTx");
  REQUIRE(default_limited.size() == 5);
  REQUIRE(default_limited[0].anchor_id == "win-rtx-3060");
  REQUIRE(default_limited[1].anchor_id == "win-rtx-3070");
  REQUIRE(default_limited[2].anchor_id == "win-rtx-3080");
  REQUIRE(default_limited[3].anchor_id == "win-rtx-4060");
  REQUIRE(default_limited[4].anchor_id == "win-rtx-4070");

  // Explicit limit = 1 returns lexicographically smallest matching anchor_id.
  const auto top_one = prismd::RecommendAnchors(catalog, "windows", "RTX", 1);
  REQUIRE(top_one.size() == 1);
  REQUIRE(top_one[0].anchor_id == "win-rtx-3060");

  // Explicit limit = 0 disables truncation and returns all matching anchors sorted.
  const auto unlimited = prismd::RecommendAnchors(catalog, "windows", "nvidia", 0);
  REQUIRE(unlimited.size() == 7);
  REQUIRE(unlimited.front().anchor_id == "win-rtx-3060");
  REQUIRE(unlimited.back().anchor_id == "win-rtx-4090");

  // Empty OS + empty GPU matches all catalog entries when limit exceeds catalog size.
  const auto all_anchors = prismd::RecommendAnchors(catalog, "", "", 100);
  REQUIRE(all_anchors.size() == catalog.size());
  REQUIRE(all_anchors.front().anchor_id == "mac-m4-pro");
  REQUIRE(all_anchors.back().anchor_id == "win-rtx-4090");

  // Empty OS + specific GPU matches across OSes (case-insensitive substring).
  const auto apple_only = prismd::RecommendAnchors(catalog, "", "m4 PRO", 5);
  REQUIRE(apple_only.size() == 1);
  REQUIRE(apple_only[0].anchor_id == "mac-m4-pro");

  // Duplicate anchor_id preserves original relative order via std::stable_sort.
  const std::vector<prismd::AnchorSummary> dup_catalog = {
      {"dup-anchor", "windows", "NVIDIA RTX First", "America/New_York"},
      {"aaa-anchor", "windows", "NVIDIA RTX Zero", "America/Chicago"},
      {"dup-anchor", "windows", "NVIDIA RTX Second", "Europe/London"},
  };
  const auto stable_ranked = prismd::RecommendAnchors(dup_catalog, "windows", "rtx", 0);
  REQUIRE(stable_ranked.size() == 3);
  REQUIRE(stable_ranked[0].anchor_id == "aaa-anchor");
  REQUIRE(stable_ranked[1].anchor_id == "dup-anchor");
  REQUIRE(stable_ranked[1].gpu_renderer == "NVIDIA RTX First");
  REQUIRE(stable_ranked[2].anchor_id == "dup-anchor");
  REQUIRE(stable_ranked[2].gpu_renderer == "NVIDIA RTX Second");
}

void TestCheckAnchorCompatibilityEmptyCatalog() {
  const std::vector<prismd::AnchorSummary> empty_catalog;

  // Missing anchor with valid engine.
  const auto missing_anchor =
      prismd::CheckAnchorCompatibility(empty_catalog, "win-rtx-4070", "chromium");
  REQUIRE(!missing_anchor.compatible);
  REQUIRE(!missing_anchor.anchor_found);
  REQUIRE(missing_anchor.anchor_id == "win-rtx-4070");
  REQUIRE(missing_anchor.engine_flavor == "chromium");
  REQUIRE(missing_anchor.os_family.empty());
  REQUIRE(missing_anchor.notes == "Anchor not found in catalog.");

  // Missing anchor AND invalid engine.
  const auto both_invalid =
      prismd::CheckAnchorCompatibility(empty_catalog, "win-rtx-4070", "webkit");
  REQUIRE(!both_invalid.compatible);
  REQUIRE(!both_invalid.anchor_found);
  REQUIRE(both_invalid.anchor_id == "win-rtx-4070");
  REQUIRE(both_invalid.engine_flavor == "webkit");
  REQUIRE(both_invalid.os_family.empty());
  REQUIRE(both_invalid.notes ==
          "Anchor not found in catalog and unsupported engine flavor (expected 'chromium' or 'gecko').");
}

void TestCheckAnchorCompatibilityScoringAndBoundaries() {
  const std::vector<prismd::AnchorSummary> catalog = {
      {"win-rtx-4070", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"mac-m4-pro", "macos", "Apple M4 Pro", "America/Los_Angeles"},
      {"custom-os-anchor", "plan9", "Mesa llvmpipe", "UTC"},
      {"dup-id", "linux", "AMD Radeon RX 7800 XT", "Europe/Berlin"},
      {"dup-id", "windows", "Intel Arc A770", "America/Chicago"},
  };

  // Valid anchor + valid engines (exact and mixed case).
  const auto ok_chromium =
      prismd::CheckAnchorCompatibility(catalog, "win-rtx-4070", "chromium");
  REQUIRE(ok_chromium.compatible);
  REQUIRE(ok_chromium.anchor_found);
  REQUIRE(ok_chromium.anchor_id == "win-rtx-4070");
  REQUIRE(ok_chromium.engine_flavor == "chromium");
  REQUIRE(ok_chromium.os_family == "windows");
  REQUIRE(ok_chromium.notes == "Compatible.");

  const auto ok_gecko_mixed =
      prismd::CheckAnchorCompatibility(catalog, "mac-m4-pro", "GeCkO");
  REQUIRE(ok_gecko_mixed.compatible);
  REQUIRE(ok_gecko_mixed.anchor_found);
  REQUIRE(ok_gecko_mixed.engine_flavor == "GeCkO");
  REQUIRE(ok_gecko_mixed.os_family == "macos");
  REQUIRE(ok_gecko_mixed.notes == "Compatible.");

  const auto ok_chromium_upper =
      prismd::CheckAnchorCompatibility(catalog, "custom-os-anchor", "CHROMIUM");
  REQUIRE(ok_chromium_upper.compatible);
  REQUIRE(ok_chromium_upper.anchor_found);
  REQUIRE(ok_chromium_upper.os_family == "plan9");
  REQUIRE(ok_chromium_upper.notes == "Compatible.");

  // Duplicate anchor_id resolves to the first matching entry.
  const auto dup_result = prismd::CheckAnchorCompatibility(catalog, "dup-id", "gecko");
  REQUIRE(dup_result.compatible);
  REQUIRE(dup_result.anchor_found);
  REQUIRE(dup_result.os_family == "linux");

  // Anchor ID lookup is case-sensitive.
  const auto wrong_case_id =
      prismd::CheckAnchorCompatibility(catalog, "WIN-RTX-4070", "chromium");
  REQUIRE(!wrong_case_id.compatible);
  REQUIRE(!wrong_case_id.anchor_found);
  REQUIRE(wrong_case_id.os_family.empty());
  REQUIRE(wrong_case_id.notes == "Anchor not found in catalog.");

  // Valid anchor + unsupported / empty / padded engine flavors.
  const auto empty_engine = prismd::CheckAnchorCompatibility(catalog, "win-rtx-4070", "");
  REQUIRE(!empty_engine.compatible);
  REQUIRE(empty_engine.anchor_found);
  REQUIRE(empty_engine.os_family == "windows");
  REQUIRE(empty_engine.notes ==
          "Unsupported engine flavor (expected 'chromium' or 'gecko').");

  const auto padded_engine =
      prismd::CheckAnchorCompatibility(catalog, "win-rtx-4070", " chromium ");
  REQUIRE(!padded_engine.compatible);
  REQUIRE(padded_engine.anchor_found);
  REQUIRE(padded_engine.os_family == "windows");
  REQUIRE(padded_engine.notes ==
          "Unsupported engine flavor (expected 'chromium' or 'gecko').");

  // Empty anchor_id + invalid engine flavor triggers combined diagnostic.
  const auto empty_both = prismd::CheckAnchorCompatibility(catalog, "", "");
  REQUIRE(!empty_both.compatible);
  REQUIRE(!empty_both.anchor_found);
  REQUIRE(empty_both.os_family.empty());
  REQUIRE(empty_both.notes ==
          "Anchor not found in catalog and unsupported engine flavor (expected 'chromium' or 'gecko').");
}

}  // namespace

int main() {
  TestRecommendAnchorsEmptyCatalog();
  TestRecommendAnchorsUnknownOsAndUnmatchedGpu();
  TestRecommendAnchorsRankingStabilityAndLimits();
  TestCheckAnchorCompatibilityEmptyCatalog();
  TestCheckAnchorCompatibilityScoringAndBoundaries();

  std::cout << R"({"suite":"prismd_anchor_recommender_and_compat_edge_cases","status":"PASS"})"
            << '\n';
  return 0;
}
