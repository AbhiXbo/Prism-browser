// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Anchor Coverage Aggregator
// and Audit Ledger Actor & Action Summary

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
#include "audit_actor_summary.h"
#include "audit_ledger.h"
#include "fleet_anchor_coverage.h"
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
           ("prismd_ac_aa_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetAnchorCoverageEmptyStore() {
  ScopedTempDir temp_dir("anchor_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  // Case 1: Empty store and empty anchor catalog.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::FleetAnchorCoverage empty_cov =
      prismd::BuildFleetAnchorCoverage(store, empty_anchors);

  Require(empty_cov.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(empty_cov.profiles_with_valid_anchor == 0,
          "empty store profiles_with_valid_anchor should be 0");
  Require(empty_cov.profiles_with_missing_anchor == 0,
          "empty store profiles_with_missing_anchor should be 0");
  Require(empty_cov.unique_anchors_used == 0,
          "empty store unique_anchors_used should be 0");
  Require(empty_cov.catalog_anchor_count == 0,
          "empty catalog catalog_anchor_count should be 0");
  Require(std::fabs(empty_cov.valid_coverage_pct - 0.0) < 1e-9,
          "empty store valid_coverage_pct should be 0.0");
  Require(empty_cov.top_anchors.empty(),
          "empty store top_anchors should be empty");

  const std::string expected_empty_json =
      R"({"total_profiles":0,"profiles_with_valid_anchor":0,"profiles_with_missing_anchor":0,"unique_anchors_used":0,"catalog_anchor_count":0,"valid_coverage_pct":0.00,"top_anchors":[]})";
  Require(prismd::FleetAnchorCoverageToJson(empty_cov) == expected_empty_json,
          "empty FleetAnchorCoverageToJson should match canonical JSON");

  // Case 2: Empty store with real built-in catalog anchors.
  const std::vector<prismd::AnchorSummary> real_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!real_anchors.empty(),
          "LoadBuiltinAnchors(\"../../tools/capture/samples\") should return non-empty anchors");

  const prismd::FleetAnchorCoverage catalog_cov =
      prismd::BuildFleetAnchorCoverage(store, real_anchors);
  Require(catalog_cov.total_profiles == 0,
          "empty store with real catalog total_profiles should be 0");
  Require(catalog_cov.profiles_with_valid_anchor == 0,
          "empty store with real catalog profiles_with_valid_anchor should be 0");
  Require(catalog_cov.profiles_with_missing_anchor == 0,
          "empty store with real catalog profiles_with_missing_anchor should be 0");
  Require(catalog_cov.unique_anchors_used == 0,
          "empty store with real catalog unique_anchors_used should be 0");
  Require(catalog_cov.catalog_anchor_count > 0,
          "real catalog catalog_anchor_count should be > 0");
  Require(std::fabs(catalog_cov.valid_coverage_pct - 0.0) < 1e-9,
          "empty store with real catalog valid_coverage_pct should be 0.0");
  Require(catalog_cov.top_anchors.empty(),
          "empty store with real catalog top_anchors should be empty");

  const std::string expected_catalog_json =
      "{\"total_profiles\":0,\"profiles_with_valid_anchor\":0,"
      "\"profiles_with_missing_anchor\":0,\"unique_anchors_used\":0,"
      "\"catalog_anchor_count\":" +
      std::to_string(catalog_cov.catalog_anchor_count) +
      ",\"valid_coverage_pct\":0.00,\"top_anchors\":[]}";
  Require(prismd::FleetAnchorCoverageToJson(catalog_cov) ==
              expected_catalog_json,
          "empty store with real catalog JSON should match canonical JSON");
}

void TestFleetAnchorCoverageRealValidAndMissingAnchors() {
  ScopedTempDir temp_dir("anchor_real_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const std::vector<prismd::AnchorSummary> real_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!real_anchors.empty(),
          "real built-in anchors should be non-empty");

  const std::string primary_real_anchor = "real-windows11-rtx4070-us";
  bool found_primary = false;
  std::string secondary_real_anchor;
  for (const auto& anchor : real_anchors) {
    if (anchor.anchor_id == primary_real_anchor) {
      found_primary = true;
    } else if (secondary_real_anchor.empty() && !anchor.anchor_id.empty()) {
      secondary_real_anchor = anchor.anchor_id;
    }
  }
  Require(found_primary,
          "real-windows11-rtx4070-us must exist in built-in anchor catalog");
  Require(!secondary_real_anchor.empty(),
          "built-in anchor catalog should contain a second distinct anchor");

  const prismd::ProfileRecord p1 =
      store.CreateProfile("WinValid1", primary_real_anchor, "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("WinValid2", primary_real_anchor, "chromium");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("SecondValid", secondary_real_anchor, "gecko");
  const prismd::ProfileRecord p4 =
      store.CreateProfile("MissingUnknown", "missing-anchor-does-not-exist",
                          "chromium");
  const prismd::ProfileRecord p5 =
      store.CreateProfile("MissingEmpty", "", "gecko");
  const prismd::ProfileRecord p_deleted =
      store.CreateProfile("DeletedValid", primary_real_anchor, "chromium");

  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() &&
              !p4.id.empty() && !p5.id.empty() && !p_deleted.id.empty(),
          "all created profiles should have non-empty ids");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted should succeed");

  const prismd::FleetAnchorCoverage coverage =
      prismd::BuildFleetAnchorCoverage(store, real_anchors);

  Require(coverage.total_profiles == 5,
          "total_profiles should be 5 (excluding deleted profile)");
  Require(coverage.profiles_with_valid_anchor == 3,
          "profiles_with_valid_anchor should be 3");
  Require(coverage.profiles_with_missing_anchor == 2,
          "profiles_with_missing_anchor should be 2 (unknown + empty)");
  Require(coverage.unique_anchors_used == 2,
          "unique_anchors_used should be 2");
  Require(coverage.catalog_anchor_count >= 2,
          "catalog_anchor_count should be >= 2");
  Require(std::fabs(coverage.valid_coverage_pct - 60.0) < 1e-9,
          "valid_coverage_pct should be 60.0 (3 / 5)");

  Require(coverage.top_anchors.size() == 2,
          "top_anchors should have 2 buckets");
  Require(coverage.top_anchors[0].anchor_id == primary_real_anchor &&
              coverage.top_anchors[0].count == 2 &&
              std::fabs(coverage.top_anchors[0].percentage - 40.0) < 1e-9,
          "first top_anchors bucket should be real-windows11-rtx4070-us (2, 40%)");
  Require(coverage.top_anchors[1].anchor_id == secondary_real_anchor &&
              coverage.top_anchors[1].count == 1 &&
              std::fabs(coverage.top_anchors[1].percentage - 20.0) < 1e-9,
          "second top_anchors bucket should be secondary real anchor (1, 20%)");

  std::size_t bucket_sum = 0;
  for (const auto& bucket : coverage.top_anchors) {
    bucket_sum += bucket.count;
  }
  Require(bucket_sum == coverage.profiles_with_valid_anchor,
          "sum of top_anchors bucket counts must equal profiles_with_valid_anchor");

  const std::string json = prismd::FleetAnchorCoverageToJson(coverage);
  const std::string expected_json =
      "{\"total_profiles\":5,\"profiles_with_valid_anchor\":3,"
      "\"profiles_with_missing_anchor\":2,\"unique_anchors_used\":2,"
      "\"catalog_anchor_count\":" +
      std::to_string(coverage.catalog_anchor_count) +
      ",\"valid_coverage_pct\":60.00,\"top_anchors\":["
      "{\"anchor_id\":\"" + primary_real_anchor +
      "\",\"count\":2,\"percentage\":40.00},"
      "{\"anchor_id\":\"" + secondary_real_anchor +
      "\",\"count\":1,\"percentage\":20.00}]}";
  Require(json == expected_json,
          "real mixed FleetAnchorCoverageToJson should match canonical JSON");
}

void TestFleetAnchorCoverageControlledTieBreakAndCatalogDedup() {
  ScopedTempDir temp_dir("anchor_controlled");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  // Includes duplicate and empty anchor IDs to verify catalog deduplication.
  const std::vector<prismd::AnchorSummary> anchors = {
      {"real-windows11-rtx4070-us", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"real-windows11-rtx4070-us", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"anchor-alpha", "linux", "AMD Radeon", "Europe/Berlin"},
      {"anchor-beta", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"", "unknown", "None", "UTC"},
  };

  store.CreateProfile("P1", "anchor-beta", "chromium");
  store.CreateProfile("P2", "anchor-alpha", "chromium");
  store.CreateProfile("P3", "real-windows11-rtx4070-us", "gecko");
  store.CreateProfile("P4", "unknown-missing-anchor", "chromium");

  const prismd::FleetAnchorCoverage coverage =
      prismd::BuildFleetAnchorCoverage(store, anchors);

  Require(coverage.total_profiles == 4, "controlled total_profiles should be 4");
  Require(coverage.profiles_with_valid_anchor == 3,
          "controlled profiles_with_valid_anchor should be 3");
  Require(coverage.profiles_with_missing_anchor == 1,
          "controlled profiles_with_missing_anchor should be 1");
  Require(coverage.unique_anchors_used == 3,
          "controlled unique_anchors_used should be 3");
  Require(coverage.catalog_anchor_count == 3,
          "catalog_anchor_count should deduplicate duplicates and skip empty ids");
  Require(std::fabs(coverage.valid_coverage_pct - 75.0) < 1e-9,
          "controlled valid_coverage_pct should be 75.0");

  // All 3 valid anchors have count 1, so order must be anchor_id ascending.
  Require(coverage.top_anchors.size() == 3, "controlled top_anchors size should be 3");
  Require(coverage.top_anchors[0].anchor_id == "anchor-alpha" &&
              coverage.top_anchors[0].count == 1 &&
              std::fabs(coverage.top_anchors[0].percentage - 25.0) < 1e-9,
          "tie-break bucket 0 should be anchor-alpha");
  Require(coverage.top_anchors[1].anchor_id == "anchor-beta" &&
              coverage.top_anchors[1].count == 1 &&
              std::fabs(coverage.top_anchors[1].percentage - 25.0) < 1e-9,
          "tie-break bucket 1 should be anchor-beta");
  Require(coverage.top_anchors[2].anchor_id == "real-windows11-rtx4070-us" &&
              coverage.top_anchors[2].count == 1 &&
              std::fabs(coverage.top_anchors[2].percentage - 25.0) < 1e-9,
          "tie-break bucket 2 should be real-windows11-rtx4070-us");

  const std::string expected_json =
      R"({"total_profiles":4,"profiles_with_valid_anchor":3,"profiles_with_missing_anchor":1,"unique_anchors_used":3,"catalog_anchor_count":3,"valid_coverage_pct":75.00,"top_anchors":[{"anchor_id":"anchor-alpha","count":1,"percentage":25.00},{"anchor_id":"anchor-beta","count":1,"percentage":25.00},{"anchor_id":"real-windows11-rtx4070-us","count":1,"percentage":25.00}]})";
  Require(prismd::FleetAnchorCoverageToJson(coverage) == expected_json,
          "controlled FleetAnchorCoverageToJson should match canonical JSON");
}

void TestFleetAnchorCoverageToJsonEscapingAndNonFinite() {
  prismd::FleetAnchorCoverage custom{};
  custom.total_profiles = 2;
  custom.profiles_with_valid_anchor = 2;
  custom.profiles_with_missing_anchor = 0;
  custom.unique_anchors_used = 2;
  custom.catalog_anchor_count = 2;
  custom.valid_coverage_pct = std::numeric_limits<double>::quiet_NaN();

  prismd::FleetAnchorBucket b1{};
  b1.anchor_id = "a\"\\\b\f\n\r\t";
  b1.anchor_id.push_back('\x07');
  b1.count = 1;
  b1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::FleetAnchorBucket b2{};
  b2.anchor_id = "ok";
  b2.count = 1;
  b2.percentage = std::numeric_limits<double>::infinity();

  custom.top_anchors = {b1, b2};

  const std::string expected_json =
      R"({"total_profiles":2,"profiles_with_valid_anchor":2,"profiles_with_missing_anchor":0,"unique_anchors_used":2,"catalog_anchor_count":2,"valid_coverage_pct":0.00,"top_anchors":[{"anchor_id":"a\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00},{"anchor_id":"ok","count":1,"percentage":0.00}]})";
  Require(prismd::FleetAnchorCoverageToJson(custom) == expected_json,
          "FleetAnchorCoverageToJson must escape special chars and clamp non-finite doubles to 0.00");
}

