// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Engine Distribution
// and Hardware Anchor Locale & Timezone Summary Aggregator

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
           ("prismd_ed_ls_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetEngineDistributionEmptyStore() {
  ScopedTempDir temp_dir("engine_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::FleetEngineDistribution dist =
      prismd::BuildFleetEngineDistribution(store);

  Require(dist.total_profiles == 0, "empty store total_profiles should be 0");
  Require(dist.unique_engines == 0, "empty store unique_engines should be 0");
  Require(dist.chromium_count == 0, "empty store chromium_count should be 0");
  Require(dist.gecko_count == 0, "empty store gecko_count should be 0");
  Require(dist.dominant_engine == "none",
          "empty store dominant_engine should be none");
  Require(dist.by_engine.empty(), "empty store by_engine should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"unique_engines":0,"chromium_count":0,"gecko_count":0,"dominant_engine":"none","by_engine":[]})";
  Require(prismd::FleetEngineDistributionToJson(dist) == expected_json,
          "empty FleetEngineDistributionToJson should match canonical JSON");
}

void TestFleetEngineDistributionSingleEngineStore() {
  {
    ScopedTempDir temp_dir("engine_single_chromium");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const prismd::ProfileRecord p1 = store.CreateProfile(
        "ChromiumAlpha", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord p2 = store.CreateProfile(
        "ChromiumBeta", "real-macos15-m3pro-us", "chromium");
    const prismd::ProfileRecord p_deleted = store.CreateProfile(
        "DeletedGecko", "real-linux-rtx4080-de", "gecko");
    Require(!p1.id.empty() && !p2.id.empty() && !p_deleted.id.empty(),
            "created profiles should have non-empty ids");
    Require(store.DeleteProfile(p_deleted.id),
            "deleting p_deleted should succeed");

    const prismd::FleetEngineDistribution dist =
        prismd::BuildFleetEngineDistribution(store);

    Require(dist.total_profiles == 2,
            "single-engine chromium total_profiles should exclude deleted");
    Require(dist.unique_engines == 1,
            "single-engine chromium unique_engines should be 1");
    Require(dist.chromium_count == 2,
            "single-engine chromium_count should be 2");
    Require(dist.gecko_count == 0, "single-engine gecko_count should be 0");
    Require(dist.dominant_engine == "chromium",
            "single-engine dominant_engine should be chromium");
    Require(dist.by_engine.size() == 1,
            "single-engine by_engine should have 1 bucket");
    Require(dist.by_engine[0].engine == "chromium" &&
                dist.by_engine[0].count == 2 &&
                std::fabs(dist.by_engine[0].percentage - 100.0) < 1e-9,
            "single-engine chromium bucket should be 2 (100%)");

    const std::string expected_json =
        R"({"total_profiles":2,"unique_engines":1,"chromium_count":2,"gecko_count":0,"dominant_engine":"chromium","by_engine":[{"engine":"chromium","count":2,"percentage":100.00}]})";
    Require(prismd::FleetEngineDistributionToJson(dist) == expected_json,
            "single-engine chromium JSON should match canonical JSON");
  }

  {
    ScopedTempDir temp_dir("engine_single_gecko");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const prismd::ProfileRecord g1 = store.CreateProfile(
        "GeckoOnly", "real-linux-rtx4080-de", "gecko");
    Require(!g1.id.empty(), "created gecko profile should have non-empty id");

    const prismd::FleetEngineDistribution dist =
        prismd::BuildFleetEngineDistribution(store);

    Require(dist.total_profiles == 1,
            "single-engine gecko total_profiles should be 1");
    Require(dist.unique_engines == 1,
            "single-engine gecko unique_engines should be 1");
    Require(dist.chromium_count == 0,
            "single-engine gecko chromium_count should be 0");
    Require(dist.gecko_count == 1, "single-engine gecko gecko_count should be 1");
    Require(dist.dominant_engine == "gecko",
            "single-engine gecko dominant_engine should be gecko");
    Require(dist.by_engine.size() == 1 &&
                dist.by_engine[0].engine == "gecko" &&
                dist.by_engine[0].count == 1 &&
                std::fabs(dist.by_engine[0].percentage - 100.0) < 1e-9,
            "single-engine gecko bucket should be 1 (100%)");

    const std::string expected_json =
        R"({"total_profiles":1,"unique_engines":1,"chromium_count":0,"gecko_count":1,"dominant_engine":"gecko","by_engine":[{"engine":"gecko","count":1,"percentage":100.00}]})";
    Require(prismd::FleetEngineDistributionToJson(dist) == expected_json,
            "single-engine gecko JSON should match canonical JSON");
  }
}

void TestFleetEngineDistributionMixedChromiumAndGecko() {
  {
    ScopedTempDir temp_dir("engine_mixed_gecko_dominant");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const prismd::ProfileRecord c1 = store.CreateProfile(
        "MixedChromium1", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord g1 = store.CreateProfile(
        "MixedGecko1", "real-linux-rtx4080-de", "gecko");
    const prismd::ProfileRecord g2 = store.CreateProfile(
        "MixedGecko2", "real-macos15-m3pro-us", "gecko");
    const prismd::ProfileRecord d1 = store.CreateProfile(
        "MixedDeleted", "real-windows11-rtx4070-us", "chromium");

    Require(!c1.id.empty() && !g1.id.empty() && !g2.id.empty() && !d1.id.empty(),
            "all mixed profiles should have non-empty ids");
    Require(store.DeleteProfile(d1.id), "deleting d1 should succeed");

    const prismd::FleetEngineDistribution dist =
        prismd::BuildFleetEngineDistribution(store);

    Require(dist.total_profiles == 3,
            "mixed total_profiles should be 3 (excluding deleted)");
    Require(dist.unique_engines == 2,
            "mixed unique_engines should be 2 (gecko, chromium)");
    Require(dist.chromium_count == 1, "mixed chromium_count should be 1");
    Require(dist.gecko_count == 2, "mixed gecko_count should be 2");
    Require(dist.dominant_engine == "gecko",
            "mixed dominant_engine should be gecko");

    Require(dist.by_engine.size() == 2, "mixed by_engine should have 2 buckets");
    Require(dist.by_engine[0].engine == "gecko" &&
                dist.by_engine[0].count == 2 &&
                std::fabs(dist.by_engine[0].percentage - (200.0 / 3.0)) < 1e-6,
            "first bucket should be gecko with count 2 (66.67%)");
    Require(dist.by_engine[1].engine == "chromium" &&
                dist.by_engine[1].count == 1 &&
                std::fabs(dist.by_engine[1].percentage - (100.0 / 3.0)) < 1e-6,
            "second bucket should be chromium with count 1 (33.33%)");

    const std::string expected_json =
        R"({"total_profiles":3,"unique_engines":2,"chromium_count":1,"gecko_count":2,"dominant_engine":"gecko","by_engine":[{"engine":"gecko","count":2,"percentage":66.67},{"engine":"chromium","count":1,"percentage":33.33}]})";
    Require(prismd::FleetEngineDistributionToJson(dist) == expected_json,
            "mixed gecko-dominant FleetEngineDistributionToJson should match canonical JSON");
  }

  {
    ScopedTempDir temp_dir("engine_mixed_tie");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    Require(!store.CreateProfile("TieGecko1", "real-linux-rtx4080-de", "gecko")
                 .id.empty(),
            "TieGecko1 should be created");
    Require(!store.CreateProfile("TieChromium1", "real-windows11-rtx4070-us",
                                 "chromium")
                 .id.empty(),
            "TieChromium1 should be created");
    Require(!store.CreateProfile("TieGecko2", "real-macos15-m3pro-us", "gecko")
                 .id.empty(),
            "TieGecko2 should be created");
    Require(!store.CreateProfile("TieChromium2", "real-windows11-rtx4070-us",
                                 "chromium")
                 .id.empty(),
            "TieChromium2 should be created");

    const prismd::FleetEngineDistribution dist =
        prismd::BuildFleetEngineDistribution(store);

    Require(dist.total_profiles == 4, "tied total_profiles should be 4");
    Require(dist.unique_engines == 2, "tied unique_engines should be 2");
    Require(dist.chromium_count == 2, "tied chromium_count should be 2");
    Require(dist.gecko_count == 2, "tied gecko_count should be 2");
    Require(dist.dominant_engine == "chromium",
            "tied dominant_engine should break ties alphabetically to chromium");
    Require(dist.by_engine.size() == 2, "tied by_engine should have 2 buckets");
    Require(dist.by_engine[0].engine == "chromium" &&
                dist.by_engine[0].count == 2 &&
                std::fabs(dist.by_engine[0].percentage - 50.0) < 1e-9,
            "tied first bucket should be chromium (50%)");
    Require(dist.by_engine[1].engine == "gecko" &&
                dist.by_engine[1].count == 2 &&
                std::fabs(dist.by_engine[1].percentage - 50.0) < 1e-9,
            "tied second bucket should be gecko (50%)");

    const std::string expected_json =
        R"({"total_profiles":4,"unique_engines":2,"chromium_count":2,"gecko_count":2,"dominant_engine":"chromium","by_engine":[{"engine":"chromium","count":2,"percentage":50.00},{"engine":"gecko","count":2,"percentage":50.00}]})";
    Require(prismd::FleetEngineDistributionToJson(dist) == expected_json,
            "tied FleetEngineDistributionToJson should match canonical JSON");
  }

  {
    // Verify case/whitespace normalization and unknown engine fallback from WAL records.
    ScopedTempDir temp_dir("engine_mixed_wal_normalization");
    const std::filesystem::path store_dir = temp_dir.path / "profiles";
    std::filesystem::create_directories(store_dir);

    {
      std::ofstream wal(store_dir / "profiles.wal.tsv");
      Require(wal.is_open(), "opening WAL file should succeed");
      wal << "prof-000000000001\tNormGecko1\treal-linux-rtx4080-de\t  GeCkO  \t2026-01-01T00:00:00Z\t0\n";
      wal << "prof-000000000002\tNormGecko2\treal-macos15-m3pro-us\tGECKO\t2026-01-01T00:00:01Z\t0\n";
      wal << "prof-000000000003\tNormChromium\treal-windows11-rtx4070-us\t CHROMIUM \t2026-01-01T00:00:02Z\t0\n";
      wal << "prof-000000000004\tNormUnknown\treal-windows11-rtx4070-us\twebkit\t2026-01-01T00:00:03Z\t0\n";
      wal << "prof-000000000005\tNormDeleted\treal-windows11-rtx4070-us\tchromium\t2026-01-01T00:00:04Z\t1\n";
    }

    prismd::ProfileStore store(store_dir);
    const prismd::FleetEngineDistribution dist =
        prismd::BuildFleetEngineDistribution(store);

    Require(dist.total_profiles == 4, "WAL total_profiles should be 4");
    Require(dist.unique_engines == 3,
            "WAL unique_engines should be 3 (gecko, chromium, unknown)");
    Require(dist.chromium_count == 1, "WAL chromium_count should be 1");
    Require(dist.gecko_count == 2, "WAL gecko_count should be 2");
    Require(dist.dominant_engine == "gecko", "WAL dominant_engine should be gecko");

    // Deterministic order: gecko (2) -> chromium (1) -> unknown (1)
    Require(dist.by_engine.size() == 3, "WAL by_engine should have 3 buckets");
    Require(dist.by_engine[0].engine == "gecko" &&
                dist.by_engine[0].count == 2 &&
                std::fabs(dist.by_engine[0].percentage - 50.0) < 1e-9,
            "WAL first bucket should be gecko (2, 50%)");
    Require(dist.by_engine[1].engine == "chromium" &&
                dist.by_engine[1].count == 1 &&
                std::fabs(dist.by_engine[1].percentage - 25.0) < 1e-9,
            "WAL second bucket should be chromium (1, 25%)");
    Require(dist.by_engine[2].engine == "unknown" &&
                dist.by_engine[2].count == 1 &&
                std::fabs(dist.by_engine[2].percentage - 25.0) < 1e-9,
            "WAL third bucket should be unknown (1, 25%)");

    const std::string expected_json =
        R"({"total_profiles":4,"unique_engines":3,"chromium_count":1,"gecko_count":2,"dominant_engine":"gecko","by_engine":[{"engine":"gecko","count":2,"percentage":50.00},{"engine":"chromium","count":1,"percentage":25.00},{"engine":"unknown","count":1,"percentage":25.00}]})";
    Require(prismd::FleetEngineDistributionToJson(dist) == expected_json,
            "WAL-normalized FleetEngineDistributionToJson should match canonical JSON");
  }
}

void TestFleetEngineDistributionToJsonEscapingAndNonFinite() {
  prismd::FleetEngineDistribution custom{};
  custom.total_profiles = 2;
  custom.unique_engines = 2;
  custom.chromium_count = 1;
  custom.gecko_count = 0;
  custom.dominant_engine = "eng\"\\dom";

  prismd::EngineDistributionBucket b1{};
  b1.engine = "eng\"\\\b\f\n\r\t";
  b1.engine.push_back('\x07');
  b1.count = 1;
  b1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::EngineDistributionBucket b2{};
  b2.engine = "chromium";
  b2.count = 1;
  b2.percentage = std::numeric_limits<double>::infinity();

  custom.by_engine = {b1, b2};

  const std::string expected_json =
      R"({"total_profiles":2,"unique_engines":2,"chromium_count":1,"gecko_count":0,"dominant_engine":"eng\"\\dom","by_engine":[{"engine":"eng\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00},{"engine":"chromium","count":1,"percentage":0.00}]})";
  Require(prismd::FleetEngineDistributionToJson(custom) == expected_json,
          "FleetEngineDistributionToJson must escape special chars and clamp non-finite doubles to 0.00");
}

void TestAnchorLocaleSummaryEmptyVector() {
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::AnchorLocaleSummary summary =
      prismd::BuildAnchorLocaleSummary(empty_anchors);

  Require(summary.total_anchors == 0, "empty total_anchors should be 0");
  Require(summary.unique_locales == 0, "empty unique_locales should be 0");
  Require(summary.unique_timezones == 0, "empty unique_timezones should be 0");
  Require(summary.by_locale.empty(), "empty by_locale should be empty");
  Require(summary.by_timezone.empty(), "empty by_timezone should be empty");

  const std::string expected_json =
      R"({"total_anchors":0,"unique_locales":0,"unique_timezones":0,"by_locale":[],"by_timezone":[]})";
  Require(prismd::AnchorLocaleSummaryToJson(summary) == expected_json,
          "empty AnchorLocaleSummaryToJson should match canonical JSON");
}

void TestAnchorLocaleSummaryControlledAnchors() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"real-win11-rtx4070-us", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"real-mac15-m3pro-us", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"real-linux-rtx4080-de", "linux", "NVIDIA RTX 4080", "Europe/Berlin"},
      {"real-custom-fallback-jp", "linux", "AMD RX 7900", "   "},
      {"real-custom-unmapped", "linux", "Intel UHD", ""},
  };

  const prismd::AnchorLocaleSummary summary =
      prismd::BuildAnchorLocaleSummary(anchors);

  Require(summary.total_anchors == 5, "controlled total_anchors should be 5");
  Require(summary.unique_locales == 4,
          "controlled unique_locales should be 4 (en-US, de-DE, ja-JP, unknown)");
  Require(summary.unique_timezones == 4,
          "controlled unique_timezones should be 4 (unknown, America/Los_Angeles, America/New_York, Europe/Berlin)");

  // Locale buckets: en-US (2, 40%), de-DE (1, 20%), ja-JP (1, 20%), unknown (1, 20%)
  Require(summary.by_locale.size() == 4, "controlled by_locale should have 4 buckets");
  Require(summary.by_locale[0].name == "en-US" &&
              summary.by_locale[0].count == 2 &&
              std::fabs(summary.by_locale[0].percentage - 40.0) < 1e-9,
          "first locale bucket should be en-US (2, 40%)");
  Require(summary.by_locale[1].name == "de-DE" &&
              summary.by_locale[1].count == 1 &&
              std::fabs(summary.by_locale[1].percentage - 20.0) < 1e-9,
          "second locale bucket should be de-DE (1, 20%)");
  Require(summary.by_locale[2].name == "ja-JP" &&
              summary.by_locale[2].count == 1 &&
              std::fabs(summary.by_locale[2].percentage - 20.0) < 1e-9,
          "third locale bucket should be ja-JP derived from anchor_id suffix (1, 20%)");
  Require(summary.by_locale[3].name == "unknown" &&
              summary.by_locale[3].count == 1 &&
              std::fabs(summary.by_locale[3].percentage - 20.0) < 1e-9,
          "fourth locale bucket should be unknown (1, 20%)");

  // Timezone buckets: unknown (2, 40%), America/Los_Angeles (1, 20%),
  // America/New_York (1, 20%), Europe/Berlin (1, 20%)
  Require(summary.by_timezone.size() == 4,
          "controlled by_timezone should have 4 buckets");
  Require(summary.by_timezone[0].name == "unknown" &&
              summary.by_timezone[0].count == 2 &&
              std::fabs(summary.by_timezone[0].percentage - 40.0) < 1e-9,
          "first timezone bucket should be unknown (2, 40%)");
  Require(summary.by_timezone[1].name == "America/Los_Angeles" &&
              summary.by_timezone[1].count == 1 &&
              std::fabs(summary.by_timezone[1].percentage - 20.0) < 1e-9,
          "second timezone bucket should be America/Los_Angeles (1, 20%)");
  Require(summary.by_timezone[2].name == "America/New_York" &&
              summary.by_timezone[2].count == 1 &&
              std::fabs(summary.by_timezone[2].percentage - 20.0) < 1e-9,
          "third timezone bucket should be America/New_York (1, 20%)");
  Require(summary.by_timezone[3].name == "Europe/Berlin" &&
              summary.by_timezone[3].count == 1 &&
              std::fabs(summary.by_timezone[3].percentage - 20.0) < 1e-9,
          "fourth timezone bucket should be Europe/Berlin (1, 20%)");

  const std::string expected_json =
      R"({"total_anchors":5,"unique_locales":4,"unique_timezones":4,"by_locale":[{"name":"en-US","count":2,"percentage":40.00},{"name":"de-DE","count":1,"percentage":20.00},{"name":"ja-JP","count":1,"percentage":20.00},{"name":"unknown","count":1,"percentage":20.00}],"by_timezone":[{"name":"unknown","count":2,"percentage":40.00},{"name":"America/Los_Angeles","count":1,"percentage":20.00},{"name":"America/New_York","count":1,"percentage":20.00},{"name":"Europe/Berlin","count":1,"percentage":20.00}]})";
  Require(prismd::AnchorLocaleSummaryToJson(summary) == expected_json,
          "controlled AnchorLocaleSummaryToJson should match canonical JSON");
}

void TestAnchorLocaleSummaryRealBuiltinAnchors() {
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors(\"../../tools/capture/samples\") should return non-empty anchors");

  const prismd::AnchorLocaleSummary summary =
      prismd::BuildAnchorLocaleSummary(anchors);

  Require(summary.total_anchors == anchors.size(),
          "real anchors total_anchors should match loaded anchor count");
  Require(summary.unique_locales == summary.by_locale.size(),
          "unique_locales should equal by_locale.size()");
  Require(summary.unique_timezones == summary.by_timezone.size(),
          "unique_timezones should equal by_timezone.size()");
  Require(summary.unique_locales > 0,
          "real anchors unique_locales should be > 0");
  Require(summary.unique_timezones > 0,
          "real anchors unique_timezones should be > 0");
  Require(summary.unique_locales <= summary.total_anchors,
          "unique_locales must not exceed total_anchors");
  Require(summary.unique_timezones <= summary.total_anchors,
          "unique_timezones must not exceed total_anchors");

  std::size_t locale_count_sum = 0;
  double locale_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_locale.size(); ++i) {
    const auto& bucket = summary.by_locale[i];
    Require(!bucket.name.empty(), "locale bucket name must be non-empty");
    Require(bucket.count > 0, "locale bucket count must be > 0");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(summary.total_anchors);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "locale bucket percentage should match count / total_anchors * 100");
    locale_count_sum += bucket.count;
    locale_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_locale[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.name < bucket.name),
              "by_locale must be sorted by count desc then name asc");
    }
  }
  Require(locale_count_sum == summary.total_anchors,
          "sum of by_locale bucket counts must equal total_anchors");
  Require(std::fabs(locale_pct_sum - 100.0) < 1e-6,
          "sum of by_locale percentages must equal 100.0");

  std::size_t tz_count_sum = 0;
  double tz_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_timezone.size(); ++i) {
    const auto& bucket = summary.by_timezone[i];
    Require(!bucket.name.empty(), "timezone bucket name must be non-empty");
    Require(bucket.count > 0, "timezone bucket count must be > 0");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(summary.total_anchors);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "timezone bucket percentage should match count / total_anchors * 100");
    tz_count_sum += bucket.count;
    tz_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_timezone[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.name < bucket.name),
              "by_timezone must be sorted by count desc then name asc");
    }
  }
  Require(tz_count_sum == summary.total_anchors,
          "sum of by_timezone bucket counts must equal total_anchors");
  Require(std::fabs(tz_pct_sum - 100.0) < 1e-6,
          "sum of by_timezone percentages must equal 100.0");

  const std::string json = prismd::AnchorLocaleSummaryToJson(summary);
  const std::string expected_prefix =
      "{\"total_anchors\":" + std::to_string(summary.total_anchors) +
      ",\"unique_locales\":" + std::to_string(summary.unique_locales) +
      ",\"unique_timezones\":" + std::to_string(summary.unique_timezones) +
      ",\"by_locale\":[";
  Require(json.find(expected_prefix) == 0,
          "real anchors AnchorLocaleSummaryToJson should start with expected counts");
  Require(json.find(",\"by_timezone\":[") != std::string::npos,
          "real anchors AnchorLocaleSummaryToJson should include by_timezone array");
  Require(json.back() == '}',
          "real anchors AnchorLocaleSummaryToJson should end with closing brace");

  for (const auto& bucket : summary.by_locale) {
    Require(json.find("\"" + bucket.name + "\"") != std::string::npos,
            "real anchors JSON must contain each locale bucket name");
  }
  for (const auto& bucket : summary.by_timezone) {
    Require(json.find("\"" + bucket.name + "\"") != std::string::npos,
            "real anchors JSON must contain each timezone bucket name");
  }
}

