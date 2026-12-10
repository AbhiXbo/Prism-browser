// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet OS Distribution Aggregator
// and Built-in Capture OS Family Breakdown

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
           ("prismd_os_dist_cap_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

bool HasRawControlChar(const std::string& json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

void AssertFleetOsDistributionInvariants(
    const prismd::FleetOsDistribution& dist) {
  Require(dist.resolved_profiles + dist.unresolved_profiles ==
              dist.total_profiles,
          "resolved_profiles + unresolved_profiles must equal total_profiles");
  Require(dist.unique_os_families == dist.by_os.size(),
          "unique_os_families must equal by_os.size()");
  Require(dist.unique_os_families <= dist.total_profiles,
          "unique_os_families must not exceed total_profiles");

  if (dist.total_profiles == 0) {
    Require(dist.dominant_os == "none",
            "empty fleet must have dominant_os == \"none\"");
    Require(dist.by_os.empty(), "empty fleet must have empty by_os");
    return;
  }

  Require(!dist.by_os.empty(), "non-empty fleet must have non-empty by_os");
  Require(dist.dominant_os == dist.by_os.front().os_family,
          "dominant_os must match first sorted by_os bucket");

  std::size_t count_sum = 0;
  double pct_sum = 0.0;
  for (std::size_t i = 0; i < dist.by_os.size(); ++i) {
    const auto& bucket = dist.by_os[i];
    Require(!bucket.os_family.empty(),
            "fleet by_os bucket os_family must be non-empty");
    Require(bucket.count >= 1 && bucket.count <= dist.total_profiles,
            "fleet by_os bucket count must be in [1, total_profiles]");
    Require(std::isfinite(bucket.percentage),
            "fleet by_os bucket percentage must be finite");
    Require(bucket.percentage > 0.0 && bucket.percentage <= 100.0,
            "fleet by_os bucket percentage must be bounded in (0, 100]");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(dist.total_profiles);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "fleet by_os bucket percentage must equal count / total * 100");
    count_sum += bucket.count;
    pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = dist.by_os[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count &&
                   prev.os_family < bucket.os_family),
              "fleet by_os must be sorted by count desc then os_family asc");
    }
  }

  Require(count_sum == dist.total_profiles,
          "sum of fleet by_os counts must equal total_profiles");
  Require(std::fabs(pct_sum - 100.0) < 1e-6,
          "sum of fleet by_os percentages must equal 100.0");
}

void AssertCaptureOsBreakdownInvariants(
    const prismd::CaptureOsBreakdown& breakdown) {
  Require(breakdown.unique_os_families == breakdown.by_os.size(),
          "capture unique_os_families must equal by_os.size()");
  Require(breakdown.unique_os_families <= breakdown.total_builtin_captures,
          "capture unique_os_families must not exceed total_builtin_captures");

  if (breakdown.total_builtin_captures == 0) {
    Require(breakdown.by_os.empty(),
            "empty captures must have empty by_os");
    return;
  }

  Require(!breakdown.by_os.empty(),
          "non-empty captures must have non-empty by_os");

  std::size_t count_sum = 0;
  double pct_sum = 0.0;
  for (std::size_t i = 0; i < breakdown.by_os.size(); ++i) {
    const auto& bucket = breakdown.by_os[i];
    Require(bucket.count >= 1 &&
                bucket.count <= breakdown.total_builtin_captures,
            "capture by_os bucket count must be in [1, total_builtin_captures]");
    Require(std::isfinite(bucket.percentage),
            "capture by_os bucket percentage must be finite");
    Require(bucket.percentage > 0.0 && bucket.percentage <= 100.0,
            "capture by_os bucket percentage must be bounded in (0, 100]");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(breakdown.total_builtin_captures);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "capture by_os bucket percentage must equal count / total * 100");
    count_sum += bucket.count;
    pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = breakdown.by_os[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count &&
                   prev.os_family < bucket.os_family),
              "capture by_os must be sorted by count desc then os_family asc");
    }
  }

  Require(count_sum == breakdown.total_builtin_captures,
          "sum of capture by_os counts must equal total_builtin_captures");
  Require(std::fabs(pct_sum - 100.0) < 1e-6,
          "sum of capture by_os percentages must equal 100.0");
}

