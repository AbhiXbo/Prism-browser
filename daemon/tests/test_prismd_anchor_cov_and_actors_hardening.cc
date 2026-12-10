// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Anchor Coverage Aggregator
// and Audit Ledger Actor & Action Summary

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <utility>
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
           ("prismd_ac_aa_harden_" + suffix + "_" + std::to_string(now));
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

void AssertFleetAnchorCoverageInvariants(
    const prismd::FleetAnchorCoverage& coverage) {
  Require(coverage.profiles_with_valid_anchor +
                  coverage.profiles_with_missing_anchor ==
              coverage.total_profiles,
          "valid + missing profiles must equal total_profiles");
  Require(coverage.unique_anchors_used == coverage.top_anchors.size(),
          "unique_anchors_used must match top_anchors.size()");
  Require(coverage.unique_anchors_used <= coverage.profiles_with_valid_anchor,
          "unique_anchors_used must not exceed profiles_with_valid_anchor");
  Require(coverage.unique_anchors_used <= coverage.catalog_anchor_count,
          "unique_anchors_used must not exceed catalog_anchor_count");
  Require(std::isfinite(coverage.valid_coverage_pct),
          "valid_coverage_pct must be finite");
  Require(coverage.valid_coverage_pct >= 0.0 &&
              coverage.valid_coverage_pct <= 100.0,
          "valid_coverage_pct must be bounded in [0, 100]");

  if (coverage.total_profiles == 0) {
    Require(std::fabs(coverage.valid_coverage_pct - 0.0) < 1e-9,
            "zero profiles must have 0.0 valid_coverage_pct");
    Require(coverage.top_anchors.empty(),
            "zero profiles must have empty top_anchors");
  } else {
    const double expected_cov =
        100.0 * static_cast<double>(coverage.profiles_with_valid_anchor) /
        static_cast<double>(coverage.total_profiles);
    Require(std::fabs(coverage.valid_coverage_pct - expected_cov) < 1e-9,
            "valid_coverage_pct must equal valid / total * 100");
  }

  std::size_t bucket_count_sum = 0;
  double bucket_pct_sum = 0.0;
  for (std::size_t i = 0; i < coverage.top_anchors.size(); ++i) {
    const auto& bucket = coverage.top_anchors[i];
    Require(!bucket.anchor_id.empty(),
            "top_anchors bucket anchor_id must be non-empty");
    Require(bucket.count >= 1 &&
                bucket.count <= coverage.profiles_with_valid_anchor,
            "top_anchors bucket count must be in [1, profiles_with_valid_anchor]");
    Require(std::isfinite(bucket.percentage),
            "top_anchors bucket percentage must be finite");
    Require(bucket.percentage > 0.0 && bucket.percentage <= 100.0,
            "top_anchors bucket percentage must be bounded in (0, 100]");
    const double expected_pct =
        100.0 * static_cast<double>(bucket.count) /
        static_cast<double>(coverage.total_profiles);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "top_anchors bucket percentage must equal count / total * 100");
    bucket_count_sum += bucket.count;
    bucket_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = coverage.top_anchors[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count &&
                   prev.anchor_id < bucket.anchor_id),
              "top_anchors must be sorted by count desc then anchor_id asc");
    }
  }

  Require(bucket_count_sum == coverage.profiles_with_valid_anchor,
          "sum of top_anchors counts must equal profiles_with_valid_anchor");
  Require(std::fabs(bucket_pct_sum - coverage.valid_coverage_pct) < 1e-6,
          "sum of top_anchors percentages must equal valid_coverage_pct");
}

