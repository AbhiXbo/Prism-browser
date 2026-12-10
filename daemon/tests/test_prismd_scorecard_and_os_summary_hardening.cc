// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Profile Scorecard Aggregator and
// Hardware Anchor OS Family Summary Aggregator

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <string_view>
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

bool NearlyEqual(double lhs, double rhs, double eps = 1e-9) {
  return std::fabs(lhs - rhs) <= eps;
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_sc_os_hardening_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

struct RelayGuard {
  prismd::ProxyRelayManager& relays;
  ~RelayGuard() { relays.StopAll(); }
};

bool HasNoRawControlChars(std::string_view json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return false;
    }
  }
  return true;
}

bool ContainsNoNonFiniteTokens(std::string_view json) {
  return json.find("nan") == std::string_view::npos &&
         json.find("NaN") == std::string_view::npos &&
         json.find("inf") == std::string_view::npos &&
         json.find("Inf") == std::string_view::npos;
}

bool EqualScorecardEntries(const prismd::ScorecardEntry& lhs,
                           const prismd::ScorecardEntry& rhs) {
  return lhs.profile_id == rhs.profile_id && lhs.name == rhs.name &&
         lhs.score == rhs.score && lhs.grade == rhs.grade;
}

bool EqualFleetScorecards(const prismd::FleetScorecard& lhs,
                          const prismd::FleetScorecard& rhs) {
  if (lhs.total_active_profiles != rhs.total_active_profiles ||
      !NearlyEqual(lhs.average_score, rhs.average_score) ||
      lhs.grade_distribution != rhs.grade_distribution ||
      lhs.top_profiles.size() != rhs.top_profiles.size() ||
      lhs.needs_attention.size() != rhs.needs_attention.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.top_profiles.size(); ++i) {
    if (!EqualScorecardEntries(lhs.top_profiles[i], rhs.top_profiles[i])) {
      return false;
    }
  }
  for (std::size_t i = 0; i < lhs.needs_attention.size(); ++i) {
    if (!EqualScorecardEntries(lhs.needs_attention[i],
                               rhs.needs_attention[i])) {
      return false;
    }
  }
  return true;
}

bool EqualAnchorOsSummaries(const prismd::AnchorOsSummary& lhs,
                            const prismd::AnchorOsSummary& rhs) {
  if (lhs.total_anchors != rhs.total_anchors ||
      lhs.os_families.size() != rhs.os_families.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.os_families.size(); ++i) {
    const prismd::AnchorOsBucket& a = lhs.os_families[i];
    const prismd::AnchorOsBucket& b = rhs.os_families[i];
    if (a.os_family != b.os_family || a.anchor_count != b.anchor_count ||
        !NearlyEqual(a.share_pct, b.share_pct) ||
        a.distinct_gpu_renderers != b.distinct_gpu_renderers ||
        a.sample_anchor_id != b.sample_anchor_id) {
      return false;
    }
  }
  return true;
}

std::filesystem::path CreateDummyEngineBinary(const std::filesystem::path& dir,
                                              const std::string& filename) {
  const std::filesystem::path bin_path = dir / filename;
  std::ofstream out(bin_path, std::ios::out | std::ios::binary);
  Require(out.is_open(), "should create dummy engine binary");
  out << "prism-dummy-engine-binary";
  return bin_path;
}

void StartRelayForProfile(prismd::ProxyRelayManager& relays,
                          const std::string& profile_id,
                          std::uint16_t port) {
  prismd::ProxyRelayConfig cfg{};
  cfg.profile_id = profile_id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = port;
  Require(relays.StartRelay(cfg).has_value(),
          "starting local test proxy relay should succeed");
}