void TestEmptyStoresAndEmptyCaptures() {
  ScopedTempDir temp_dir("empty_stores_captures");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const std::string expected_empty_fleet_json =
      R"({"total_profiles":0,"resolved_profiles":0,"unresolved_profiles":0,"unique_os_families":0,"dominant_os":"none","by_os":[]})";

  // 1. Empty store + empty anchor catalog.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::FleetOsDistribution empty_dist =
      prismd::BuildFleetOsDistribution(store, empty_anchors);
  AssertFleetOsDistributionInvariants(empty_dist);
  Require(empty_dist.total_profiles == 0 && empty_dist.resolved_profiles == 0 &&
              empty_dist.unresolved_profiles == 0 &&
              empty_dist.unique_os_families == 0 &&
              empty_dist.dominant_os == "none" && empty_dist.by_os.empty(),
          "empty store + empty catalog must yield zeroed FleetOsDistribution");
  Require(prismd::FleetOsDistributionToJson(empty_dist) ==
              expected_empty_fleet_json,
          "empty FleetOsDistributionToJson must match canonical JSON");

  // 2. Empty store + catalog containing only blank anchor_id or blank os_family.
  const std::vector<prismd::AnchorSummary> blank_anchors = {
      {"", "windows", "GPU-A", "UTC"},
      {"blank-os-anchor", "", "GPU-B", "UTC"},
      {"", "", "GPU-C", "UTC"},
  };
  const prismd::FleetOsDistribution blank_dist =
      prismd::BuildFleetOsDistribution(store, blank_anchors);
  AssertFleetOsDistributionInvariants(blank_dist);
  Require(prismd::FleetOsDistributionToJson(blank_dist) ==
              expected_empty_fleet_json,
          "empty store + blank catalog must match canonical empty JSON");

  // 3. Empty store + real built-in catalog.
  const std::vector<prismd::AnchorSummary> builtin_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!builtin_anchors.empty(),
          "LoadBuiltinAnchors must return non-empty built-in anchors");
  const prismd::FleetOsDistribution builtin_empty_dist =
      prismd::BuildFleetOsDistribution(store, builtin_anchors);
  AssertFleetOsDistributionInvariants(builtin_empty_dist);
  Require(prismd::FleetOsDistributionToJson(builtin_empty_dist) ==
              expected_empty_fleet_json,
          "empty store + built-in catalog must match canonical empty JSON");

  // 4. Store containing only deleted profiles behaves identically to empty store.
  const prismd::ProfileRecord ghost_valid = store.CreateProfile(
      "GhostValid", builtin_anchors.front().anchor_id, "chromium");
  const prismd::ProfileRecord ghost_missing =
      store.CreateProfile("GhostMissing", "does-not-exist", "gecko");
  const prismd::ProfileRecord ghost_empty =
      store.CreateProfile("GhostEmpty", "", "chromium");
  Require(store.DeleteProfile(ghost_valid.id) &&
              store.DeleteProfile(ghost_missing.id) &&
              store.DeleteProfile(ghost_empty.id),
          "deleting ghost profiles must succeed");

  const prismd::FleetOsDistribution all_deleted_dist =
      prismd::BuildFleetOsDistribution(store, builtin_anchors);
  AssertFleetOsDistributionInvariants(all_deleted_dist);
  Require(prismd::FleetOsDistributionToJson(all_deleted_dist) ==
              expected_empty_fleet_json,
          "all-deleted store must match canonical empty FleetOsDistribution JSON");

  // 5. Empty capture list for BuildCaptureOsBreakdown.
  const prismd::CaptureOsBreakdown empty_breakdown =
      prismd::BuildCaptureOsBreakdown(empty_anchors);
  AssertCaptureOsBreakdownInvariants(empty_breakdown);
  Require(empty_breakdown.total_builtin_captures == 0 &&
              empty_breakdown.unique_os_families == 0 &&
              empty_breakdown.by_os.empty(),
          "empty captures must yield zeroed CaptureOsBreakdown");
  const std::string expected_empty_capture_json =
      R"({"total_builtin_captures":0,"unique_os_families":0,"by_os":[]})";
  Require(prismd::CaptureOsBreakdownToJson(empty_breakdown) ==
              expected_empty_capture_json,
          "empty CaptureOsBreakdownToJson must match canonical JSON");
}

