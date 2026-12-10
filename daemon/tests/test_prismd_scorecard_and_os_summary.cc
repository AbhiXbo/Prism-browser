// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Profile Scorecard Aggregator and Hardware
// Anchor OS Family Summary Aggregator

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
#include "anchor_os_summary.h"
#include "profile_scorecard.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"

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
           ("prismd_sc_os_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestProfileScorecardEmptyStore() {
  ScopedTempDir temp_dir("scorecard_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  const std::vector<prismd::AnchorSummary> anchors;

  const prismd::FleetScorecard card =
      prismd::BuildFleetScorecard(store, snapshots, relays, anchors);

  Require(card.total_active_profiles == 0,
          "empty store total_active_profiles should be 0");
  Require(std::fabs(card.average_score - 100.0) < 1e-9,
          "empty store average_score should be 100.0");
  Require(card.grade_distribution.size() == 5,
          "empty store grade_distribution should have 5 buckets");
  Require(card.grade_distribution.at("A") == 0 &&
              card.grade_distribution.at("B") == 0 &&
              card.grade_distribution.at("C") == 0 &&
              card.grade_distribution.at("D") == 0 &&
              card.grade_distribution.at("F") == 0,
          "empty store grade_distribution counts should all be 0");
  Require(card.top_profiles.empty(), "empty store top_profiles should be empty");
  Require(card.needs_attention.empty(),
          "empty store needs_attention should be empty");

  const std::string expected_json =
      R"({"total_active_profiles":0,"average_score":100.00,"grade_distribution":{"A":0,"B":0,"C":0,"D":0,"F":0},"top_profiles":[],"needs_attention":[]})";
  Require(prismd::FleetScorecardToJson(card) == expected_json,
          "empty FleetScorecardToJson should match canonical JSON");
}

void TestProfileScorecardPopulatedStoreValidAndInvalidAnchors() {
  ScopedTempDir temp_dir("scorecard_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const std::filesystem::path fake_chromium = temp_dir.path / "chromium_bin";
  {
    std::ofstream bin_out(fake_chromium, std::ios::out | std::ios::binary);
    Require(bin_out.is_open(), "should create dummy chromium binary");
    bin_out << "prism-chromium-test-binary";
  }
  Require(store.RegisterEngine("chromium", "159.0.0", fake_chromium.string()),
          "registering chromium engine should succeed");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"anc-mac-01", "macos", "Apple M3", "America/Los_Angeles"},
      {"anc-lin-01", "linux", "Mesa Intel", "UTC"},
  };

  // Grade A (100): valid anchor, active relay, snapshot, registered engine.
  const prismd::ProfileRecord p_a =
      store.CreateProfile("AlphaFull", "anc-win-01", "chromium");
  // Grade B (85): valid anchor, active relay, no snapshot (-15), registered.
  const prismd::ProfileRecord p_b =
      store.CreateProfile("BetaNoSnap", "anc-mac-01", "chromium");
  // Grade C (75): valid anchor, no relay (-25), snapshot, registered.
  const prismd::ProfileRecord p_c =
      store.CreateProfile("GammaNoRelay", "anc-lin-01", "chromium");
  // Grade D (60): valid anchor, no relay (-25), no snapshot (-15), registered.
  const prismd::ProfileRecord p_d =
      store.CreateProfile("DeltaAttention", "anc-win-01", "chromium");
  // Grade F (20): invalid anchor (-40), no relay (-25), no snapshot (-15),
  // registered.
  const prismd::ProfileRecord p_f1 =
      store.CreateProfile("EpsilonBadAnchor", "anc-missing-99", "chromium");
  // Grade F (0): invalid anchor (-40), no relay (-25), no snapshot (-15),
  // unregistered gecko (-20).
  const prismd::ProfileRecord p_f2 =
      store.CreateProfile("ZetaAllMissing", "anc-missing-00", "gecko");
  // Deleted profile: must be excluded from all counts and lists.
  const prismd::ProfileRecord p_del =
      store.CreateProfile("DeletedProfile", "anc-deleted", "gecko");

  Require(!p_a.id.empty() && !p_b.id.empty() && !p_c.id.empty() &&
              !p_d.id.empty() && !p_f1.id.empty() && !p_f2.id.empty() &&
              !p_del.id.empty(),
          "all created profiles should have non-empty ids");
  Require(store.DeleteProfile(p_del.id),
          "deleting p_del should succeed");

  Require(snapshots.CreateSnapshot(p_a, "snap-a").has_value(),
          "snapshot for p_a should succeed");
  Require(snapshots.CreateSnapshot(p_c, "snap-c").has_value(),
          "snapshot for p_c should succeed");

  prismd::ProxyRelayConfig relay_a{};
  relay_a.profile_id = p_a.id;
  relay_a.upstream_scheme = "http";
  relay_a.upstream_host = "127.0.0.1";
  relay_a.upstream_port = 18101;
  Require(relays.StartRelay(relay_a).has_value(),
          "starting relay for p_a should succeed");

  prismd::ProxyRelayConfig relay_b{};
  relay_b.profile_id = p_b.id;
  relay_b.upstream_scheme = "http";
  relay_b.upstream_host = "127.0.0.1";
  relay_b.upstream_port = 18102;
  Require(relays.StartRelay(relay_b).has_value(),
          "starting relay for p_b should succeed");

  const prismd::FleetScorecard card =
      prismd::BuildFleetScorecard(store, snapshots, relays, anchors);
  relays.StopAll();

  Require(card.total_active_profiles == 6,
          "total_active_profiles should be 6 (excluding deleted profile)");
  const double expected_avg = (100.0 + 85.0 + 75.0 + 60.0 + 20.0 + 0.0) / 6.0;
  Require(std::fabs(card.average_score - expected_avg) < 1e-9,
          "average_score should equal 340.0 / 6.0");

  Require(card.grade_distribution.at("A") == 1, "grade A count should be 1");
  Require(card.grade_distribution.at("B") == 1, "grade B count should be 1");
  Require(card.grade_distribution.at("C") == 1, "grade C count should be 1");
  Require(card.grade_distribution.at("D") == 1, "grade D count should be 1");
  Require(card.grade_distribution.at("F") == 2, "grade F count should be 2");

  // top_profiles is capped at 5, sorted by score descending.
  Require(card.top_profiles.size() == 5,
          "top_profiles should be capped at 5 entries");
  Require(card.top_profiles[0].profile_id == p_a.id &&
              card.top_profiles[0].score == 100 &&
              card.top_profiles[0].grade == "A",
          "top_profiles[0] should be p_a (100, A)");
  Require(card.top_profiles[1].profile_id == p_b.id &&
              card.top_profiles[1].score == 85 &&
              card.top_profiles[1].grade == "B",
          "top_profiles[1] should be p_b (85, B)");
  Require(card.top_profiles[2].profile_id == p_c.id &&
              card.top_profiles[2].score == 75 &&
              card.top_profiles[2].grade == "C",
          "top_profiles[2] should be p_c (75, C)");
  Require(card.top_profiles[3].profile_id == p_d.id &&
              card.top_profiles[3].score == 60 &&
              card.top_profiles[3].grade == "D",
          "top_profiles[3] should be p_d (60, D)");
  Require(card.top_profiles[4].profile_id == p_f1.id &&
              card.top_profiles[4].score == 20 &&
              card.top_profiles[4].grade == "F",
          "top_profiles[4] should be p_f1 (20, F)");

  // needs_attention includes all active profiles with score < 70, sorted
  // ascending by score.
  Require(card.needs_attention.size() == 3,
          "needs_attention should contain 3 profiles with score < 70");
  Require(card.needs_attention[0].profile_id == p_f2.id &&
              card.needs_attention[0].score == 0 &&
              card.needs_attention[0].grade == "F",
          "needs_attention[0] should be p_f2 (0, F)");
  Require(card.needs_attention[1].profile_id == p_f1.id &&
              card.needs_attention[1].score == 20 &&
              card.needs_attention[1].grade == "F",
          "needs_attention[1] should be p_f1 (20, F)");
  Require(card.needs_attention[2].profile_id == p_d.id &&
              card.needs_attention[2].score == 60 &&
              card.needs_attention[2].grade == "D",
          "needs_attention[2] should be p_d (60, D)");

  const std::string expected_json =
      R"({"total_active_profiles":6,"average_score":56.67,"grade_distribution":{"A":1,"B":1,"C":1,"D":1,"F":2},"top_profiles":[)"
      R"({"profile_id":")" + p_a.id + R"(","name":"AlphaFull","score":100,"grade":"A"},)"
      R"({"profile_id":")" + p_b.id + R"(","name":"BetaNoSnap","score":85,"grade":"B"},)"
      R"({"profile_id":")" + p_c.id + R"(","name":"GammaNoRelay","score":75,"grade":"C"},)"
      R"({"profile_id":")" + p_d.id + R"(","name":"DeltaAttention","score":60,"grade":"D"},)"
      R"({"profile_id":")" + p_f1.id + R"(","name":"EpsilonBadAnchor","score":20,"grade":"F"})"
      R"(],"needs_attention":[)"
      R"({"profile_id":")" + p_f2.id + R"(","name":"ZetaAllMissing","score":0,"grade":"F"},)"
      R"({"profile_id":")" + p_f1.id + R"(","name":"EpsilonBadAnchor","score":20,"grade":"F"},)"
      R"({"profile_id":")" + p_d.id + R"(","name":"DeltaAttention","score":60,"grade":"D"})"
      R"(]})";
  Require(prismd::FleetScorecardToJson(card) == expected_json,
          "populated FleetScorecardToJson should match canonical JSON");
}