void TestEmptyAndAllDeletedStores() {
  ScopedTempDir temp_dir("empty_and_deleted");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  RelayGuard guard{relays};
  const std::vector<prismd::AnchorSummary> empty_anchors;

  // 1. Truly empty stores.
  const prismd::FleetScorecard empty_card =
      prismd::BuildFleetScorecard(store, snapshots, relays, empty_anchors);
  Require(empty_card.total_active_profiles == 0,
          "empty store total_active_profiles should be 0");
  Require(std::isfinite(empty_card.average_score) &&
              NearlyEqual(empty_card.average_score, 100.0),
          "empty store average_score should be finite 100.0");
  Require(empty_card.grade_distribution.size() == 5,
          "empty store should initialize all 5 grade buckets");
  for (const char* grade : {"A", "B", "C", "D", "F"}) {
    Require(empty_card.grade_distribution.at(grade) == 0,
            "empty store grade bucket count should be 0");
  }
  Require(empty_card.top_profiles.empty(),
          "empty store top_profiles should be empty");
  Require(empty_card.needs_attention.empty(),
          "empty store needs_attention should be empty");

  const std::string expected_empty_card_json =
      R"({"total_active_profiles":0,"average_score":100.00,"grade_distribution":{"A":0,"B":0,"C":0,"D":0,"F":0},"top_profiles":[],"needs_attention":[]})";
  Require(prismd::FleetScorecardToJson(empty_card) == expected_empty_card_json,
          "empty FleetScorecardToJson should match canonical JSON");

  // 2. Populated then all profiles deleted (even with lingering relays and
  // snapshots).
  const std::vector<prismd::AnchorSummary> some_anchors = {
      {"anc-win-01", "windows", "NVIDIA RTX 4090", "America/New_York"},
      {"anc-lin-01", "linux", "Mesa Intel Arc", "UTC"},
  };
  const prismd::ProfileRecord p1 =
      store.CreateProfile("TempOne", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("TempTwo", "anc-missing", "gecko");
  Require(snapshots.CreateSnapshot(p1, "snap-temp").has_value(),
          "snapshot for TempOne should succeed");
  StartRelayForProfile(relays, p1.id, 18201);
  Require(store.DeleteProfile(p1.id), "deleting p1 should succeed");
  Require(store.DeleteProfile(p2.id), "deleting p2 should succeed");

  const prismd::FleetScorecard deleted_card =
      prismd::BuildFleetScorecard(store, snapshots, relays, some_anchors);
  Require(EqualFleetScorecards(deleted_card, empty_card),
          "all-deleted store should produce identical FleetScorecard to empty");
  Require(prismd::FleetScorecardToJson(deleted_card) ==
              expected_empty_card_json,
          "all-deleted store JSON should match empty canonical JSON");

  // 3. Empty anchor OS summary.
  const prismd::AnchorOsSummary empty_os =
      prismd::BuildAnchorOsSummary(empty_anchors);
  Require(empty_os.total_anchors == 0, "empty OS summary total_anchors == 0");
  Require(empty_os.os_families.empty(), "empty OS summary os_families empty");
  Require(prismd::AnchorOsSummaryToJson(empty_os) ==
              R"({"total_anchors":0,"os_families":[]})",
          "empty AnchorOsSummaryToJson should match canonical JSON");
}

void TestPopulatedMultiOsScorecardAndSummary() {
  ScopedTempDir temp_dir("populated_multi_os");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  RelayGuard guard{relays};

  // Register only chromium; gecko remains unregistered (-20 penalty).
  const auto chromium_bin =
      CreateDummyEngineBinary(temp_dir.path, "chromium_bin");
  Require(store.RegisterEngine("chromium", "159.0.0", chromium_bin.string()),
          "registering chromium engine should succeed");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-02", "windows", "NVIDIA RTX 4080", "America/New_York"},
      {"anc-mac-03", "macos", "Apple M3 Max", "America/Los_Angeles"},
      {"anc-lin-02", "linux", "Mesa AMD RADV", "Europe/Berlin"},
      {"anc-and-02", "android", "Qualcomm Adreno 750", "Asia/Tokyo"},
      {"anc-ios-01", "ios", "Apple A18 Pro GPU", "America/Chicago"},
      {"anc-win-01", "windows", "NVIDIA RTX 4080", "America/Denver"},
      {"anc-win-03", "windows", "AMD Radeon RX 7900 XTX", "Europe/London"},
      {"anc-mac-01", "macos", "Apple M2 Pro", "UTC"},
      {"anc-and-01", "android", "", "Asia/Kolkata"},
      {"", "linux", "Mesa Intel Iris Xe", "Europe/Paris"},
  };

  // Build 10 active profiles + 1 deleted profile spanning all 5 OS families and
  // all grades, including 6 profiles with score < 70 to verify needs_attention
  // is NOT capped at 5 while top_profiles IS capped at 5.
  // p1: valid(win), relay, snap, chromium(reg) => 100 (A)
  const auto p1 = store.CreateProfile("WinPerfect", "anc-win-01", "chromium");
  // p2: valid(mac), relay, no snap(-15), chromium(reg) => 85 (B)
  const auto p2 = store.CreateProfile("MacNoSnap", "anc-mac-01", "chromium");
  // p3: valid(lin), relay, snap, gecko(unreg -20) => 80 (B)
  const auto p3 = store.CreateProfile("LinUnregEng", "anc-lin-02", "gecko");
  // p4: valid(and), no relay(-25), snap, chromium(reg) => 75 (C)
  const auto p4 = store.CreateProfile("AndNoRelay", "anc-and-01", "chromium");
  // p5: valid(ios), no relay(-25), no snap(-15), chromium(reg) => 60 (D)
  const auto p5 = store.CreateProfile("IosNeedsAttn1", "anc-ios-01", "chromium");
  // p6: valid(win), no relay(-25), snap, gecko(unreg -20) => 55 (F)
  const auto p6 = store.CreateProfile("WinNeedsAttn2", "anc-win-02", "gecko");
  // p7: invalid(-40), relay, snap, chromium(reg) => 60 (D)
  const auto p7 =
      store.CreateProfile("BadAnchorWithRelay", "anc-nope-1", "chromium");
  // p8: valid(mac), no relay(-25), no snap(-15), gecko(unreg -20) => 40 (F)
  const auto p8 = store.CreateProfile("MacNeedsAttn4", "anc-mac-03", "gecko");
  // p9: invalid(-40), no relay(-25), no snap(-15), chromium(reg) => 20 (F)
  const auto p9 =
      store.CreateProfile("BadAnchorLow", "anc-nope-2", "chromium");
  // p10: invalid(-40), no relay(-25), no snap(-15), gecko(unreg -20) => 0 (F)
  const auto p10 = store.CreateProfile("ZeroScore", "anc-nope-3", "gecko");
  // p_del: deleted, must be ignored.
  const auto p_del =
      store.CreateProfile("DeletedIgnored", "anc-win-03", "chromium");
  Require(store.DeleteProfile(p_del.id), "deleting p_del should succeed");

  for (const auto* rec : {&p1, &p3, &p4, &p6, &p7}) {
    Require(snapshots.CreateSnapshot(*rec, "snap-" + rec->name).has_value(),
            "creating snapshot should succeed");
  }
  StartRelayForProfile(relays, p1.id, 18211);
  StartRelayForProfile(relays, p2.id, 18212);
  StartRelayForProfile(relays, p3.id, 18213);
  StartRelayForProfile(relays, p7.id, 18214);

  const prismd::FleetScorecard card =
      prismd::BuildFleetScorecard(store, snapshots, relays, anchors);

  Require(card.total_active_profiles == 10,
          "total_active_profiles should be 10");
  const double expected_avg =
      (100.0 + 85.0 + 80.0 + 75.0 + 60.0 + 55.0 + 60.0 + 40.0 + 20.0 + 0.0) /
      10.0;  // 57.5
  Require(NearlyEqual(card.average_score, expected_avg),
          "average_score should be 57.5");
  Require(card.average_score >= 0.0 && card.average_score <= 100.0,
          "average_score must be within [0, 100]");

  Require(card.grade_distribution.at("A") == 1, "grade A count should be 1");
  Require(card.grade_distribution.at("B") == 2, "grade B count should be 2");
  Require(card.grade_distribution.at("C") == 1, "grade C count should be 1");
  Require(card.grade_distribution.at("D") == 2, "grade D count should be 2");
  Require(card.grade_distribution.at("F") == 4, "grade F count should be 4");

  std::size_t grade_sum = 0;
  for (const auto& [grade, count] : card.grade_distribution) {
    (void)grade;
    grade_sum += count;
  }
  Require(grade_sum == card.total_active_profiles,
          "grade_distribution sum must equal total_active_profiles");

  // top_profiles capped at 5, sorted score descending then profile_id asc.
  Require(card.top_profiles.size() == 5, "top_profiles must be capped at 5");
  Require(card.top_profiles[0].profile_id == p1.id &&
              card.top_profiles[0].score == 100 &&
              card.top_profiles[0].grade == "A",
          "top_profiles[0] should be p1 (100, A)");
  Require(card.top_profiles[1].profile_id == p2.id &&
              card.top_profiles[1].score == 85 &&
              card.top_profiles[1].grade == "B",
          "top_profiles[1] should be p2 (85, B)");
  Require(card.top_profiles[2].profile_id == p3.id &&
              card.top_profiles[2].score == 80 &&
              card.top_profiles[2].grade == "B",
          "top_profiles[2] should be p3 (80, B)");
  Require(card.top_profiles[3].profile_id == p4.id &&
              card.top_profiles[3].score == 75 &&
              card.top_profiles[3].grade == "C",
          "top_profiles[3] should be p4 (75, C)");
  const std::string min_60_id = std::min(p5.id, p7.id);
  const std::string max_60_id = std::max(p5.id, p7.id);
  Require(card.top_profiles[4].profile_id == min_60_id &&
              card.top_profiles[4].score == 60 &&
              card.top_profiles[4].grade == "D",
          "top_profiles[4] should break 60-score tie by profile_id ascending");

  // needs_attention has all 6 profiles with score < 70, sorted ascending.
  Require(card.needs_attention.size() == 6,
          "needs_attention should include all 6 profiles with score < 70");
  Require(card.needs_attention[0].profile_id == p10.id &&
              card.needs_attention[0].score == 0,
          "needs_attention[0] should be p10 (0)");
  Require(card.needs_attention[1].profile_id == p9.id &&
              card.needs_attention[1].score == 20,
          "needs_attention[1] should be p9 (20)");
  Require(card.needs_attention[2].profile_id == p8.id &&
              card.needs_attention[2].score == 40,
          "needs_attention[2] should be p8 (40)");
  Require(card.needs_attention[3].profile_id == p6.id &&
              card.needs_attention[3].score == 55,
          "needs_attention[3] should be p6 (55)");
  Require(card.needs_attention[4].profile_id == min_60_id &&
              card.needs_attention[4].score == 60,
          "needs_attention[4] should be smaller 60-score profile_id");
  Require(card.needs_attention[5].profile_id == max_60_id &&
              card.needs_attention[5].score == 60,
          "needs_attention[5] should be larger 60-score profile_id");

  for (const auto& entry : card.top_profiles) {
    Require(entry.score >= 0 && entry.score <= 100,
            "top_profiles score must be in [0, 100]");
  }
  for (const auto& entry : card.needs_attention) {
    Require(entry.score >= 0 && entry.score < 70,
            "needs_attention score must be in [0, 69]");
  }

  // Verify AnchorOsSummary across all 5 OS families.
  const prismd::AnchorOsSummary os_summary =
      prismd::BuildAnchorOsSummary(anchors);
  Require(os_summary.total_anchors == 10, "total_anchors should be 10");
  Require(os_summary.os_families.size() == 5,
          "os_families should have 5 distinct OS families");

  // Alphabetical order: android, ios, linux, macos, windows.
  Require(os_summary.os_families[0].os_family == "android" &&
              os_summary.os_families[0].anchor_count == 2 &&
              NearlyEqual(os_summary.os_families[0].share_pct, 20.0) &&
              os_summary.os_families[0].distinct_gpu_renderers == 1 &&
              os_summary.os_families[0].sample_anchor_id == "anc-and-01",
          "android bucket mismatch");
  Require(os_summary.os_families[1].os_family == "ios" &&
              os_summary.os_families[1].anchor_count == 1 &&
              NearlyEqual(os_summary.os_families[1].share_pct, 10.0) &&
              os_summary.os_families[1].distinct_gpu_renderers == 1 &&
              os_summary.os_families[1].sample_anchor_id == "anc-ios-01",
          "ios bucket mismatch");
  Require(os_summary.os_families[2].os_family == "linux" &&
              os_summary.os_families[2].anchor_count == 2 &&
              NearlyEqual(os_summary.os_families[2].share_pct, 20.0) &&
              os_summary.os_families[2].distinct_gpu_renderers == 2 &&
              os_summary.os_families[2].sample_anchor_id == "anc-lin-02",
          "linux bucket mismatch");
  Require(os_summary.os_families[3].os_family == "macos" &&
              os_summary.os_families[3].anchor_count == 2 &&
              NearlyEqual(os_summary.os_families[3].share_pct, 20.0) &&
              os_summary.os_families[3].distinct_gpu_renderers == 2 &&
              os_summary.os_families[3].sample_anchor_id == "anc-mac-01",
          "macos bucket mismatch");
  Require(os_summary.os_families[4].os_family == "windows" &&
              os_summary.os_families[4].anchor_count == 3 &&
              NearlyEqual(os_summary.os_families[4].share_pct, 30.0) &&
              os_summary.os_families[4].distinct_gpu_renderers == 2 &&
              os_summary.os_families[4].sample_anchor_id == "anc-win-01",
          "windows bucket mismatch");
}

