// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Engine Distribution
// and Hardware Anchor Locale & Timezone Summary Aggregator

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

#include "anchor_catalog.h"
#include "anchor_locale_summary.h"
#include "fleet_engine_distribution.h"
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
           ("prismd_ed_ls_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void AssertEngineDistributionInvariants(
    const prismd::FleetEngineDistribution& dist) {
  Require(dist.unique_engines == dist.by_engine.size(),
          "unique_engines must equal by_engine.size()");
  Require(dist.unique_engines <= dist.total_profiles,
          "unique_engines must not exceed total_profiles");
  Require(dist.chromium_count + dist.gecko_count <= dist.total_profiles,
          "chromium_count + gecko_count must not exceed total_profiles");

  std::size_t bucket_count_sum = 0;
  double pct_sum = 0.0;
  std::size_t seen_chromium = 0;
  std::size_t seen_gecko = 0;

  for (std::size_t i = 0; i < dist.by_engine.size(); ++i) {
    const auto& bucket = dist.by_engine[i];
    Require(!bucket.engine.empty(), "engine bucket name must be non-empty");
    Require(bucket.count > 0, "engine bucket count must be positive");
    Require(std::isfinite(bucket.percentage),
            "engine bucket percentage must be finite");
    Require(bucket.percentage >= 0.0 && bucket.percentage <= 100.0,
            "engine bucket percentage must be bounded in [0.0, 100.0]");

    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(dist.total_profiles);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "engine bucket percentage must equal count / total_profiles * 100");

    if (bucket.engine == "chromium") {
      seen_chromium = bucket.count;
    } else if (bucket.engine == "gecko") {
      seen_gecko = bucket.count;
    }

    bucket_count_sum += bucket.count;
    pct_sum += bucket.percentage;

    if (i > 0) {
      const auto& prev = dist.by_engine[i - 1];
      const bool ordered =
          (prev.count > bucket.count) ||
          (prev.count == bucket.count && prev.engine < bucket.engine);
      Require(ordered,
              "by_engine must be sorted by count desc then engine asc");
    }
  }

  Require(bucket_count_sum == dist.total_profiles,
          "sum of by_engine counts must equal total_profiles");
  Require(seen_chromium == dist.chromium_count,
          "chromium bucket count must match chromium_count");
  Require(seen_gecko == dist.gecko_count,
          "gecko bucket count must match gecko_count");

  if (dist.total_profiles == 0) {
    Require(dist.by_engine.empty(),
            "by_engine must be empty when total_profiles == 0");
    Require(dist.dominant_engine == "none",
            "dominant_engine must be none when total_profiles == 0");
  } else {
    Require(!dist.by_engine.empty(),
            "by_engine must be non-empty when total_profiles > 0");
    Require(dist.dominant_engine == dist.by_engine.front().engine,
            "dominant_engine must match first bucket engine");
    Require(std::fabs(pct_sum - 100.0) < 1e-6,
            "sum of by_engine percentages must equal 100.0");
  }
}

void AssertAnchorBucketsInvariants(
    const std::vector<prismd::AnchorLocaleBucket>& buckets,
    std::size_t total_anchors, const char* label) {
  std::size_t count_sum = 0;
  double pct_sum = 0.0;

  for (std::size_t i = 0; i < buckets.size(); ++i) {
    const auto& bucket = buckets[i];
    Require(!bucket.name.empty(), label);
    Require(bucket.count > 0, "anchor bucket count must be positive");
    Require(std::isfinite(bucket.percentage),
            "anchor bucket percentage must be finite");
    Require(bucket.percentage >= 0.0 && bucket.percentage <= 100.0,
            "anchor bucket percentage must be bounded in [0.0, 100.0]");

    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(total_anchors);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "anchor bucket percentage must equal count / total_anchors * 100");

    count_sum += bucket.count;
    pct_sum += bucket.percentage;

    if (i > 0) {
      const auto& prev = buckets[i - 1];
      const bool ordered =
          (prev.count > bucket.count) ||
          (prev.count == bucket.count && prev.name < bucket.name);
      Require(ordered,
              "anchor buckets must be sorted by count desc then name asc");
    }
  }

  Require(count_sum == total_anchors,
          "sum of anchor bucket counts must equal total_anchors");
  if (total_anchors == 0) {
    Require(buckets.empty(), "anchor buckets must be empty when total == 0");
  } else {
    Require(std::fabs(pct_sum - 100.0) < 1e-6,
            "sum of anchor bucket percentages must equal 100.0");
  }
}