void AssertAuditActorSummaryInvariants(
    const prismd::AuditActorSummary& summary) {
  Require(summary.unique_actors == summary.by_actor.size(),
          "unique_actors must equal by_actor.size()");
  Require(summary.unique_actions == summary.by_action.size(),
          "unique_actions must equal by_action.size()");
  Require(summary.unique_actors <= summary.total_events,
          "unique_actors must not exceed total_events");
  Require(summary.unique_actions <= summary.total_events,
          "unique_actions must not exceed total_events");

  auto check_buckets = [&](const std::vector<prismd::AuditActorBucket>& vec) {
    std::size_t count_sum = 0;
    double pct_sum = 0.0;
    for (std::size_t i = 0; i < vec.size(); ++i) {
      const auto& bucket = vec[i];
      Require(!bucket.name.empty(), "audit bucket name must be non-empty");
      Require(bucket.count >= 1 && bucket.count <= summary.total_events,
              "audit bucket count must be in [1, total_events]");
      Require(std::isfinite(bucket.percentage),
              "audit bucket percentage must be finite");
      Require(bucket.percentage > 0.0 && bucket.percentage <= 100.0,
              "audit bucket percentage must be bounded in (0, 100]");
      const double expected_pct =
          100.0 * static_cast<double>(bucket.count) /
          static_cast<double>(summary.total_events);
      Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
              "audit bucket percentage must equal count / total_events * 100");
      count_sum += bucket.count;
      pct_sum += bucket.percentage;
      if (i > 0) {
        const auto& prev = vec[i - 1];
        Require(prev.count > bucket.count ||
                    (prev.count == bucket.count && prev.name < bucket.name),
                "audit buckets must be sorted by count desc then name asc");
      }
    }
    Require(count_sum == summary.total_events,
            "sum of audit bucket counts must equal total_events");
    if (summary.total_events == 0) {
      Require(std::fabs(pct_sum - 0.0) < 1e-9,
              "empty audit bucket percentage sum must be 0.0");
    } else {
      Require(std::fabs(pct_sum - 100.0) < 1e-6,
              "non-empty audit bucket percentage sum must equal 100.0");
    }
  };

  check_buckets(summary.by_actor);
  check_buckets(summary.by_action);
}

void TestEmptyStoresAndLedgers() {
  ScopedTempDir temp_dir("empty_stores_ledgers");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  // 1. Empty store + empty catalog.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::FleetAnchorCoverage empty_cov =
      prismd::BuildFleetAnchorCoverage(store, empty_anchors);
  AssertFleetAnchorCoverageInvariants(empty_cov);
  Require(empty_cov.total_profiles == 0 && empty_cov.catalog_anchor_count == 0,
          "empty store and catalog must yield all-zero coverage");
  const std::string expected_empty_cov_json =
      R"({"total_profiles":0,"profiles_with_valid_anchor":0,"profiles_with_missing_anchor":0,"unique_anchors_used":0,"catalog_anchor_count":0,"valid_coverage_pct":0.00,"top_anchors":[]})";
  Require(prismd::FleetAnchorCoverageToJson(empty_cov) ==
              expected_empty_cov_json,
          "empty FleetAnchorCoverageToJson must match canonical JSON");

  // 2. Empty store + catalog containing only empty anchor IDs.
  const std::vector<prismd::AnchorSummary> blank_anchors = {
      {"", "windows", "GPU-A", "UTC"},
      {"", "linux", "GPU-B", "UTC"},
  };
  const prismd::FleetAnchorCoverage blank_cov =
      prismd::BuildFleetAnchorCoverage(store, blank_anchors);
  AssertFleetAnchorCoverageInvariants(blank_cov);
  Require(blank_cov.catalog_anchor_count == 0,
          "catalog entries with empty anchor_id must be ignored");

  // 3. Empty store + real built-in catalog.
  const std::vector<prismd::AnchorSummary> builtin_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!builtin_anchors.empty(),
          "builtin anchor catalog must be non-empty");
  const prismd::FleetAnchorCoverage builtin_empty_cov =
      prismd::BuildFleetAnchorCoverage(store, builtin_anchors);
  AssertFleetAnchorCoverageInvariants(builtin_empty_cov);
  Require(builtin_empty_cov.total_profiles == 0 &&
              builtin_empty_cov.catalog_anchor_count > 0,
          "empty store with builtin catalog must preserve catalog count");

  // 4. Store with only deleted profiles behaves identically to an empty store.
  const prismd::ProfileRecord ghost1 =
      store.CreateProfile("Ghost1", builtin_anchors.front().anchor_id, "chromium");
  const prismd::ProfileRecord ghost2 =
      store.CreateProfile("Ghost2", "nonexistent-anchor", "gecko");
  Require(store.DeleteProfile(ghost1.id) && store.DeleteProfile(ghost2.id),
          "deleting ghost profiles must succeed");
  const prismd::FleetAnchorCoverage all_deleted_cov =
      prismd::BuildFleetAnchorCoverage(store, builtin_anchors);
  AssertFleetAnchorCoverageInvariants(all_deleted_cov);
  Require(all_deleted_cov.total_profiles == 0 &&
              all_deleted_cov.profiles_with_valid_anchor == 0 &&
              all_deleted_cov.profiles_with_missing_anchor == 0 &&
              all_deleted_cov.top_anchors.empty(),
          "store with only deleted profiles must report 0 active profiles");

  // 5. Empty audit ledger.
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  const prismd::AuditActorSummary empty_summary =
      prismd::BuildAuditActorSummary(ledger);
  AssertAuditActorSummaryInvariants(empty_summary);
  Require(empty_summary.total_events == 0 &&
              empty_summary.unique_actors == 0 &&
              empty_summary.unique_actions == 0,
          "empty ledger must report 0 events, actors, and actions");
  const std::string expected_empty_actor_json =
      R"({"total_events":0,"unique_actors":0,"unique_actions":0,"by_actor":[],"by_action":[]})";
  Require(prismd::AuditActorSummaryToJson(empty_summary) ==
              expected_empty_actor_json,
          "empty AuditActorSummaryToJson must match canonical JSON");
}