void TestPopulatedProfilesAndCaptures() {
  // 1. Populated FleetOsDistribution with duplicate anchor overrides, blank
  //    anchor os_family, whitespace-padded anchor_id, explicit "unknown" OS,
  //    and deleted profile exclusion.
  ScopedTempDir temp_dir("populated_fleet_os");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"a-dup", "windows", "GPU-Old", "UTC"},
      {"a-dup", "linux", "GPU-New", "Europe/Berlin"},  // overrides a-dup -> linux
      {"a-dup", "", "GPU-Blank", "UTC"},               // blank os_family ignored
      {"a-mac", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"a-blank-os", "", "Unknown GPU", "UTC"},
      {"a-explicit-unk", "unknown", "Generic GPU", "UTC"},
      {"", "windows", "Ignored Empty Id", "UTC"},
  };

  store.CreateProfile("P1", "a-dup", "chromium");          // resolved -> linux
  store.CreateProfile("P2", "a-dup", "gecko");             // resolved -> linux
  store.CreateProfile("P3", "a-mac", "chromium");          // resolved -> macos
  store.CreateProfile("P4", "a-mac", "gecko");             // resolved -> macos
  store.CreateProfile("P5", "a-explicit-unk", "chromium"); // resolved -> unknown
  store.CreateProfile("P6", "a-blank-os", "chromium");     // unresolved -> unknown
  store.CreateProfile("P7", " a-mac ", "chromium");        // unresolved -> unknown
  store.CreateProfile("P8", "", "gecko");                  // unresolved -> unknown
  const prismd::ProfileRecord deleted_prof =
      store.CreateProfile("PDeleted", "a-mac", "chromium");
  Require(store.DeleteProfile(deleted_prof.id),
          "deleting PDeleted must succeed");

  const prismd::FleetOsDistribution dist =
      prismd::BuildFleetOsDistribution(store, anchors);
  AssertFleetOsDistributionInvariants(dist);

  // Totals: 8 active profiles -> 5 resolved (2 linux, 2 macos, 1 unknown),
  // 3 unresolved (3 unknown). Buckets: unknown(4, 50%), linux(2, 25%), macos(2, 25%).
  Require(dist.total_profiles == 8, "populated total_profiles should be 8");
  Require(dist.resolved_profiles == 5,
          "populated resolved_profiles should be 5");
  Require(dist.unresolved_profiles == 3,
          "populated unresolved_profiles should be 3");
  Require(dist.unique_os_families == 3,
          "populated unique_os_families should be 3");
  Require(dist.dominant_os == "unknown",
          "populated dominant_os should be \"unknown\"");
  Require(dist.by_os.size() == 3, "populated by_os should have 3 buckets");

  Require(dist.by_os[0].os_family == "unknown" && dist.by_os[0].count == 4 &&
              std::fabs(dist.by_os[0].percentage - 50.0) < 1e-9,
          "by_os[0] must be unknown (4, 50%)");
  Require(dist.by_os[1].os_family == "linux" && dist.by_os[1].count == 2 &&
              std::fabs(dist.by_os[1].percentage - 25.0) < 1e-9,
          "by_os[1] must be linux (2, 25%) via tie-break before macos");
  Require(dist.by_os[2].os_family == "macos" && dist.by_os[2].count == 2 &&
              std::fabs(dist.by_os[2].percentage - 25.0) < 1e-9,
          "by_os[2] must be macos (2, 25%)");

  const std::string expected_fleet_json =
      R"({"total_profiles":8,"resolved_profiles":5,"unresolved_profiles":3,"unique_os_families":3,"dominant_os":"unknown","by_os":[{"os_family":"unknown","count":4,"percentage":50.00},{"os_family":"linux","count":2,"percentage":25.00},{"os_family":"macos","count":2,"percentage":25.00}]})";
  Require(prismd::FleetOsDistributionToJson(dist) == expected_fleet_json,
          "populated FleetOsDistributionToJson must match canonical JSON");

  // 2. Populated CaptureOsBreakdown with real built-in anchors.
  const std::vector<prismd::AnchorSummary> real_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!real_anchors.empty(),
          "real built-in anchors must be non-empty");
  const prismd::CaptureOsBreakdown real_breakdown =
      prismd::BuildCaptureOsBreakdown(real_anchors);
  AssertCaptureOsBreakdownInvariants(real_breakdown);
  Require(real_breakdown.total_builtin_captures == real_anchors.size(),
          "real breakdown total_builtin_captures must match anchor count");
  Require(real_breakdown.unique_os_families >= 4,
          "real built-in captures must span at least 4 OS families");
  const std::string real_json =
      prismd::CaptureOsBreakdownToJson(real_breakdown);
  Require(!HasRawControlChar(real_json),
          "real CaptureOsBreakdownToJson must not contain control chars");

  // 3. Populated CaptureOsBreakdown with synthetic ties, duplicates, and blank os_family.
  const std::vector<prismd::AnchorSummary> synthetic_captures = {
      {"c1", "windows", "RTX 4070", "America/New_York"},
      {"c1", "windows", "RTX 4070", "America/New_York"},  // duplicate id still counted
      {"c2", "android", "Adreno 750", "Asia/Tokyo"},
      {"c3", "android", "Mali-G715", "Europe/London"},
      {"c4", "macos", "Apple M3", "America/Los_Angeles"},
      {"c5", "", "Unknown GPU", "UTC"},
  };
  const prismd::CaptureOsBreakdown syn_breakdown =
      prismd::BuildCaptureOsBreakdown(synthetic_captures);
  AssertCaptureOsBreakdownInvariants(syn_breakdown);
  Require(syn_breakdown.total_builtin_captures == 6,
          "synthetic total_builtin_captures should be 6");
  Require(syn_breakdown.unique_os_families == 4,
          "synthetic unique_os_families should be 4");
  // Order: android(2), windows(2), macos(1), unknown(1)
  Require(syn_breakdown.by_os[0].os_family == "android" &&
              syn_breakdown.by_os[0].count == 2,
          "syn_breakdown by_os[0] must be android (2)");
  Require(syn_breakdown.by_os[1].os_family == "windows" &&
              syn_breakdown.by_os[1].count == 2,
          "syn_breakdown by_os[1] must be windows (2)");
  Require(syn_breakdown.by_os[2].os_family == "macos" &&
              syn_breakdown.by_os[2].count == 1,
          "syn_breakdown by_os[2] must be macos (1) before unknown");
  Require(syn_breakdown.by_os[3].os_family == "unknown" &&
              syn_breakdown.by_os[3].count == 1,
          "syn_breakdown by_os[3] must be unknown (1)");
}