void TestJsonEscapingFullControlRangeAndUtf8() {
  // Build a string containing every control byte 0x00..0x1f plus quote,
  // backslash, and valid UTF-8 multibyte sequence.
  std::string all_controls;
  for (unsigned int b = 0x00U; b < 0x20U; ++b) {
    all_controls.push_back(static_cast<char>(b));
  }
  all_controls.append("\"\\UTF8-\xC3\xA9-\xE2\x9C\x93");

  const std::string expected_escaped =
      R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r)"
      R"(\u000e\u000f\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017)"
      R"(\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f\"\\UTF8-)"
      "\xC3\xA9-\xE2\x9C\x93";

  // 1. FleetScorecardToJson escaping across profile_id, name, grade, and
  // grade_distribution keys.
  prismd::FleetScorecard card{};
  card.total_active_profiles = 1;
  card.average_score = 42.5;
  card.grade_distribution = {
      {"A\"\\key\n", 1},
  };
  prismd::ScorecardEntry entry{};
  entry.profile_id = "pid\"\\\x01\t";
  entry.name = all_controls;
  entry.score = 42;
  entry.grade = "F\"\b";
  card.top_profiles = {entry};
  card.needs_attention = {entry};

  const std::string card_json = prismd::FleetScorecardToJson(card);
  Require(HasNoRawControlChars(card_json),
          "FleetScorecardToJson must not emit raw control characters");
  Require(ContainsNoNonFiniteTokens(card_json),
          "FleetScorecardToJson must not emit NaN/Inf tokens");
  const std::string expected_card_json =
      std::string(R"({"total_active_profiles":1,"average_score":42.50,)") +
      R"("grade_distribution":{"A\"\\key\n":1},)" +
      R"("top_profiles":[{"profile_id":"pid\"\\\u0001\t","name":")" +
      expected_escaped + R"(","score":42,"grade":"F\"\b"}],)" +
      R"("needs_attention":[{"profile_id":"pid\"\\\u0001\t","name":")" +
      expected_escaped + R"(","score":42,"grade":"F\"\b"}]})";
  Require(card_json == expected_card_json,
          "FleetScorecardToJson full control-char and UTF-8 escaping mismatch");

  // 2. AnchorOsSummaryToJson escaping across os_family and sample_anchor_id.
  prismd::AnchorOsSummary os_summary{};
  os_summary.total_anchors = 1;
  prismd::AnchorOsBucket bucket{};
  bucket.os_family = all_controls;
  bucket.anchor_count = 1;
  bucket.share_pct = 100.0;
  bucket.distinct_gpu_renderers = 1;
  bucket.sample_anchor_id = std::string("anc\"\\\x00\x1f\r\n", 9);
  os_summary.os_families = {bucket};

  const std::string os_json = prismd::AnchorOsSummaryToJson(os_summary);
  Require(HasNoRawControlChars(os_json),
          "AnchorOsSummaryToJson must not emit raw control characters");
  const std::string expected_os_json =
      std::string(R"({"total_anchors":1,"os_families":[{"os_family":")") +
      expected_escaped +
      R"(","anchor_count":1,"share_pct":100.00,"distinct_gpu_renderers":1,)" +
      R"("sample_anchor_id":"anc\"\\\u0000\u001f\r\n"}]})";
  Require(os_json == expected_os_json,
          "AnchorOsSummaryToJson full control-char and UTF-8 escaping mismatch");

  // 3. End-to-end ProfileStore -> BuildFleetScorecard -> FleetScorecardToJson
  // with tricky profile name.
  ScopedTempDir temp_dir("escaping_e2e");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-1", "linux", "Mesa", "UTC"},
  };
  const auto p =
      store.CreateProfile("Ops \"Quoted\" \\Team\tAlpha", "anc-1", "chromium");
  Require(!p.id.empty(), "profile with quotes/backslash/tab should be created");
  const prismd::FleetScorecard e2e_card =
      prismd::BuildFleetScorecard(store, snapshots, relays, anchors);
  const std::string e2e_json = prismd::FleetScorecardToJson(e2e_card);
  Require(HasNoRawControlChars(e2e_json),
          "end-to-end scorecard JSON must have no raw control chars");
  Require(e2e_json.find(R"("name":"Ops \"Quoted\" \\Team\tAlpha")") !=
              std::string::npos,
          "end-to-end scorecard JSON must properly escape profile name");
}