void TestPopulatedProfilesAndCatalogDedup() {
  ScopedTempDir temp_dir("populated_profiles");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-gamma", "linux", "AMD RX 7900", "Europe/Berlin"},
      {"anchor-alpha", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"anchor-alpha", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"anchor-beta", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"anchor-unused", "linux", "Intel UHD", "UTC"},
      {"", "unknown", "None", "UTC"},
  };

  store.CreateProfile("P1", "anchor-beta", "chromium");
  store.CreateProfile("P2", "anchor-alpha", "chromium");
  store.CreateProfile("P3", "anchor-gamma", "gecko");
  store.CreateProfile("P4", "anchor-gamma", "chromium");
  store.CreateProfile("P5", "anchor-alpha", "gecko");
  // Missing / non-matching cases: empty, whitespace-padded, unknown.
  store.CreateProfile("P6", "", "chromium");
  store.CreateProfile("P7", " anchor-alpha ", "chromium");
  store.CreateProfile("P8", "unknown-anchor-id", "gecko");
  const prismd::ProfileRecord deleted_prof =
      store.CreateProfile("PDeleted", "anchor-unused", "chromium");
  Require(store.DeleteProfile(deleted_prof.id),
          "deleting PDeleted must succeed");

  const prismd::FleetAnchorCoverage coverage =
      prismd::BuildFleetAnchorCoverage(store, anchors);
  AssertFleetAnchorCoverageInvariants(coverage);

  Require(coverage.total_profiles == 8, "total_profiles should be 8");
  Require(coverage.profiles_with_valid_anchor == 5,
          "profiles_with_valid_anchor should be 5");
  Require(coverage.profiles_with_missing_anchor == 3,
          "profiles_with_missing_anchor should be 3");
  Require(coverage.unique_anchors_used == 3,
          "unique_anchors_used should be 3 (alpha, beta, gamma)");
  Require(coverage.catalog_anchor_count == 4,
          "catalog_anchor_count should deduplicate duplicates and skip empty");
  Require(std::fabs(coverage.valid_coverage_pct - 62.5) < 1e-9,
          "valid_coverage_pct should be 62.5 (5 / 8)");

  // Counts: anchor-alpha=2, anchor-gamma=2, anchor-beta=1.
  // Tie-break: anchor-alpha < anchor-gamma, then anchor-beta.
  Require(coverage.top_anchors.size() == 3, "top_anchors size should be 3");
  Require(coverage.top_anchors[0].anchor_id == "anchor-alpha" &&
              coverage.top_anchors[0].count == 2 &&
              std::fabs(coverage.top_anchors[0].percentage - 25.0) < 1e-9,
          "bucket 0 must be anchor-alpha (2, 25%)");
  Require(coverage.top_anchors[1].anchor_id == "anchor-gamma" &&
              coverage.top_anchors[1].count == 2 &&
              std::fabs(coverage.top_anchors[1].percentage - 25.0) < 1e-9,
          "bucket 1 must be anchor-gamma (2, 25%)");
  Require(coverage.top_anchors[2].anchor_id == "anchor-beta" &&
              coverage.top_anchors[2].count == 1 &&
              std::fabs(coverage.top_anchors[2].percentage - 12.5) < 1e-9,
          "bucket 2 must be anchor-beta (1, 12.5%)");

  const std::string json = prismd::FleetAnchorCoverageToJson(coverage);
  Require(json.find("anchor-unused") == std::string::npos,
          "deleted profile anchor must not appear in top_anchors JSON");
  Require(!HasRawControlChar(json),
          "populated FleetAnchorCoverageToJson must not contain control chars");
}