void TestJsonEscapingAndNonFiniteSanitization() {
  // 1. Direct FleetOsDistributionToJson escaping & NaN / +Inf / -Inf clamping.
  prismd::FleetOsDistribution custom_dist{};
  custom_dist.total_profiles = 3;
  custom_dist.resolved_profiles = 2;
  custom_dist.unresolved_profiles = 1;
  custom_dist.unique_os_families = 3;
  custom_dist.dominant_os = "inj\",\"count\":999\\dir\b\f\n\r\t";
  custom_dist.dominant_os.push_back('\0');
  custom_dist.dominant_os.push_back('\x01');
  custom_dist.dominant_os.push_back('\x1f');

  prismd::FleetOsBucket fb1{};
  fb1.os_family = custom_dist.dominant_os;
  fb1.count = 1;
  fb1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::FleetOsBucket fb2{};
  fb2.os_family = "pos\"inf\\os";
  fb2.count = 1;
  fb2.percentage = std::numeric_limits<double>::infinity();

  prismd::FleetOsBucket fb3{};
  fb3.os_family = "neg\"inf\\os";
  fb3.count = 1;
  fb3.percentage = -std::numeric_limits<double>::infinity();

  custom_dist.by_os = {fb1, fb2, fb3};

  const std::string fleet_json =
      prismd::FleetOsDistributionToJson(custom_dist);
  Require(!HasRawControlChar(fleet_json),
          "FleetOsDistributionToJson must escape all control chars < 0x20");
  const std::string expected_fleet_json =
      R"({"total_profiles":3,"resolved_profiles":2,"unresolved_profiles":1,"unique_os_families":3,"dominant_os":"inj\",\"count\":999\\dir\b\f\n\r\t\u0000\u0001\u001f","by_os":[{"os_family":"inj\",\"count\":999\\dir\b\f\n\r\t\u0000\u0001\u001f","count":1,"percentage":0.00},{"os_family":"pos\"inf\\os","count":1,"percentage":0.00},{"os_family":"neg\"inf\\os","count":1,"percentage":0.00}]})";
  Require(fleet_json == expected_fleet_json,
          "FleetOsDistributionToJson escaping and non-finite clamping mismatch");

  // 2. Direct CaptureOsBreakdownToJson escaping & NaN / +Inf / -Inf clamping.
  prismd::CaptureOsBreakdown custom_cap{};
  custom_cap.total_builtin_captures = 3;
  custom_cap.unique_os_families = 3;

  prismd::CaptureOsBucket cb1{};
  cb1.os_family = "cap\",\"evil\":true\\z\b\f\n\r\t";
  cb1.os_family.push_back('\0');
  cb1.os_family.push_back('\x07');
  cb1.os_family.push_back('\x1b');
  cb1.os_family.push_back('\x1f');
  cb1.count = 1;
  cb1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::CaptureOsBucket cb2{};
  cb2.os_family = "pos-inf\"\\";
  cb2.count = 1;
  cb2.percentage = std::numeric_limits<double>::infinity();

  prismd::CaptureOsBucket cb3{};
  cb3.os_family = "neg-inf\"\\";
  cb3.count = 1;
  cb3.percentage = -std::numeric_limits<double>::infinity();

  custom_cap.by_os = {cb1, cb2, cb3};

  const std::string cap_json = prismd::CaptureOsBreakdownToJson(custom_cap);
  Require(!HasRawControlChar(cap_json),
          "CaptureOsBreakdownToJson must escape all control chars < 0x20");
  const std::string expected_cap_json =
      R"({"total_builtin_captures":3,"unique_os_families":3,"by_os":[{"os_family":"cap\",\"evil\":true\\z\b\f\n\r\t\u0000\u0007\u001b\u001f","count":1,"percentage":0.00},{"os_family":"pos-inf\"\\","count":1,"percentage":0.00},{"os_family":"neg-inf\"\\","count":1,"percentage":0.00}]})";
  Require(cap_json == expected_cap_json,
          "CaptureOsBreakdownToJson escaping and non-finite clamping mismatch");

  // 3. End-to-end escaping through BuildFleetOsDistribution and BuildCaptureOsBreakdown.
  ScopedTempDir temp_dir("e2e_json_escape");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  std::string tricky_os = "win\"11\\x\t\n";
  tricky_os.push_back('\x02');
  const std::vector<prismd::AnchorSummary> tricky_anchors = {
      {"tricky-1", tricky_os, "GPU", "UTC"},
  };
  store.CreateProfile("Tricky", "tricky-1", "chromium");

  const prismd::FleetOsDistribution e2e_dist =
      prismd::BuildFleetOsDistribution(store, tricky_anchors);
  AssertFleetOsDistributionInvariants(e2e_dist);
  const std::string e2e_fleet_json =
      prismd::FleetOsDistributionToJson(e2e_dist);
  Require(!HasRawControlChar(e2e_fleet_json),
          "end-to-end FleetOsDistributionToJson must not contain control chars");
  Require(e2e_fleet_json.find(R"("dominant_os":"win\"11\\x")") !=
              std::string::npos,
          "end-to-end FleetOsDistributionToJson must escape dominant_os");

  const prismd::CaptureOsBreakdown e2e_cap =
      prismd::BuildCaptureOsBreakdown(tricky_anchors);
  AssertCaptureOsBreakdownInvariants(e2e_cap);
  const std::string e2e_cap_json = prismd::CaptureOsBreakdownToJson(e2e_cap);
  Require(!HasRawControlChar(e2e_cap_json),
          "end-to-end CaptureOsBreakdownToJson must not contain control chars");
  Require(e2e_cap_json.find(R"("os_family":"win\"11\\x")") !=
              std::string::npos,
          "end-to-end CaptureOsBreakdownToJson must escape bucket os_family");
}