void TestAuditActorSummaryEmptyLedger() {
  ScopedTempDir temp_dir("audit_empty");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::AuditActorSummary summary =
      prismd::BuildAuditActorSummary(ledger);

  Require(summary.total_events == 0, "empty ledger total_events should be 0");
  Require(summary.unique_actors == 0, "empty ledger unique_actors should be 0");
  Require(summary.unique_actions == 0,
          "empty ledger unique_actions should be 0");
  Require(summary.by_actor.empty(), "empty ledger by_actor should be empty");
  Require(summary.by_action.empty(), "empty ledger by_action should be empty");

  const std::string expected_json =
      R"({"total_events":0,"unique_actors":0,"unique_actions":0,"by_actor":[],"by_action":[]})";
  Require(prismd::AuditActorSummaryToJson(summary) == expected_json,
          "empty AuditActorSummaryToJson should match canonical JSON");
}

void TestAuditActorSummaryPopulatedMultipleActorsAndActions() {
  ScopedTempDir temp_dir("audit_populated");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  // 8 events across 4 unique actors and 5 unique actions:
  // Actors: alice (3), bob (2), daemon (1), unknown (2)
  //   Sorted by count desc, name asc:
  //   alice (3, 37.50%), bob (2, 25.00%), unknown (2, 25.00%), daemon (1, 12.50%)
  // Actions:
  //   profile.create (3, 37.50%)
  //   profile.launch (2, 25.00%)
  //   daemon.rotate (1, 12.50%)
  //   heartbeat (1, 12.50%)
  //   unknown (1, 12.50%)
  ledger.Append("profile.create", "actor=alice; profile=p1");
  ledger.Append("profile.create", "profile=p2, actor=alice|ok");
  ledger.Append("profile.launch", "note=start actor=alice");
  ledger.Append("profile.create", "actor=bob");
  ledger.Append("profile.launch", "meta=x;actor=bob,status=ok");
  // "contractor=" must NOT match "actor=" due to boundary check; falls back to event prefix "daemon".
  ledger.Append("daemon.rotate", "contractor=mallory; ok=true");
  // No actor= token and no '.' in event -> actor "unknown", action "heartbeat".
  ledger.Append("heartbeat", "tick=1");
  // Whitespace-only event -> actor "unknown", action "unknown".
  ledger.Append("   ", "actor=   ; empty");

  Require(ledger.VerifyChain(), "audit ledger hash chain should verify");

  const prismd::AuditActorSummary summary =
      prismd::BuildAuditActorSummary(ledger);

  Require(summary.total_events == 8, "populated total_events should be 8");
  Require(summary.unique_actors == 4, "populated unique_actors should be 4");
  Require(summary.unique_actions == 5, "populated unique_actions should be 5");
  Require(summary.by_actor.size() == summary.unique_actors,
          "by_actor size should equal unique_actors");
  Require(summary.by_action.size() == summary.unique_actions,
          "by_action size should equal unique_actions");

  // Verify bucket sums and deterministic ordering for by_actor.
  std::size_t actor_sum = 0;
  double actor_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_actor.size(); ++i) {
    const auto& bucket = summary.by_actor[i];
    actor_sum += bucket.count;
    actor_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_actor[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.name < bucket.name),
              "by_actor must be sorted by count desc then name asc");
    }
  }
  Require(actor_sum == summary.total_events,
          "sum of by_actor bucket counts must equal total_events");
  Require(std::fabs(actor_pct_sum - 100.0) < 1e-6,
          "sum of by_actor percentages must equal 100.0");

  Require(summary.by_actor[0].name == "alice" &&
              summary.by_actor[0].count == 3 &&
              std::fabs(summary.by_actor[0].percentage - 37.5) < 1e-9,
          "by_actor[0] should be alice (3, 37.5%)");
  Require(summary.by_actor[1].name == "bob" &&
              summary.by_actor[1].count == 2 &&
              std::fabs(summary.by_actor[1].percentage - 25.0) < 1e-9,
          "by_actor[1] should be bob (2, 25.0%)");
  Require(summary.by_actor[2].name == "unknown" &&
              summary.by_actor[2].count == 2 &&
              std::fabs(summary.by_actor[2].percentage - 25.0) < 1e-9,
          "by_actor[2] should be unknown (2, 25.0%)");
  Require(summary.by_actor[3].name == "daemon" &&
              summary.by_actor[3].count == 1 &&
              std::fabs(summary.by_actor[3].percentage - 12.5) < 1e-9,
          "by_actor[3] should be daemon (1, 12.5%)");

  // Verify bucket sums and deterministic ordering for by_action.
  std::size_t action_sum = 0;
  double action_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_action.size(); ++i) {
    const auto& bucket = summary.by_action[i];
    action_sum += bucket.count;
    action_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_action[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.name < bucket.name),
              "by_action must be sorted by count desc then name asc");
    }
  }
  Require(action_sum == summary.total_events,
          "sum of by_action bucket counts must equal total_events");
  Require(std::fabs(action_pct_sum - 100.0) < 1e-6,
          "sum of by_action percentages must equal 100.0");

  Require(summary.by_action[0].name == "profile.create" &&
              summary.by_action[0].count == 3 &&
              std::fabs(summary.by_action[0].percentage - 37.5) < 1e-9,
          "by_action[0] should be profile.create (3, 37.5%)");
  Require(summary.by_action[1].name == "profile.launch" &&
              summary.by_action[1].count == 2 &&
              std::fabs(summary.by_action[1].percentage - 25.0) < 1e-9,
          "by_action[1] should be profile.launch (2, 25.0%)");
  Require(summary.by_action[2].name == "daemon.rotate" &&
              summary.by_action[2].count == 1 &&
              std::fabs(summary.by_action[2].percentage - 12.5) < 1e-9,
          "by_action[2] should be daemon.rotate (1, 12.5%)");
  Require(summary.by_action[3].name == "heartbeat" &&
              summary.by_action[3].count == 1 &&
              std::fabs(summary.by_action[3].percentage - 12.5) < 1e-9,
          "by_action[3] should be heartbeat (1, 12.5%)");
  Require(summary.by_action[4].name == "unknown" &&
              summary.by_action[4].count == 1 &&
              std::fabs(summary.by_action[4].percentage - 12.5) < 1e-9,
          "by_action[4] should be unknown (1, 12.5%)");

  const std::string expected_json =
      R"({"total_events":8,"unique_actors":4,"unique_actions":5,"by_actor":[{"name":"alice","count":3,"percentage":37.50},{"name":"bob","count":2,"percentage":25.00},{"name":"unknown","count":2,"percentage":25.00},{"name":"daemon","count":1,"percentage":12.50}],"by_action":[{"name":"profile.create","count":3,"percentage":37.50},{"name":"profile.launch","count":2,"percentage":25.00},{"name":"daemon.rotate","count":1,"percentage":12.50},{"name":"heartbeat","count":1,"percentage":12.50},{"name":"unknown","count":1,"percentage":12.50}]})";
  Require(prismd::AuditActorSummaryToJson(summary) == expected_json,
          "populated AuditActorSummaryToJson should match canonical JSON");
}