void AssertAnchorLocaleSummaryInvariants(
    const prismd::AnchorLocaleSummary& summary) {
  Require(summary.unique_locales == summary.by_locale.size(),
          "unique_locales must equal by_locale.size()");
  Require(summary.unique_timezones == summary.by_timezone.size(),
          "unique_timezones must equal by_timezone.size()");
  Require(summary.unique_locales <= summary.total_anchors,
          "unique_locales must not exceed total_anchors");
  Require(summary.unique_timezones <= summary.total_anchors,
          "unique_timezones must not exceed total_anchors");

  AssertAnchorBucketsInvariants(summary.by_locale, summary.total_anchors,
                                "locale bucket name must be non-empty");
  AssertAnchorBucketsInvariants(summary.by_timezone, summary.total_anchors,
                                "timezone bucket name must be non-empty");
}

void TestEmptyStoresAndAllDeletedProfiles() {
  // 1. Fresh empty ProfileStore.
  ScopedTempDir temp_dir("empty_stores");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const auto empty_dist = prismd::BuildFleetEngineDistribution(store);
  AssertEngineDistributionInvariants(empty_dist);
  Require(empty_dist.total_profiles == 0 && empty_dist.unique_engines == 0 &&
              empty_dist.chromium_count == 0 && empty_dist.gecko_count == 0 &&
              empty_dist.dominant_engine == "none",
          "empty store distribution fields mismatch");
  const std::string expected_empty_dist_json =
      R"({"total_profiles":0,"unique_engines":0,"chromium_count":0,"gecko_count":0,"dominant_engine":"none","by_engine":[]})";
  Require(prismd::FleetEngineDistributionToJson(empty_dist) ==
              expected_empty_dist_json,
          "empty store distribution JSON mismatch");

  // 2. Populate store and delete every profile -> must revert to empty state.
  const auto p1 =
      store.CreateProfile("TempChromium", "real-windows11-rtx4070-us", "chromium");
  const auto p2 =
      store.CreateProfile("TempGecko", "real-linux-rtx4080-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty(),
          "created profiles must have non-empty ids");
  Require(store.DeleteProfile(p1.id) && store.DeleteProfile(p2.id),
          "deleting all profiles must succeed");

  const auto deleted_dist = prismd::BuildFleetEngineDistribution(store);
  AssertEngineDistributionInvariants(deleted_dist);
  Require(prismd::FleetEngineDistributionToJson(deleted_dist) ==
              expected_empty_dist_json,
          "all-deleted store must produce identical empty JSON");

  // 3. Empty AnchorSummary vector.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const auto empty_locale = prismd::BuildAnchorLocaleSummary(empty_anchors);
  AssertAnchorLocaleSummaryInvariants(empty_locale);
  Require(empty_locale.total_anchors == 0 && empty_locale.unique_locales == 0 &&
              empty_locale.unique_timezones == 0,
          "empty anchor summary counts must be 0");
  Require(
      prismd::AnchorLocaleSummaryToJson(empty_locale) ==
          R"({"total_anchors":0,"unique_locales":0,"unique_timezones":0,"by_locale":[],"by_timezone":[]})",
      "empty anchor summary JSON mismatch");
}