void TestPopulatedActorsAndParserEdgeCases() {
  ScopedTempDir temp_dir("populated_actors");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  // 10 events testing every ExtractActor & ExtractAction path:
  // 1) actor= at start of detail, semicolon delimiter -> actor: alice
  ledger.Append("profile.create", "actor=alice;profile=p1");
  // 2) actor= after comma, terminated by pipe -> actor: alice
  ledger.Append("profile.launch", "k=v,actor=alice|ok");
  // 3) empty actor= followed by valid actor= later -> actor: bob
  ledger.Append("profile.create", "actor= ; \tactor=bob\r\n");
  // 4) multiple valid actor= tokens -> first valid wins (bob)
  ledger.Append("profile.stop", "x=1|actor=bob;actor=ignored");
  // 5) substring boundary rejection (contractor=, xactor=) -> event prefix "proxy"
  ledger.Append("proxy.relay.start", "contractor=mallory,xactor=eve_rejected");
  // 6) event prefix with surrounding spaces before dot -> actor: vault
  ledger.Append("  vault . rotate  ", "status=ok");
  // 7) leading dot event -> dot_pos == 0 -> actor: unknown, action: ".hidden"
  ledger.Append(" .hidden ", "note=dot_prefix");
  // 8) no dot, no actor= -> actor: unknown, action: "heartbeat"
  ledger.Append("heartbeat", "tick=42");
  // 9) whitespace-only event with valid actor= -> actor: carol, action: "unknown"
  ledger.Append(" \t\n ", "meta=1 actor=carol");
  // 10) empty event and empty detail -> actor: unknown, action: "unknown"
  ledger.Append("", "");

  Require(ledger.VerifyChain(), "populated audit ledger chain must verify");

  const prismd::AuditActorSummary summary =
      prismd::BuildAuditActorSummary(ledger);
  AssertAuditActorSummaryInvariants(summary);

  // Actors: unknown (3), alice (2), bob (2), carol (1), proxy (1), vault (1)
  Require(summary.total_events == 10, "total_events should be 10");
  Require(summary.unique_actors == 6, "unique_actors should be 6");
  Require(summary.unique_actions == 8, "unique_actions should be 8");

  Require(summary.by_actor[0].name == "unknown" &&
              summary.by_actor[0].count == 3 &&
              std::fabs(summary.by_actor[0].percentage - 30.0) < 1e-9,
          "by_actor[0] must be unknown (3, 30%)");
  Require(summary.by_actor[1].name == "alice" &&
              summary.by_actor[1].count == 2 &&
              std::fabs(summary.by_actor[1].percentage - 20.0) < 1e-9,
          "by_actor[1] must be alice (2, 20%)");
  Require(summary.by_actor[2].name == "bob" &&
              summary.by_actor[2].count == 2 &&
              std::fabs(summary.by_actor[2].percentage - 20.0) < 1e-9,
          "by_actor[2] must be bob (2, 20%)");
  Require(summary.by_actor[3].name == "carol" &&
              summary.by_actor[3].count == 1 &&
              summary.by_actor[4].name == "proxy" &&
              summary.by_actor[4].count == 1 &&
              summary.by_actor[5].name == "vault" &&
              summary.by_actor[5].count == 1,
          "count-1 actors must tie-break lexicographically: carol, proxy, vault");

  // Top actions: profile.create (2), unknown (2), then 6 count-1 actions sorted asc.
  Require(summary.by_action[0].name == "profile.create" &&
              summary.by_action[0].count == 2,
          "by_action[0] must be profile.create (2)");
  Require(summary.by_action[1].name == "unknown" &&
              summary.by_action[1].count == 2,
          "by_action[1] must be unknown (2)");
  Require(summary.by_action[2].name == ".hidden" &&
              summary.by_action[3].name == "heartbeat" &&
              summary.by_action[4].name == "profile.launch" &&
              summary.by_action[5].name == "profile.stop" &&
              summary.by_action[6].name == "proxy.relay.start" &&
              summary.by_action[7].name == "vault . rotate",
          "count-1 actions must tie-break in strict ASCII ascending order");

  const std::string json = prismd::AuditActorSummaryToJson(summary);
  Require(json.find("\"mallory\"") == std::string::npos &&
              json.find("\"eve_rejected\"") == std::string::npos &&
              json.find("\"ignored\"") == std::string::npos,
          "rejected or secondary actor tokens must not appear in JSON");
  Require(!HasRawControlChar(json),
          "populated AuditActorSummaryToJson must not contain control chars");
}