void TestScoreAndPercentageBoundsAndNonFiniteSanitization() {
  // 1. Scorecard bounds on single-profile min (0) and max (100) extremes.
  {
    ScopedTempDir temp_dir("bounds_min");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
    prismd::ProxyRelayManager relays;
    const std::vector<prismd::AnchorSummary> anchors;

    const auto p_min =
        store.CreateProfile("AllPenalties", "missing-anchor", "gecko");
    Require(!p_min.id.empty(), "p_min should be created");
    const prismd::FleetScorecard card =
        prismd::BuildFleetScorecard(store, snapshots, relays, anchors);
    Require(card.total_active_profiles == 1, "single profile count == 1");
    Require(card.top_profiles.size() == 1 && card.top_profiles[0].score == 0 &&
                card.top_profiles[0].grade == "F",
            "minimum profile score should clamp at 0 (F)");
    Require(NearlyEqual(card.average_score, 0.0),
            "single 0-score profile average_score should be 0.0");
  }

  {
    ScopedTempDir temp_dir("bounds_max");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
    prismd::ProxyRelayManager relays;
    RelayGuard guard{relays};
    const auto bin = CreateDummyEngineBinary(temp_dir.path, "chromium_max");
    Require(store.RegisterEngine("chromium", "159.0.0", bin.string()),
            "registering chromium should succeed");
    const std::vector<prismd::AnchorSummary> anchors = {
        {"anc-max", "macos", "Apple M4", "UTC"},
    };
    const auto p_max =
        store.CreateProfile("PerfectMax", "anc-max", "chromium");
    Require(snapshots.CreateSnapshot(p_max, "snap-max").has_value(),
            "snapshot for p_max should succeed");
    StartRelayForProfile(relays, p_max.id, 18221);

    const prismd::FleetScorecard card =
        prismd::BuildFleetScorecard(store, snapshots, relays, anchors);
    Require(card.total_active_profiles == 1, "single max profile count == 1");
    Require(card.top_profiles.size() == 1 &&
                card.top_profiles[0].score == 100 &&
                card.top_profiles[0].grade == "A",
            "maximum profile score should be 100 (A)");
    Require(card.needs_attention.empty(),
            "perfect profile should not appear in needs_attention");
    Require(NearlyEqual(card.average_score, 100.0),
            "single 100-score profile average_score should be 100.0");
  }

  // 2. Non-finite average_score sanitization (+inf, -inf, NaN).
  for (const double bad_avg :
       {std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity()}) {
    prismd::FleetScorecard card{};
    card.total_active_profiles = 0;
    card.average_score = bad_avg;
    card.grade_distribution = {{"A", 0}, {"B", 0}, {"C", 0}, {"D", 0}, {"F", 0}};
    const std::string json = prismd::FleetScorecardToJson(card);
    Require(ContainsNoNonFiniteTokens(json),
            "FleetScorecardToJson must sanitize non-finite average_score");
    Require(json.find(R"("average_score":0.00)") != std::string::npos,
            "non-finite average_score must serialize as 0.00");
  }

  // 3. Anchor OS percentage bounds: single OS (100.0%), repeating fractions
  // (7 distinct OSes -> 1/7 each, sum == 100.0%), and empty os_family/anchor_id
  // edge cases.
  {
    const std::vector<prismd::AnchorSummary> single_os = {
        {"anc-1", "linux", "Mesa", "UTC"},
        {"anc-2", "linux", "Mesa", "UTC"},
        {"anc-3", "linux", "NVIDIA", "UTC"},
    };
    const prismd::AnchorOsSummary summary =
        prismd::BuildAnchorOsSummary(single_os);
    Require(summary.total_anchors == 3 && summary.os_families.size() == 1,
            "single OS should yield 1 bucket");
    Require(NearlyEqual(summary.os_families[0].share_pct, 100.0),
            "single OS share_pct should be 100.0");
  }

  {
    const std::vector<prismd::AnchorSummary> seven_oses = {
        {"", "", "", "UTC"},
        {"anc-a", "android", "Adreno", "UTC"},
        {"anc-b", "bsd", "Mesa", "UTC"},
        {"anc-c", "chromeos", "Mesa", "UTC"},
        {"anc-d", "ios", "Apple GPU", "UTC"},
        {"anc-e", "linux", "Mesa", "UTC"},
        {"anc-f", "windows", "NVIDIA", "UTC"},
    };
    const prismd::AnchorOsSummary summary =
        prismd::BuildAnchorOsSummary(seven_oses);
    Require(summary.total_anchors == 7, "seven_oses total_anchors == 7");
    Require(summary.os_families.size() == 7, "seven_oses has 7 buckets");
    double share_sum = 0.0;
    std::size_t count_sum = 0;
    for (const auto& b : summary.os_families) {
      Require(std::isfinite(b.share_pct) && b.share_pct >= 0.0 &&
                  b.share_pct <= 100.0,
              "each OS bucket share_pct must be finite and within [0, 100]");
      share_sum += b.share_pct;
      count_sum += b.anchor_count;
    }
    Require(count_sum == summary.total_anchors,
            "bucket anchor_count sum must equal total_anchors");
    Require(NearlyEqual(share_sum, 100.0, 1e-9),
            "sum of share_pct across all buckets must equal 100.0");
    // Empty os_family sorts first, with empty sample_anchor_id and 0 GPUs.
    Require(summary.os_families[0].os_family.empty() &&
                summary.os_families[0].distinct_gpu_renderers == 0 &&
                summary.os_families[0].sample_anchor_id.empty(),
            "empty os_family bucket should handle empty gpu and anchor_id");
  }

  // 4. Non-finite share_pct sanitization (+inf, -inf, NaN).
  {
    prismd::AnchorOsSummary custom{};
    custom.total_anchors = 3;
    custom.os_families = {
        {"linux", 1, std::numeric_limits<double>::quiet_NaN(), 1, "a1"},
        {"macos", 1, std::numeric_limits<double>::infinity(), 1, "a2"},
        {"windows", 1, -std::numeric_limits<double>::infinity(), 1, "a3"},
    };
    const std::string json = prismd::AnchorOsSummaryToJson(custom);
    Require(ContainsNoNonFiniteTokens(json),
            "AnchorOsSummaryToJson must sanitize non-finite share_pct");
    Require(
        json ==
            R"({"total_anchors":3,"os_families":[{"os_family":"linux","anchor_count":1,"share_pct":0.00,"distinct_gpu_renderers":1,"sample_anchor_id":"a1"},{"os_family":"macos","anchor_count":1,"share_pct":0.00,"distinct_gpu_renderers":1,"sample_anchor_id":"a2"},{"os_family":"windows","anchor_count":1,"share_pct":0.00,"distinct_gpu_renderers":1,"sample_anchor_id":"a3"}]})",
        "all non-finite share_pct values must serialize as 0.00");
  }
}