void TestPopulatedProfilesLifecycleAndNormalization() {
  // 1. Live store lifecycle: dominance shift and tie-breaking.
  {
    ScopedTempDir temp_dir("lifecycle");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const auto c1 =
        store.CreateProfile("C1", "real-windows11-rtx4070-us", "chromium");
    const auto g1 =
        store.CreateProfile("G1", "real-linux-rtx4080-de", "gecko");
    const auto g2 =
        store.CreateProfile("G2", "real-macos15-m3pro-us", "gecko");
    Require(!c1.id.empty() && !g1.id.empty() && !g2.id.empty(),
            "lifecycle profiles must be created");

    const auto d1 = prismd::BuildFleetEngineDistribution(store);
    AssertEngineDistributionInvariants(d1);
    Require(d1.total_profiles == 3 && d1.dominant_engine == "gecko" &&
                d1.gecko_count == 2 && d1.chromium_count == 1,
            "stage 1 should have gecko dominant (2 vs 1)");

    // Delete one gecko -> 1 chromium vs 1 gecko -> alphabetical tie-break to chromium.
    Require(store.DeleteProfile(g2.id), "deleting g2 should succeed");
    const auto d2 = prismd::BuildFleetEngineDistribution(store);
    AssertEngineDistributionInvariants(d2);
    Require(d2.total_profiles == 2 && d2.dominant_engine == "chromium" &&
                d2.by_engine.size() == 2 && d2.by_engine[0].engine == "chromium" &&
                d2.by_engine[1].engine == "gecko",
            "stage 2 tie must break alphabetically to chromium");

    // Delete remaining gecko -> 100% chromium.
    Require(store.DeleteProfile(g1.id), "deleting g1 should succeed");
    const auto d3 = prismd::BuildFleetEngineDistribution(store);
    AssertEngineDistributionInvariants(d3);
    Require(d3.total_profiles == 1 && d3.unique_engines == 1 &&
                d3.dominant_engine == "chromium" &&
                std::fabs(d3.by_engine[0].percentage - 100.0) < 1e-9,
            "stage 3 must be 100% chromium");
  }

  // 2. WAL normalization: whitespace variants, mixed case, unknown/empty flavors.
  {
    ScopedTempDir temp_dir("wal_norm");
    const std::filesystem::path store_dir = temp_dir.path / "profiles";
    std::filesystem::create_directories(store_dir);

    {
      std::ofstream wal(store_dir / "profiles.wal.tsv");
      Require(wal.is_open(), "opening WAL file should succeed");
      wal << "prof-000000000001\tW1\treal-windows11-rtx4070-us\t  ChRoMiUm \v\f\t2026-01-01T00:00:00Z\t0\n";
      wal << "prof-000000000002\tW2\treal-linux-rtx4080-de\t\r  GECKO\t2026-01-01T00:00:01Z\t0\n";
      wal << "prof-000000000003\tW3\treal-macos15-m3pro-us\t   \t2026-01-01T00:00:02Z\t0\n";
      wal << "prof-000000000004\tW4\treal-macos15-m3pro-us\tWebKit\t2026-01-01T00:00:03Z\t0\n";
      wal << "prof-000000000005\tW5\treal-macos15-m3pro-us\tservo\t2026-01-01T00:00:04Z\t0\n";
      wal << "prof-000000000006\tW6\treal-windows11-rtx4070-us\tchromium\t2026-01-01T00:00:05Z\t1\n";
    }

    prismd::ProfileStore store(store_dir);
    const auto dist = prismd::BuildFleetEngineDistribution(store);
    AssertEngineDistributionInvariants(dist);

    Require(dist.total_profiles == 5, "WAL active profile count should be 5");
    Require(dist.unique_engines == 3, "WAL unique_engines should be 3");
    Require(dist.chromium_count == 1 && dist.gecko_count == 1,
            "WAL chromium_count and gecko_count should each be 1");
    Require(dist.dominant_engine == "unknown",
            "WAL dominant_engine should be unknown (3 of 5)");
    Require(dist.by_engine[0].engine == "unknown" &&
                dist.by_engine[0].count == 3 &&
                std::fabs(dist.by_engine[0].percentage - 60.0) < 1e-9,
            "unknown bucket should be 3 (60%)");
    Require(dist.by_engine[1].engine == "chromium" &&
                dist.by_engine[2].engine == "gecko",
            "tied 1-count buckets must sort alphabetically: chromium then gecko");
  }
}