void TestProfileScorecardTieBreakingAndJsonEscaping() {
  ScopedTempDir temp_dir("scorecard_tie");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "NVIDIA RTX 4070", "America/New_York"},
  };

  // Both profiles have identical score: valid anchor, no relay (-25), no
  // snapshot (-15), unregistered engine (-20) => score 40 (F).
  const prismd::ProfileRecord p1 =
      store.CreateProfile("TieOne", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("TieTwo", "anc-win-01", "chromium");

  const prismd::FleetScorecard card =
      prismd::BuildFleetScorecard(store, snapshots, relays, anchors);

  Require(card.top_profiles.size() == 2,
          "tie-breaking top_profiles should have 2 entries");
  Require(card.needs_attention.size() == 2,
          "tie-breaking needs_attention should have 2 entries");
  const std::string first_id = std::min(p1.id, p2.id);
  const std::string second_id = std::max(p1.id, p2.id);
  Require(card.top_profiles[0].profile_id == first_id &&
              card.top_profiles[1].profile_id == second_id,
          "top_profiles ties must break by profile_id ascending");
  Require(card.needs_attention[0].profile_id == first_id &&
              card.needs_attention[1].profile_id == second_id,
          "needs_attention ties must break by profile_id ascending");

  prismd::FleetScorecard custom{};
  custom.total_active_profiles = 1;
  custom.average_score = std::numeric_limits<double>::quiet_NaN();
  custom.grade_distribution = {{"A", 0}, {"B", 0}, {"C", 0}, {"D", 0}, {"F", 1}};

  std::string tricky_name = "Prof\"\\Name\b\f\n\r\t";
  tricky_name.push_back('\x07');
  prismd::ScorecardEntry entry{"id\"1", tricky_name, 20, "F"};
  custom.top_profiles = {entry};
  custom.needs_attention = {entry};

  const std::string expected_json =
      R"({"total_active_profiles":1,"average_score":0.00,"grade_distribution":{"A":0,"B":0,"C":0,"D":0,"F":1},"top_profiles":[{"profile_id":"id\"1","name":"Prof\"\\Name\b\f\n\r\t\u0007","score":20,"grade":"F"}],"needs_attention":[{"profile_id":"id\"1","name":"Prof\"\\Name\b\f\n\r\t\u0007","score":20,"grade":"F"}]})";
  Require(prismd::FleetScorecardToJson(custom) == expected_json,
          "FleetScorecardToJson must escape special chars and clamp non-finite "
          "average_score to 0.00");
}