void TestDeterminismAndOrderInvariance() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  RelayGuard guard{relays};

  const auto bin = CreateDummyEngineBinary(temp_dir.path, "chromium_det");
  Require(store.RegisterEngine("chromium", "159.0.0", bin.string()),
          "registering chromium should succeed");

  std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-10", "windows", "NVIDIA RTX 4090", "America/New_York"},
      {"anc-win-02", "windows", "AMD Radeon RX 7800", "America/Chicago"},
      {"anc-win-01", "windows", "NVIDIA RTX 4090", "America/Denver"},
      {"anc-mac-05", "macos", "Apple M3", "America/Los_Angeles"},
      {"anc-mac-01", "macos", "Apple M2", "UTC"},
      {"anc-lin-09", "linux", "Mesa Intel", "Europe/Berlin"},
      {"anc-lin-03", "linux", "Mesa AMD", "Europe/Paris"},
      {"anc-and-04", "android", "Adreno 740", "Asia/Tokyo"},
      {"anc-and-01", "android", "Mali-G720", "Asia/Seoul"},
      {"anc-ios-02", "ios", "Apple A17 Pro", "Australia/Sydney"},
  };

  // Create 8 profiles with identical scores (all valid anchor, no relay, no
  // snapshot, registered chromium => score 60, grade D) to stress tie-breaking
  // determinism across top_profiles (5 of 8) and needs_attention (8 of 8).
  std::vector<std::string> ids;
  for (int i = 0; i < 8; ++i) {
    const std::string& anchor_id = anchors[static_cast<std::size_t>(i)].anchor_id;
    const auto rec = store.CreateProfile("TieProfile_" + std::to_string(i),
                                         anchor_id, "chromium");
    Require(!rec.id.empty(), "tie profile should be created");
    ids.push_back(rec.id);
  }
  std::sort(ids.begin(), ids.end());

  const prismd::FleetScorecard baseline_card =
      prismd::BuildFleetScorecard(store, snapshots, relays, anchors);
  const std::string baseline_card_json =
      prismd::FleetScorecardToJson(baseline_card);
  const prismd::AnchorOsSummary baseline_os =
      prismd::BuildAnchorOsSummary(anchors);
  const std::string baseline_os_json =
      prismd::AnchorOsSummaryToJson(baseline_os);

  // Verify strict ascending profile_id tie-break order.
  Require(baseline_card.top_profiles.size() == 5,
          "tie stress top_profiles should have 5 entries");
  Require(baseline_card.needs_attention.size() == 8,
          "tie stress needs_attention should have all 8 entries");
  for (std::size_t i = 0; i < 5; ++i) {
    Require(baseline_card.top_profiles[i].profile_id == ids[i],
            "top_profiles tie-break must pick 5 smallest profile_ids in order");
  }
  for (std::size_t i = 0; i < 8; ++i) {
    Require(baseline_card.needs_attention[i].profile_id == ids[i],
            "needs_attention tie-break must order all 8 profile_ids ascending");
  }

  // Repeated runs with deterministically shuffled anchor permutations must
  // yield identical structs and byte-for-byte identical JSON.
  std::mt19937 rng(20261209U);
  for (int iter = 0; iter < 12; ++iter) {
    std::shuffle(anchors.begin(), anchors.end(), rng);

    const prismd::FleetScorecard card =
        prismd::BuildFleetScorecard(store, snapshots, relays, anchors);
    const std::string card_json = prismd::FleetScorecardToJson(card);
    Require(EqualFleetScorecards(card, baseline_card),
            "BuildFleetScorecard must be invariant to anchor permutation");
    Require(card_json == baseline_card_json,
            "FleetScorecardToJson must be byte-for-byte deterministic");

    const prismd::AnchorOsSummary os_summary =
        prismd::BuildAnchorOsSummary(anchors);
    const std::string os_json = prismd::AnchorOsSummaryToJson(os_summary);
    Require(EqualAnchorOsSummaries(os_summary, baseline_os),
            "BuildAnchorOsSummary must be invariant to anchor permutation");
    Require(os_json == baseline_os_json,
            "AnchorOsSummaryToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestEmptyAndAllDeletedStores();
  TestPopulatedMultiOsScorecardAndSummary();
  TestJsonEscapingFullControlRangeAndUtf8();
  TestScoreAndPercentageBoundsAndNonFiniteSanitization();
  TestDeterminismAndOrderInvariance();

  std::cout << R"({"suite":"prismd_scorecard_and_os_summary_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