void TestPopulatedLocalesDerivationAndBuiltinCatalog() {
  // 1. Controlled anchors testing IANA timezone mapping (case/whitespace),
  //    anchor_id suffix fallback, and unknown fallback.
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-a-zz", "windows", "RTX 4070", "  america/new_york  "},
      {"anchor-b-zz", "macos", "M3 Pro", "ASIA/KOLKATA"},
      {"anchor-c-zz", "linux", "RTX 4080", "Europe/Kyiv"},
      {"anchor-d-zz", "linux", "RX 7900", "America/Argentina/Buenos_Aires"},
      {"anchor-e-uk", "linux", "Intel Arc", "Etc/UTC"},
      {"anchor-f-sg", "windows", "RTX 4060", "   "},
      {"nohyphen", "linux", "Intel UHD", ""},
      {"trailinghyphen-", "linux", "Intel UHD", "Custom/Unmapped"},
  };

  const auto summary = prismd::BuildAnchorLocaleSummary(anchors);
  AssertAnchorLocaleSummaryInvariants(summary);

  Require(summary.total_anchors == 8, "controlled total_anchors should be 8");
  Require(summary.unique_locales == 7,
          "controlled unique_locales should be 7 (unknown has 2, six others have 1)");
  Require(summary.unique_timezones == 7,
          "controlled unique_timezones should be 7 (unknown has 2, six others have 1)");

  // Top locale bucket must be unknown (count 2, 25%).
  Require(summary.by_locale[0].name == "unknown" &&
              summary.by_locale[0].count == 2 &&
              std::fabs(summary.by_locale[0].percentage - 25.0) < 1e-9,
          "top locale bucket should be unknown (2, 25%)");

  // Remaining 6 locales each have count 1 (12.5%), sorted alphabetically:
  // en-GB, en-IN, en-SG, en-US, es-AR, uk-UA.
  const std::vector<std::string> expected_tied_locales = {
      "en-GB", "en-IN", "en-SG", "en-US", "es-AR", "uk-UA"};
  for (std::size_t i = 0; i < expected_tied_locales.size(); ++i) {
    Require(summary.by_locale[i + 1].name == expected_tied_locales[i] &&
                summary.by_locale[i + 1].count == 1 &&
                std::fabs(summary.by_locale[i + 1].percentage - 12.5) < 1e-9,
            "tied locale bucket order or percentage mismatch");
  }

  // Top timezone bucket must be unknown (count 2, 25%), and trimmed preserving case.
  Require(summary.by_timezone[0].name == "unknown" &&
              summary.by_timezone[0].count == 2,
          "top timezone bucket should be unknown (2)");
  bool found_trimmed_ny = false;
  for (const auto& tz_bucket : summary.by_timezone) {
    if (tz_bucket.name == "america/new_york") {
      found_trimmed_ny = true;
    }
  }
  Require(found_trimmed_ny,
          "timezone normalization must trim whitespace while preserving casing");

  // 2. Real built-in catalog anchors.
  const auto builtin = prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!builtin.empty(), "builtin anchors catalog must be non-empty");
  const auto builtin_summary = prismd::BuildAnchorLocaleSummary(builtin);
  AssertAnchorLocaleSummaryInvariants(builtin_summary);
  Require(builtin_summary.total_anchors == builtin.size() &&
              builtin_summary.unique_locales > 0 &&
              builtin_summary.unique_timezones > 0,
          "builtin anchor summary invariants failed");
}