void TestAnchorLocaleSummaryToJsonEscapingAndNonFinite() {
  prismd::AnchorLocaleSummary custom{};
  custom.total_anchors = 1;
  custom.unique_locales = 1;
  custom.unique_timezones = 1;

  prismd::AnchorLocaleBucket loc{};
  loc.name = "loc\"\\\b\f\n\r\t";
  loc.name.push_back('\x07');
  loc.count = 1;
  loc.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.by_locale.push_back(loc);

  prismd::AnchorLocaleBucket tz{};
  tz.name = "Area/\"City\"\\1";
  tz.count = 1;
  tz.percentage = std::numeric_limits<double>::infinity();
  custom.by_timezone.push_back(tz);

  const std::string expected_json =
      R"({"total_anchors":1,"unique_locales":1,"unique_timezones":1,"by_locale":[{"name":"loc\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00}],"by_timezone":[{"name":"Area/\"City\"\\1","count":1,"percentage":0.00}]})";
  Require(prismd::AnchorLocaleSummaryToJson(custom) == expected_json,
          "AnchorLocaleSummaryToJson must escape special chars and clamp non-finite doubles to 0.00");
}

}  // namespace

int main() {
  TestFleetEngineDistributionEmptyStore();
  TestFleetEngineDistributionSingleEngineStore();
  TestFleetEngineDistributionMixedChromiumAndGecko();
  TestFleetEngineDistributionToJsonEscapingAndNonFinite();

  TestAnchorLocaleSummaryEmptyVector();
  TestAnchorLocaleSummaryControlledAnchors();
  TestAnchorLocaleSummaryRealBuiltinAnchors();
  TestAnchorLocaleSummaryToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_engine_distribution_and_locale_summary","status":"PASS"})"
            << "\n";
  return 0;
}