void TestAnchorOsSummaryEmpty() {
  const std::vector<prismd::AnchorSummary> anchors;
  const prismd::AnchorOsSummary summary =
      prismd::BuildAnchorOsSummary(anchors);

  Require(summary.total_anchors == 0, "empty total_anchors should be 0");
  Require(summary.os_families.empty(), "empty os_families should be empty");

  const std::string expected_json = R"({"total_anchors":0,"os_families":[]})";
  Require(prismd::AnchorOsSummaryToJson(summary) == expected_json,
          "empty AnchorOsSummaryToJson should match canonical JSON");
}

void TestAnchorOsSummaryMultiOs() {
  // Deliberately unsorted input order with duplicate GPUs, empty GPU, and
  // unsorted/empty anchor IDs to verify alphabetical OS sorting, exact
  // share_pct, distinct_gpu_renderers, and lexicographically smallest
  // non-empty sample_anchor_id.
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-03", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"anc-mac-02", "macos", "Apple M3", "America/Los_Angeles"},
      {"anc-lin-05", "linux", "Mesa Intel UHD", "UTC"},
      {"anc-win-01", "windows", "NVIDIA RTX 4070", "America/Chicago"},
      {"", "windows", "AMD Radeon RX 7900", "America/Denver"},
      {"anc-win-04", "windows", "", "Europe/London"},
      {"anc-mac-01", "macos", "Apple M2", "America/New_York"},
      {"anc-lin-02", "linux", "Mesa Intel UHD", "Europe/Berlin"},
  };

  const prismd::AnchorOsSummary summary =
      prismd::BuildAnchorOsSummary(anchors);

  Require(summary.total_anchors == 8, "total_anchors should be 8");
  Require(summary.os_families.size() == 3,
          "os_families should contain 3 OS families");

  // Alphabetical order: linux, macos, windows.
  const auto& linux_b = summary.os_families[0];
  Require(linux_b.os_family == "linux", "os_families[0] should be linux");
  Require(linux_b.anchor_count == 2, "linux anchor_count should be 2");
  Require(std::fabs(linux_b.share_pct - 25.0) < 1e-9,
          "linux share_pct should be 25.0");
  Require(linux_b.distinct_gpu_renderers == 1,
          "linux distinct_gpu_renderers should deduplicate to 1");
  Require(linux_b.sample_anchor_id == "anc-lin-02",
          "linux sample_anchor_id should be lexicographically smallest");

  const auto& macos_b = summary.os_families[1];
  Require(macos_b.os_family == "macos", "os_families[1] should be macos");
  Require(macos_b.anchor_count == 2, "macos anchor_count should be 2");
  Require(std::fabs(macos_b.share_pct - 25.0) < 1e-9,
          "macos share_pct should be 25.0");
  Require(macos_b.distinct_gpu_renderers == 2,
          "macos distinct_gpu_renderers should be 2");
  Require(macos_b.sample_anchor_id == "anc-mac-01",
          "macos sample_anchor_id should be anc-mac-01");

  const auto& win_b = summary.os_families[2];
  Require(win_b.os_family == "windows", "os_families[2] should be windows");
  Require(win_b.anchor_count == 4, "windows anchor_count should be 4");
  Require(std::fabs(win_b.share_pct - 50.0) < 1e-9,
          "windows share_pct should be 50.0");
  Require(win_b.distinct_gpu_renderers == 2,
          "windows distinct_gpu_renderers should ignore empty and dedupe to 2");
  Require(win_b.sample_anchor_id == "anc-win-01",
          "windows sample_anchor_id should ignore empty and pick anc-win-01");

  const std::string expected_json =
      R"({"total_anchors":8,"os_families":[)"
      R"({"os_family":"linux","anchor_count":2,"share_pct":25.00,"distinct_gpu_renderers":1,"sample_anchor_id":"anc-lin-02"},)"
      R"({"os_family":"macos","anchor_count":2,"share_pct":25.00,"distinct_gpu_renderers":2,"sample_anchor_id":"anc-mac-01"},)"
      R"({"os_family":"windows","anchor_count":4,"share_pct":50.00,"distinct_gpu_renderers":2,"sample_anchor_id":"anc-win-01"})"
      R"(]})";
  Require(prismd::AnchorOsSummaryToJson(summary) == expected_json,
          "multi-OS AnchorOsSummaryToJson should match canonical JSON");
}