void TestAuditActorSummaryToJsonEscapingAndNonFinite() {
  prismd::AuditActorSummary custom{};
  custom.total_events = 1;
  custom.unique_actors = 1;
  custom.unique_actions = 1;

  prismd::AuditActorBucket actor_bucket{};
  actor_bucket.name = "u\"\\\b\f\n\r\t";
  actor_bucket.name.push_back('\x07');
  actor_bucket.count = 1;
  actor_bucket.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.by_actor.push_back(actor_bucket);

  prismd::AuditActorBucket action_bucket{};
  action_bucket.name = "act/\"1\"\\x";
  action_bucket.count = 1;
  action_bucket.percentage = std::numeric_limits<double>::infinity();
  custom.by_action.push_back(action_bucket);

  const std::string expected_json =
      R"({"total_events":1,"unique_actors":1,"unique_actions":1,"by_actor":[{"name":"u\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00}],"by_action":[{"name":"act/\"1\"\\x","count":1,"percentage":0.00}]})";
  Require(prismd::AuditActorSummaryToJson(custom) == expected_json,
          "AuditActorSummaryToJson must escape special chars and clamp non-finite doubles to 0.00");
}

}  // namespace

int main() {
  TestFleetAnchorCoverageEmptyStore();
  TestFleetAnchorCoverageRealValidAndMissingAnchors();
  TestFleetAnchorCoverageControlledTieBreakAndCatalogDedup();
  TestFleetAnchorCoverageToJsonEscapingAndNonFinite();

  TestAuditActorSummaryEmptyLedger();
  TestAuditActorSummaryPopulatedMultipleActorsAndActions();
  TestAuditActorSummaryToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_anchor_coverage_and_audit_actors","status":"PASS"})"
            << "\n";
  return 0;
}