void TestBoundedRatiosPrimeDenominators() {
  // 7 profiles: 3 chromium, 2 gecko, 2 unknown -> repeating decimals summing to 100.0.
  ScopedTempDir temp_dir("prime_ratios");
  const std::filesystem::path store_dir = temp_dir.path / "profiles";
  std::filesystem::create_directories(store_dir);

  {
    std::ofstream wal(store_dir / "profiles.wal.tsv");
    Require(wal.is_open(), "opening WAL for prime denominator test should succeed");
    wal << "prof-000000000001\tP1\ta\tchromium\t2026-01-01T00:00:00Z\t0\n";
    wal << "prof-000000000002\tP2\ta\tchromium\t2026-01-01T00:00:01Z\t0\n";
    wal << "prof-000000000003\tP3\ta\tchromium\t2026-01-01T00:00:02Z\t0\n";
    wal << "prof-000000000004\tP4\ta\tgecko\t2026-01-01T00:00:03Z\t0\n";
    wal << "prof-000000000005\tP5\ta\tgecko\t2026-01-01T00:00:04Z\t0\n";
    wal << "prof-000000000006\tP6\ta\tcustom1\t2026-01-01T00:00:05Z\t0\n";
    wal << "prof-000000000007\tP7\ta\tcustom2\t2026-01-01T00:00:06Z\t0\n";
  }

  prismd::ProfileStore store(store_dir);
  const auto dist = prismd::BuildFleetEngineDistribution(store);
  AssertEngineDistributionInvariants(dist);
  const std::string dist_json = prismd::FleetEngineDistributionToJson(dist);
  Require(dist_json.find(R"("percentage":42.86)") != std::string::npos &&
              dist_json.find(R"("percentage":28.57)") != std::string::npos,
          "7-profile ratios should format to 42.86 and 28.57");

  // 7 anchors across 3 locales (3, 2, 2) and 1-anchor 100% upper bound.
  const std::vector<prismd::AnchorSummary> seven_anchors = {
      {"a1-us", "windows", "GPU", "America/New_York"},
      {"a2-us", "windows", "GPU", "America/Chicago"},
      {"a3-us", "windows", "GPU", "America/Los_Angeles"},
      {"a4-de", "linux", "GPU", "Europe/Berlin"},
      {"a5-de", "linux", "GPU", "Europe/Berlin"},
      {"a6-jp", "macos", "GPU", "Asia/Tokyo"},
      {"a7-jp", "macos", "GPU", "Asia/Tokyo"},
  };
  const auto loc7 = prismd::BuildAnchorLocaleSummary(seven_anchors);
  AssertAnchorLocaleSummaryInvariants(loc7);
  const std::string loc7_json = prismd::AnchorLocaleSummaryToJson(loc7);
  Require(loc7_json.find(R"("percentage":42.86)") != std::string::npos &&
              loc7_json.find(R"("percentage":28.57)") != std::string::npos &&
              loc7_json.find(R"("percentage":14.29)") != std::string::npos,
          "7-anchor ratios should format to 42.86, 28.57, and 14.29");

  const std::vector<prismd::AnchorSummary> single_anchor = {
      {"solo-gb", "linux", "GPU", "Europe/London"},
  };
  const auto loc1 = prismd::BuildAnchorLocaleSummary(single_anchor);
  AssertAnchorLocaleSummaryInvariants(loc1);
  Require(loc1.by_locale.size() == 1 &&
              std::fabs(loc1.by_locale[0].percentage - 100.0) < 1e-9 &&
              loc1.by_timezone.size() == 1 &&
              std::fabs(loc1.by_timezone[0].percentage - 100.0) < 1e-9,
          "single anchor must hit exact 100.0% upper bound");
}