void TestJsonEscapingAndNonFiniteSanitization() {
  // 1. FleetAnchorCoverageToJson: quotes, backslashes, control chars incl. NUL,
  //    JSON injection attempt, and NaN / +Inf / -Inf clamping.
  prismd::FleetAnchorCoverage cov{};
  cov.total_profiles = 3;
  cov.profiles_with_valid_anchor = 3;
  cov.profiles_with_missing_anchor = 0;
  cov.unique_anchors_used = 3;
  cov.catalog_anchor_count = 3;
  cov.valid_coverage_pct = -std::numeric_limits<double>::infinity();

  prismd::FleetAnchorBucket ab1{};
  ab1.anchor_id = "inj\",\"count\":999\\dir\b\f\n\r\t";
  ab1.anchor_id.push_back('\0');
  ab1.anchor_id.push_back('\x01');
  ab1.anchor_id.push_back('\x1f');
  ab1.count = 1;
  ab1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::FleetAnchorBucket ab2{};
  ab2.anchor_id = "pos-inf";
  ab2.count = 1;
  ab2.percentage = std::numeric_limits<double>::infinity();

  prismd::FleetAnchorBucket ab3{};
  ab3.anchor_id = "neg-inf";
  ab3.count = 1;
  ab3.percentage = -std::numeric_limits<double>::infinity();

  cov.top_anchors = {ab1, ab2, ab3};

  const std::string cov_json = prismd::FleetAnchorCoverageToJson(cov);
  Require(!HasRawControlChar(cov_json),
          "FleetAnchorCoverageToJson must escape all control chars < 0x20");
  const std::string expected_cov_json =
      R"({"total_profiles":3,"profiles_with_valid_anchor":3,"profiles_with_missing_anchor":0,"unique_anchors_used":3,"catalog_anchor_count":3,"valid_coverage_pct":0.00,"top_anchors":[{"anchor_id":"inj\",\"count\":999\\dir\b\f\n\r\t\u0000\u0001\u001f","count":1,"percentage":0.00},{"anchor_id":"pos-inf","count":1,"percentage":0.00},{"anchor_id":"neg-inf","count":1,"percentage":0.00}]})";
  Require(cov_json == expected_cov_json,
          "FleetAnchorCoverageToJson escaping and non-finite clamping mismatch");

  // 2. AuditActorSummaryToJson: full escaping + NaN / +Inf / -Inf clamping.
  prismd::AuditActorSummary act{};
  act.total_events = 2;
  act.unique_actors = 2;
  act.unique_actions = 2;

  prismd::AuditActorBucket actor1{};
  actor1.name = "actor\"\\x\b\f\n\r\t";
  actor1.name.push_back('\0');
  actor1.name.push_back('\x07');
  actor1.name.push_back('\x1b');
  actor1.count = 1;
  actor1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::AuditActorBucket actor2{};
  actor2.name = "neg-inf-actor";
  actor2.count = 1;
  actor2.percentage = -std::numeric_limits<double>::infinity();

  prismd::AuditActorBucket action1{};
  action1.name = "act\",\"evil\":true\\z";
  action1.name.push_back('\x02');
  action1.count = 1;
  action1.percentage = std::numeric_limits<double>::infinity();

  prismd::AuditActorBucket action2{};
  action2.name = "ok.action";
  action2.count = 1;
  action2.percentage = 50.0;

  act.by_actor = {actor1, actor2};
  act.by_action = {action1, action2};

  const std::string act_json = prismd::AuditActorSummaryToJson(act);
  Require(!HasRawControlChar(act_json),
          "AuditActorSummaryToJson must escape all control chars < 0x20");
  const std::string expected_act_json =
      R"({"total_events":2,"unique_actors":2,"unique_actions":2,"by_actor":[{"name":"actor\"\\x\b\f\n\r\t\u0000\u0007\u001b","count":1,"percentage":0.00},{"name":"neg-inf-actor","count":1,"percentage":0.00}],"by_action":[{"name":"act\",\"evil\":true\\z\u0002","count":1,"percentage":0.00},{"name":"ok.action","count":1,"percentage":50.00}]})";
  Require(act_json == expected_act_json,
          "AuditActorSummaryToJson escaping and non-finite clamping mismatch");

  // 3. End-to-end ledger append with quotes & backslashes in event and actor.
  ScopedTempDir temp_dir("e2e_escape");
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  ledger.Append(R"(ops."quoted"\act)", R"(actor=usr\"1\path)");
  const prismd::AuditActorSummary e2e_summary =
      prismd::BuildAuditActorSummary(ledger);
  AssertAuditActorSummaryInvariants(e2e_summary);
  const std::string e2e_json = prismd::AuditActorSummaryToJson(e2e_summary);
  Require(!HasRawControlChar(e2e_json),
          "end-to-end AuditActorSummaryToJson must not contain control chars");
  Require(e2e_json.find(R"(ops.\"quoted\"\\act)") != std::string::npos,
          "end-to-end JSON must escape quotes and backslashes in action");
}