void TestBoundedRatiosAcrossFleetAndCaptureSizes() {
  const std::vector<prismd::AnchorSummary> catalog = {
      {"a-win", "windows", "RTX 4070", "America/New_York"},
      {"a-mac", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"a-lin", "linux", "AMD RX 7900", "Europe/Berlin"},
      {"a-and", "android", "Adreno 750", "Asia/Tokyo"},
      {"a-ios", "ios", "Apple A17 Pro", "America/Chicago"},
  };

  // 1. 0% resolved / 100% unresolved fleet.
  {
    ScopedTempDir temp_dir("bounds_all_unresolved");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    for (std::size_t i = 0; i < 5; ++i) {
      store.CreateProfile("Unres-" + std::to_string(i), "missing-anchor",
                          "chromium");
    }

    const prismd::FleetOsDistribution empty_cat_dist =
        prismd::BuildFleetOsDistribution(store, {});
    AssertFleetOsDistributionInvariants(empty_cat_dist);
    Require(empty_cat_dist.resolved_profiles == 0 &&
                empty_cat_dist.unresolved_profiles == 5 &&
                empty_cat_dist.dominant_os == "unknown" &&
                empty_cat_dist.by_os.size() == 1 &&
                std::fabs(empty_cat_dist.by_os[0].percentage - 100.0) < 1e-9,
            "all-unresolved fleet with empty catalog must be 100% unknown");

    const prismd::FleetOsDistribution mismatch_dist =
        prismd::BuildFleetOsDistribution(store, catalog);
    AssertFleetOsDistributionInvariants(mismatch_dist);
    Require(mismatch_dist.resolved_profiles == 0 &&
                mismatch_dist.unresolved_profiles == 5 &&
                mismatch_dist.dominant_os == "unknown" &&
                std::fabs(mismatch_dist.by_os[0].percentage - 100.0) < 1e-9,
            "all-unresolved fleet with non-matching catalog must be 100% unknown");
  }

  // 2. 100% resolved single-profile (1/1) and multi-profile fleet.
  {
    ScopedTempDir temp_dir("bounds_all_resolved");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    store.CreateProfile("Solo", "a-win", "chromium");

    const prismd::FleetOsDistribution solo_dist =
        prismd::BuildFleetOsDistribution(store, catalog);
    AssertFleetOsDistributionInvariants(solo_dist);
    Require(solo_dist.total_profiles == 1 &&
                solo_dist.resolved_profiles == 1 &&
                solo_dist.unresolved_profiles == 0 &&
                solo_dist.dominant_os == "windows" &&
                std::fabs(solo_dist.by_os[0].percentage - 100.0) < 1e-9,
            "single resolved profile must yield 100.0%");

    for (std::size_t i = 0; i < 5; ++i) {
      store.CreateProfile("Full-" + std::to_string(i),
                          (i % 2 == 0) ? "a-win" : "a-mac", "gecko");
    }
    const prismd::FleetOsDistribution full_dist =
        prismd::BuildFleetOsDistribution(store, catalog);
    AssertFleetOsDistributionInvariants(full_dist);
    Require(full_dist.total_profiles == 6 &&
                full_dist.resolved_profiles == 6 &&
                full_dist.unresolved_profiles == 0 &&
                full_dist.unique_os_families == 2,
            "all-resolved fleet must report 0 unresolved profiles");
  }

  // 3. Prime denominator fleet (17 profiles across 5 OS families + unresolved).
  {
    ScopedTempDir temp_dir("bounds_prime_fleet");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    for (std::size_t i = 0; i < 17; ++i) {
      std::string aid;
      if (i < 4) {
        aid = "a-win";
      } else if (i < 7) {
        aid = "a-mac";
      } else if (i < 10) {
        aid = "a-lin";
      } else if (i < 12) {
        aid = "a-and";
      } else if (i < 13) {
        aid = "a-ios";
      } else {
        aid = "missing-" + std::to_string(i);
      }
      store.CreateProfile("Prime-" + std::to_string(i), aid, "chromium");
    }

    const prismd::FleetOsDistribution prime_dist =
        prismd::BuildFleetOsDistribution(store, catalog);
    AssertFleetOsDistributionInvariants(prime_dist);
    Require(prime_dist.total_profiles == 17 &&
                prime_dist.resolved_profiles == 13 &&
                prime_dist.unresolved_profiles == 4 &&
                prime_dist.unique_os_families == 6,
            "prime fleet counts mismatch");
    // unknown (4) ties with windows (4); "unknown" < "windows" alphabetically.
    Require(prime_dist.dominant_os == "unknown",
            "prime fleet tie-break must pick unknown before windows");
  }

  // 4. Single capture (1/1 -> 100%) and prime denominator captures (13 across 5 OS).
  {
    const std::vector<prismd::AnchorSummary> solo_cap = {
        {"solo-1", "linux", "Intel UHD", "UTC"},
    };
    const prismd::CaptureOsBreakdown solo_brk =
        prismd::BuildCaptureOsBreakdown(solo_cap);
    AssertCaptureOsBreakdownInvariants(solo_brk);
    Require(solo_brk.total_builtin_captures == 1 &&
                solo_brk.unique_os_families == 1 &&
                std::fabs(solo_brk.by_os[0].percentage - 100.0) < 1e-9,
            "single capture must yield 100.0%");

    const std::vector<prismd::AnchorSummary> prime_caps = {
        {"c1", "windows", "G", "UTC"},  {"c2", "windows", "G", "UTC"},
        {"c3", "windows", "G", "UTC"},  {"c4", "windows", "G", "UTC"},
        {"c5", "macos", "G", "UTC"},    {"c6", "macos", "G", "UTC"},
        {"c7", "macos", "G", "UTC"},    {"c8", "linux", "G", "UTC"},
        {"c9", "linux", "G", "UTC"},    {"c10", "linux", "G", "UTC"},
        {"c11", "android", "G", "UTC"}, {"c12", "android", "G", "UTC"},
        {"c13", "ios", "G", "UTC"},
    };
    const prismd::CaptureOsBreakdown prime_brk =
        prismd::BuildCaptureOsBreakdown(prime_caps);
    AssertCaptureOsBreakdownInvariants(prime_brk);
    Require(prime_brk.total_builtin_captures == 13 &&
                prime_brk.unique_os_families == 5,
            "prime capture breakdown counts mismatch");
    Require(prime_brk.by_os[0].os_family == "windows" &&
                prime_brk.by_os[1].os_family == "linux" &&
                prime_brk.by_os[2].os_family == "macos" &&
                prime_brk.by_os[3].os_family == "android" &&
                prime_brk.by_os[4].os_family == "ios",
            "prime capture breakdown ordering mismatch");
  }
}