void TestJsonEscapingAndNonFiniteClamping() {
  std::string ctrl_payload("q\"\\");
  ctrl_payload.push_back('\b');
  ctrl_payload.push_back('\f');
  ctrl_payload.push_back('\n');
  ctrl_payload.push_back('\r');
  ctrl_payload.push_back('\t');
  ctrl_payload.push_back('\0');
  ctrl_payload.push_back('\x01');
  ctrl_payload.push_back('\x1b');
  ctrl_payload.push_back('\x1f');

  // 1. FleetEngineDistributionToJson escaping + non-finite clamping.
  prismd::FleetEngineDistribution custom_dist{};
  custom_dist.total_profiles = 3;
  custom_dist.unique_engines = 3;
  custom_dist.chromium_count = 1;
  custom_dist.gecko_count = 0;
  custom_dist.dominant_engine = ctrl_payload;
  custom_dist.by_engine = {
      {ctrl_payload, 1, std::numeric_limits<double>::quiet_NaN()},
      {"utf8-\xC3\xA9", 1, std::numeric_limits<double>::infinity()},
      {"chromium", 1, -std::numeric_limits<double>::infinity()},
  };

  const std::string expected_dist_json =
      "{\"total_profiles\":3,\"unique_engines\":3,\"chromium_count\":1,"
      "\"gecko_count\":0,"
      "\"dominant_engine\":\"q\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u0001\\u001b\\u001f\","
      "\"by_engine\":["
      "{\"engine\":\"q\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u0001\\u001b\\u001f\",\"count\":1,\"percentage\":0.00},"
      "{\"engine\":\"utf8-\xC3\xA9\",\"count\":1,\"percentage\":0.00},"
      "{\"engine\":\"chromium\",\"count\":1,\"percentage\":0.00}]}";
  Require(prismd::FleetEngineDistributionToJson(custom_dist) ==
              expected_dist_json,
          "FleetEngineDistributionToJson escaping and non-finite clamping mismatch");

  // 2. AnchorLocaleSummaryToJson escaping + non-finite clamping.
  prismd::AnchorLocaleSummary custom_loc{};
  custom_loc.total_anchors = 3;
  custom_loc.unique_locales = 3;
  custom_loc.unique_timezones = 2;
  custom_loc.by_locale = {
      {ctrl_payload, 1, std::numeric_limits<double>::quiet_NaN()},
      {"utf8-\xC3\xBC", 1, std::numeric_limits<double>::infinity()},
      {"en-US", 1, -std::numeric_limits<double>::infinity()},
  };
  custom_loc.by_timezone = {
      {ctrl_payload, 2, std::numeric_limits<double>::quiet_NaN()},
      {"Area/\"City\"\\Zone", 1, -std::numeric_limits<double>::infinity()},
  };

  const std::string expected_loc_json =
      "{\"total_anchors\":3,\"unique_locales\":3,\"unique_timezones\":2,"
      "\"by_locale\":["
      "{\"name\":\"q\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u0001\\u001b\\u001f\",\"count\":1,\"percentage\":0.00},"
      "{\"name\":\"utf8-\xC3\xBC\",\"count\":1,\"percentage\":0.00},"
      "{\"name\":\"en-US\",\"count\":1,\"percentage\":0.00}],"
      "\"by_timezone\":["
      "{\"name\":\"q\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u0001\\u001b\\u001f\",\"count\":2,\"percentage\":0.00},"
      "{\"name\":\"Area/\\\"City\\\"\\\\Zone\",\"count\":1,\"percentage\":0.00}]}";
  Require(prismd::AnchorLocaleSummaryToJson(custom_loc) == expected_loc_json,
          "AnchorLocaleSummaryToJson escaping and non-finite clamping mismatch");

  // 3. End-to-end escaping through BuildAnchorLocaleSummary with tricky timezone.
  std::string tricky_tz = "Custom/\"Zone\"\\Line\nTab\tCtrl";
  tricky_tz.push_back('\x07');
  const std::vector<prismd::AnchorSummary> e2e_anchors = {
      {"custom-de", "linux", "GPU", tricky_tz},
  };
  const auto e2e_summary = prismd::BuildAnchorLocaleSummary(e2e_anchors);
  AssertAnchorLocaleSummaryInvariants(e2e_summary);
  const std::string e2e_json = prismd::AnchorLocaleSummaryToJson(e2e_summary);
  Require(e2e_json.find(R"("name":"Custom/\"Zone\"\\Line\nTab\tCtrl\u0007")") !=
              std::string::npos,
          "end-to-end AnchorLocaleSummaryToJson must escape timezone string");
  for (const char ch : e2e_json) {
    Require(static_cast<unsigned char>(ch) >= 0x20U,
            "serialized JSON must not contain raw ASCII control characters");
  }
}