void TestCoverageBoundsAcrossFleetAndLedgerSizes() {
  const std::vector<prismd::AnchorSummary> catalog = {
      {"a1", "windows", "RTX 4070", "America/New_York"},
      {"a2", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"a3", "linux", "AMD RX 7900", "Europe/Berlin"},
      {"a4", "windows", "Intel UHD", "UTC"},
  };

  // 1. 0% coverage: populated store with empty catalog and non-matching catalog.
  {
    ScopedTempDir temp_dir("bounds_zero_pct");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    for (std::size_t i = 0; i < 5; ++i) {
      store.CreateProfile("Miss-" + std::to_string(i), "unknown-anchor",
                          "chromium");
    }

    const prismd::FleetAnchorCoverage zero_empty_cat =
        prismd::BuildFleetAnchorCoverage(store, {});
    AssertFleetAnchorCoverageInvariants(zero_empty_cat);
    Require(zero_empty_cat.total_profiles == 5 &&
                zero_empty_cat.profiles_with_valid_anchor == 0 &&
                zero_empty_cat.profiles_with_missing_anchor == 5 &&
                std::fabs(zero_empty_cat.valid_coverage_pct - 0.0) < 1e-9,
            "empty catalog with populated store must yield 0% coverage");

    const prismd::FleetAnchorCoverage zero_mismatch =
        prismd::BuildFleetAnchorCoverage(store, catalog);
    AssertFleetAnchorCoverageInvariants(zero_mismatch);
    Require(zero_mismatch.profiles_with_valid_anchor == 0 &&
                zero_mismatch.profiles_with_missing_anchor == 5 &&
                zero_mismatch.catalog_anchor_count == 4 &&
                std::fabs(zero_mismatch.valid_coverage_pct - 0.0) < 1e-9,
            "non-matching catalog must yield 0% coverage");
  }

  // 2. 100% coverage: single profile (1/1) and multi-profile fleet (6/6).
  {
    ScopedTempDir temp_dir("bounds_full_pct");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    store.CreateProfile("Solo", "a1", "chromium");

    const prismd::FleetAnchorCoverage solo_cov =
        prismd::BuildFleetAnchorCoverage(store, catalog);
    AssertFleetAnchorCoverageInvariants(solo_cov);
    Require(std::fabs(solo_cov.valid_coverage_pct - 100.0) < 1e-9 &&
                solo_cov.profiles_with_missing_anchor == 0 &&
                solo_cov.top_anchors.size() == 1 &&
                std::fabs(solo_cov.top_anchors[0].percentage - 100.0) < 1e-9,
            "single valid profile must yield 100% coverage");

    for (std::size_t i = 0; i < 5; ++i) {
      store.CreateProfile("Full-" + std::to_string(i),
                          (i % 2 == 0) ? "a1" : "a2", "gecko");
    }
    const prismd::FleetAnchorCoverage full_cov =
        prismd::BuildFleetAnchorCoverage(store, catalog);
    AssertFleetAnchorCoverageInvariants(full_cov);
    Require(full_cov.total_profiles == 6 &&
                full_cov.profiles_with_valid_anchor == 6 &&
                full_cov.profiles_with_missing_anchor == 0 &&
                std::fabs(full_cov.valid_coverage_pct - 100.0) < 1e-9,
            "all-valid fleet must yield 100% coverage");
  }

  // 3. Prime denominator fleet (17 profiles: 11 valid across 4 anchors, 6 missing).
  {
    ScopedTempDir temp_dir("bounds_prime_fleet");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    for (std::size_t i = 0; i < 17; ++i) {
      std::string aid;
      if (i < 4) {
        aid = "a1";
      } else if (i < 7) {
        aid = "a2";
      } else if (i < 10) {
        aid = "a3";
      } else if (i < 11) {
        aid = "a4";
      } else if (i < 14) {
        aid = "missing-" + std::to_string(i);
      } else {
        aid = "";
      }
      store.CreateProfile("Prime-" + std::to_string(i), aid, "chromium");
    }

    const prismd::FleetAnchorCoverage prime_cov =
        prismd::BuildFleetAnchorCoverage(store, catalog);
    AssertFleetAnchorCoverageInvariants(prime_cov);
    Require(prime_cov.total_profiles == 17 &&
                prime_cov.profiles_with_valid_anchor == 11 &&
                prime_cov.profiles_with_missing_anchor == 6 &&
                prime_cov.unique_anchors_used == 4,
            "prime fleet counts mismatch");
  }

  // 4. Prime denominator audit ledger (13 events across 5 actors and 8 actions).
  {
    ScopedTempDir temp_dir("bounds_prime_ledger");
    prismd::AuditLedger ledger(temp_dir.path / "audit");
    const std::vector<std::pair<std::string, std::string>> events = {
        {"profile.create", "actor=u1"},
        {"profile.create", "actor=u1"},
        {"profile.launch", "actor=u1"},
        {"profile.launch", "actor=u2"},
        {"profile.stop", "actor=u2"},
        {"profile.stop", "actor=u2"},
        {"vault.rotate", "actor=u3"},
        {"vault.unlock", "actor=u3"},
        {"relay.start", "actor=u4"},
        {"relay.stop", "actor=u4"},
        {"daemon.sync", "ok=1"},
        {"daemon.sync", "ok=2"},
        {"daemon.sync", "ok=3"},
    };
    for (const auto& [ev, detail] : events) {
      ledger.Append(ev, detail);
    }

    const prismd::AuditActorSummary prime_summary =
        prismd::BuildAuditActorSummary(ledger);
    AssertAuditActorSummaryInvariants(prime_summary);
    Require(prime_summary.total_events == 13 &&
                prime_summary.unique_actors == 5 &&
                prime_summary.unique_actions == 8,
            "prime audit ledger summary counts mismatch");
  }
}