void TestAnchorOsSummaryToJsonEscapingAndNonFinite() {
  prismd::AnchorOsSummary custom{};
  custom.total_anchors = 2;

  std::string tricky_os = "os\"\\fam\b\f\n\r\t";
  tricky_os.push_back('\x07');
  prismd::AnchorOsBucket b1{};
  b1.os_family = tricky_os;
  b1.anchor_count = 1;
  b1.share_pct = std::numeric_limits<double>::quiet_NaN();
  b1.distinct_gpu_renderers = 1;
  b1.sample_anchor_id = "anc\"1\\a";

  prismd::AnchorOsBucket b2{};
  b2.os_family = "other";
  b2.anchor_count = 1;
  b2.share_pct = std::numeric_limits<double>::infinity();
  b2.distinct_gpu_renderers = 0;
  b2.sample_anchor_id = "";

  custom.os_families = {b1, b2};

  const std::string expected_json =
      R"({"total_anchors":2,"os_families":[)"
      R"({"os_family":"os\"\\fam\b\f\n\r\t\u0007","anchor_count":1,"share_pct":0.00,"distinct_gpu_renderers":1,"sample_anchor_id":"anc\"1\\a"},)"
      R"({"os_family":"other","anchor_count":1,"share_pct":0.00,"distinct_gpu_renderers":0,"sample_anchor_id":""})"
      R"(]})";
  Require(prismd::AnchorOsSummaryToJson(custom) == expected_json,
          "AnchorOsSummaryToJson must escape special chars and clamp "
          "non-finite share_pct to 0.00");
}

}  // namespace

int main() {
  TestProfileScorecardEmptyStore();
  TestProfileScorecardPopulatedStoreValidAndInvalidAnchors();
  TestProfileScorecardTieBreakingAndJsonEscaping();

  TestAnchorOsSummaryEmpty();
  TestAnchorOsSummaryMultiOs();
  TestAnchorOsSummaryToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_scorecard_and_os_summary","status":"PASS"})"
            << "\n";
  return 0;
}