void TestDeterminismAcrossRunsAndPermutations() {
  // 1. FleetOsDistribution determinism: repeated runs, permuted profile
  //    creation order, reversed & rotated unique-ID anchor catalogs.
  ScopedTempDir dir_a("det_fleet_a");
  ScopedTempDir dir_b("det_fleet_b");
  ScopedTempDir dir_c("det_fleet_c");

  const std::vector<prismd::AnchorSummary> catalog_a = {
      {"a-lin", "linux", "AMD RX 7900", "Europe/Berlin"},
      {"a-win", "windows", "RTX 4070", "America/New_York"},
      {"a-mac", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"a-and", "android", "Adreno 750", "Asia/Tokyo"},
  };
  std::vector<prismd::AnchorSummary> catalog_b(catalog_a.rbegin(),
                                               catalog_a.rend());
  catalog_b.push_back({"", "windows", "", "UTC"});
  catalog_b.push_back({"a-blank", "", "", "UTC"});

  std::vector<prismd::AnchorSummary> catalog_c = catalog_a;
  std::rotate(catalog_c.begin(), catalog_c.begin() + 2, catalog_c.end());

  const std::vector<std::string> profile_anchors = {
      "a-win", "a-lin", "a-mac", "a-win", "a-lin", "missing-1", "",
  };

  prismd::ProfileStore store_a(dir_a.path / "profiles");
  for (std::size_t i = 0; i < profile_anchors.size(); ++i) {
    store_a.CreateProfile("PA-" + std::to_string(i), profile_anchors[i],
                          "chromium");
  }

  prismd::ProfileStore store_b(dir_b.path / "profiles");
  for (std::size_t i = profile_anchors.size(); i > 0; --i) {
    store_b.CreateProfile("PB-" + std::to_string(i), profile_anchors[i - 1],
                          "gecko");
  }

  std::vector<std::string> rotated_anchors = profile_anchors;
  std::rotate(rotated_anchors.begin(), rotated_anchors.begin() + 3,
              rotated_anchors.end());
  prismd::ProfileStore store_c(dir_c.path / "profiles");
  for (std::size_t i = 0; i < rotated_anchors.size(); ++i) {
    store_c.CreateProfile("PC-" + std::to_string(i), rotated_anchors[i],
                          "chromium");
  }

  const std::string fleet_a1 = prismd::FleetOsDistributionToJson(
      prismd::BuildFleetOsDistribution(store_a, catalog_a));
  const std::string fleet_a2 = prismd::FleetOsDistributionToJson(
      prismd::BuildFleetOsDistribution(store_a, catalog_a));
  const std::string fleet_b = prismd::FleetOsDistributionToJson(
      prismd::BuildFleetOsDistribution(store_b, catalog_b));
  const std::string fleet_c = prismd::FleetOsDistributionToJson(
      prismd::BuildFleetOsDistribution(store_c, catalog_c));

  Require(fleet_a1 == fleet_a2,
          "repeated FleetOsDistribution builds must be byte-for-byte identical");
  Require(fleet_a1 == fleet_b,
          "reversed profile & catalog order must yield identical FleetOsDistribution JSON");
  Require(fleet_a1 == fleet_c,
          "rotated profile & catalog order must yield identical FleetOsDistribution JSON");

  // Built-in catalog reversal determinism for FleetOsDistribution.
  const std::vector<prismd::AnchorSummary> builtin =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  std::vector<prismd::AnchorSummary> builtin_rev(builtin.rbegin(),
                                                 builtin.rend());
  std::vector<prismd::AnchorSummary> builtin_rot = builtin;
  if (builtin_rot.size() > 1) {
    std::rotate(builtin_rot.begin(),
                builtin_rot.begin() +
                    static_cast<std::ptrdiff_t>(builtin_rot.size() / 2),
                builtin_rot.end());
  }

  Require(prismd::FleetOsDistributionToJson(
              prismd::BuildFleetOsDistribution(store_a, builtin)) ==
              prismd::FleetOsDistributionToJson(
                  prismd::BuildFleetOsDistribution(store_a, builtin_rev)),
          "built-in catalog reversal must yield identical FleetOsDistribution JSON");

  // 2. CaptureOsBreakdown determinism: repeated runs, reversed, and rotated
  //    inputs for both synthetic and real built-in captures.
  const std::string cap_syn_a1 = prismd::CaptureOsBreakdownToJson(
      prismd::BuildCaptureOsBreakdown(catalog_a));
  const std::string cap_syn_a2 = prismd::CaptureOsBreakdownToJson(
      prismd::BuildCaptureOsBreakdown(catalog_a));
  const std::string cap_syn_c = prismd::CaptureOsBreakdownToJson(
      prismd::BuildCaptureOsBreakdown(catalog_c));
  Require(cap_syn_a1 == cap_syn_a2,
          "repeated CaptureOsBreakdown builds must be byte-for-byte identical");
  Require(cap_syn_a1 == cap_syn_c,
          "rotated captures must yield identical CaptureOsBreakdown JSON");

  const std::string cap_real_a = prismd::CaptureOsBreakdownToJson(
      prismd::BuildCaptureOsBreakdown(builtin));
  const std::string cap_real_rev = prismd::CaptureOsBreakdownToJson(
      prismd::BuildCaptureOsBreakdown(builtin_rev));
  const std::string cap_real_rot = prismd::CaptureOsBreakdownToJson(
      prismd::BuildCaptureOsBreakdown(builtin_rot));
  Require(cap_real_a == cap_real_rev,
          "reversed built-in captures must yield identical CaptureOsBreakdown JSON");
  Require(cap_real_a == cap_real_rot,
          "rotated built-in captures must yield identical CaptureOsBreakdown JSON");
}

}  // namespace

int main() {
  TestEmptyStoresAndEmptyCaptures();
  TestPopulatedProfilesAndCaptures();
  TestJsonEscapingAndNonFiniteSanitization();
  TestBoundedRatiosAcrossFleetAndCaptureSizes();
  TestDeterminismAcrossRunsAndPermutations();

  std::cout << R"({"suite":"prismd_os_dist_and_capture_breakdown_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