void TestDeterminismAcrossRunsAndPermutations() {
  // 1. FleetAnchorCoverage determinism: repeated runs, permuted profile
  //    creation order, reversed/rotated/duplicated catalog order.
  ScopedTempDir dir_a("det_cov_a");
  ScopedTempDir dir_b("det_cov_b");

  const std::vector<prismd::AnchorSummary> catalog_a = {
      {"anchor-z", "linux", "AMD", "UTC"},
      {"anchor-a", "windows", "NVIDIA", "America/New_York"},
      {"anchor-m", "macos", "Apple M3", "America/Los_Angeles"},
      {"anchor-unused", "linux", "Intel", "Europe/Berlin"},
  };
  std::vector<prismd::AnchorSummary> catalog_b(catalog_a.rbegin(),
                                               catalog_a.rend());
  catalog_b.push_back(catalog_a[1]);  // duplicate
  catalog_b.push_back({"", "unknown", "", "UTC"});

  prismd::ProfileStore store_a(dir_a.path / "profiles");
  store_a.CreateProfile("P1", "anchor-z", "chromium");
  store_a.CreateProfile("P2", "anchor-a", "gecko");
  store_a.CreateProfile("P3", "anchor-m", "chromium");
  store_a.CreateProfile("P4", "anchor-z", "chromium");
  store_a.CreateProfile("P5", "anchor-a", "gecko");
  store_a.CreateProfile("P6", "missing-1", "chromium");
  store_a.CreateProfile("P7", "", "gecko");

  prismd::ProfileStore store_b(dir_b.path / "profiles");
  store_b.CreateProfile("P7", "", "gecko");
  store_b.CreateProfile("P6", "missing-1", "chromium");
  store_b.CreateProfile("P5", "anchor-a", "gecko");
  store_b.CreateProfile("P4", "anchor-z", "chromium");
  store_b.CreateProfile("P3", "anchor-m", "chromium");
  store_b.CreateProfile("P2", "anchor-a", "gecko");
  store_b.CreateProfile("P1", "anchor-z", "chromium");

  const std::string cov_a1 = prismd::FleetAnchorCoverageToJson(
      prismd::BuildFleetAnchorCoverage(store_a, catalog_a));
  const std::string cov_a2 = prismd::FleetAnchorCoverageToJson(
      prismd::BuildFleetAnchorCoverage(store_a, catalog_a));
  const std::string cov_b = prismd::FleetAnchorCoverageToJson(
      prismd::BuildFleetAnchorCoverage(store_b, catalog_b));

  Require(cov_a1 == cov_a2,
          "repeated FleetAnchorCoverage builds must be byte-for-byte identical");
  Require(cov_a1 == cov_b,
          "permuted profile/catalog order must yield identical FleetAnchorCoverage JSON");

  // Builtin catalog determinism under reversal.
  const std::vector<prismd::AnchorSummary> builtin =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  std::vector<prismd::AnchorSummary> builtin_rev(builtin.rbegin(),
                                                 builtin.rend());
  Require(prismd::FleetAnchorCoverageToJson(
              prismd::BuildFleetAnchorCoverage(store_a, builtin)) ==
              prismd::FleetAnchorCoverageToJson(
                  prismd::BuildFleetAnchorCoverage(store_a, builtin_rev)),
          "builtin catalog reversal must yield identical FleetAnchorCoverage JSON");

  // 2. AuditActorSummary determinism: repeated runs + permuted append order.
  ScopedTempDir dir_la("det_led_a");
  ScopedTempDir dir_lb("det_led_b");
  ScopedTempDir dir_lc("det_led_c");

  const std::vector<std::pair<std::string, std::string>> entries = {
      {"profile.create", "actor=zeta;p=1"},
      {"profile.launch", "actor=alpha;p=1"},
      {"profile.create", "actor=alpha;p=2"},
      {"profile.launch", "actor=zeta;p=2"},
      {"vault.rotate", "ok=1"},
      {"relay.check", "ok=1"},
      {"heartbeat", "tick=1"},
      {"   ", "empty=1"},
  };

  prismd::AuditLedger ledger_a(dir_la.path / "audit");
  for (const auto& [ev, detail] : entries) {
    ledger_a.Append(ev, detail);
  }

  prismd::AuditLedger ledger_b(dir_lb.path / "audit");
  for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
    ledger_b.Append(it->first, it->second);
  }

  std::vector<std::pair<std::string, std::string>> rotated = entries;
  std::rotate(rotated.begin(), rotated.begin() + 3, rotated.end());
  prismd::AuditLedger ledger_c(dir_lc.path / "audit");
  for (const auto& [ev, detail] : rotated) {
    ledger_c.Append(ev, detail);
  }

  const std::string act_a1 =
      prismd::AuditActorSummaryToJson(prismd::BuildAuditActorSummary(ledger_a));
  const std::string act_a2 =
      prismd::AuditActorSummaryToJson(prismd::BuildAuditActorSummary(ledger_a));
  const std::string act_b =
      prismd::AuditActorSummaryToJson(prismd::BuildAuditActorSummary(ledger_b));
  const std::string act_c =
      prismd::AuditActorSummaryToJson(prismd::BuildAuditActorSummary(ledger_c));

  Require(act_a1 == act_a2,
          "repeated AuditActorSummary builds must be byte-for-byte identical");
  Require(act_a1 == act_b,
          "reversed ledger append order must yield identical AuditActorSummary JSON");
  Require(act_a1 == act_c,
          "rotated ledger append order must yield identical AuditActorSummary JSON");
}

}  // namespace

int main() {
  TestEmptyStoresAndLedgers();
  TestPopulatedProfilesAndCatalogDedup();
  TestPopulatedActorsAndParserEdgeCases();
  TestJsonEscapingAndNonFiniteSanitization();
  TestCoverageBoundsAcrossFleetAndLedgerSizes();
  TestDeterminismAcrossRunsAndPermutations();

  std::cout << R"({"suite":"prismd_anchor_cov_and_actors_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