void TestDeterminismAcrossRepeatsAndPermutations() {
  // 1. FleetEngineDistribution determinism across repeated builds and store reload.
  ScopedTempDir temp_dir("determinism");
  const std::filesystem::path store_dir = temp_dir.path / "profiles";
  prismd::ProfileStore store(store_dir);

  Require(!store.CreateProfile("Zeta", "real-linux-rtx4080-de", "gecko").id.empty(),
          "Zeta profile creation failed");
  Require(!store.CreateProfile("Alpha", "real-windows11-rtx4070-us", "chromium")
               .id.empty(),
          "Alpha profile creation failed");
  Require(!store.CreateProfile("Beta", "real-macos15-m3pro-us", "gecko").id.empty(),
          "Beta profile creation failed");
  Require(!store.CreateProfile("Gamma", "real-windows11-rtx4070-us", "chromium")
               .id.empty(),
          "Gamma profile creation failed");

  const auto baseline_dist = prismd::BuildFleetEngineDistribution(store);
  AssertEngineDistributionInvariants(baseline_dist);
  const std::string baseline_dist_json =
      prismd::FleetEngineDistributionToJson(baseline_dist);

  for (int iter = 0; iter < 10; ++iter) {
    const auto cur = prismd::BuildFleetEngineDistribution(store);
    AssertEngineDistributionInvariants(cur);
    Require(prismd::FleetEngineDistributionToJson(cur) == baseline_dist_json,
            "FleetEngineDistributionToJson must be byte-for-byte deterministic");
  }

  // Reloading ProfileStore from disk must yield identical output.
  prismd::ProfileStore reloaded_store(store_dir);
  const auto reloaded_dist = prismd::BuildFleetEngineDistribution(reloaded_store);
  AssertEngineDistributionInvariants(reloaded_dist);
  Require(prismd::FleetEngineDistributionToJson(reloaded_dist) ==
              baseline_dist_json,
          "reloaded ProfileStore must produce identical FleetEngineDistribution JSON");

  // 2. AnchorLocaleSummary determinism across repeated builds and input permutations.
  std::vector<prismd::AnchorSummary> anchors = {
      {"a-1-us", "windows", "RTX 4070", "America/New_York"},
      {"a-2-de", "linux", "RTX 4080", "Europe/Berlin"},
      {"a-3-jp", "macos", "M3 Pro", "Asia/Tokyo"},
      {"a-4-us", "macos", "M3 Pro", "America/Los_Angeles"},
      {"a-5-gb", "linux", "RX 7900", "Europe/London"},
      {"a-6-fr", "windows", "RTX 4060", "Europe/Paris"},
      {"a-7-in", "linux", "Intel Arc", "Asia/Kolkata"},
  };

  const auto baseline_loc = prismd::BuildAnchorLocaleSummary(anchors);
  AssertAnchorLocaleSummaryInvariants(baseline_loc);
  const std::string baseline_loc_json =
      prismd::AnchorLocaleSummaryToJson(baseline_loc);

  for (int iter = 0; iter < 10; ++iter) {
    const auto cur = prismd::BuildAnchorLocaleSummary(anchors);
    AssertAnchorLocaleSummaryInvariants(cur);
    Require(prismd::AnchorLocaleSummaryToJson(cur) == baseline_loc_json,
            "AnchorLocaleSummaryToJson must be byte-for-byte deterministic");
  }

  // Reversed order must produce identical JSON.
  std::vector<prismd::AnchorSummary> reversed_anchors(anchors.rbegin(),
                                                      anchors.rend());
  const auto rev_loc = prismd::BuildAnchorLocaleSummary(reversed_anchors);
  AssertAnchorLocaleSummaryInvariants(rev_loc);
  Require(prismd::AnchorLocaleSummaryToJson(rev_loc) == baseline_loc_json,
          "reversed anchor input order must produce identical JSON");

  // Rotated orders must produce identical JSON.
  for (std::size_t shift = 1; shift < anchors.size(); ++shift) {
    std::vector<prismd::AnchorSummary> rotated = anchors;
    std::rotate(rotated.begin(),
                rotated.begin() + static_cast<std::ptrdiff_t>(shift),
                rotated.end());
    const auto rot_loc = prismd::BuildAnchorLocaleSummary(rotated);
    AssertAnchorLocaleSummaryInvariants(rot_loc);
    Require(prismd::AnchorLocaleSummaryToJson(rot_loc) == baseline_loc_json,
            "rotated anchor input order must produce identical JSON");
  }
}

}  // namespace

int main() {
  TestEmptyStoresAndAllDeletedProfiles();
  TestPopulatedProfilesLifecycleAndNormalization();
  TestPopulatedLocalesDerivationAndBuiltinCatalog();
  TestBoundedRatiosPrimeDenominators();
  TestJsonEscapingAndNonFiniteClamping();
  TestDeterminismAcrossRepeatsAndPermutations();

  std::cout
      << R"({"suite":"prismd_engine_dist_and_locale_summary_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
