// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Launch Readiness Matrix
// Aggregator and Audit Ledger Timeline Statistics

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "audit_ledger.h"
#include "audit_timeline_stats.h"
#include "fleet_readiness_matrix.h"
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
           ("prismd_rm_tl_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void AssertReadinessInvariants(const prismd::FleetReadinessMatrix& matrix) {
  Require(matrix.ready_profiles + matrix.blocked_profiles ==
              matrix.total_active_profiles,
          "ready_profiles + blocked_profiles must equal total_active_profiles");
  Require(matrix.blocked_profile_ids.size() == matrix.blocked_profiles,
          "blocked_profile_ids size must equal blocked_profiles");
  Require(std::is_sorted(matrix.blocked_profile_ids.begin(),
                         matrix.blocked_profile_ids.end()),
          "blocked_profile_ids must be sorted lexicographically ascending");
  Require(std::isfinite(matrix.readiness_pct),
          "readiness_pct must always be finite");
  Require(matrix.readiness_pct >= 0.0 && matrix.readiness_pct <= 100.0,
          "readiness_pct must be bounded within [0.0, 100.0]");
}

void TestEmptyStoresAndAllDeletedProfiles() {
  ScopedTempDir temp_dir("empty_and_deleted");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  const std::vector<prismd::AnchorSummary> anchors;

  // 1. Completely empty profile store.
  const prismd::FleetReadinessMatrix empty_matrix =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors);
  AssertReadinessInvariants(empty_matrix);
  Require(empty_matrix.total_active_profiles == 0,
          "empty store total_active_profiles should be 0");
  Require(empty_matrix.ready_profiles == 0,
          "empty store ready_profiles should be 0");
  Require(empty_matrix.blocked_profiles == 0,
          "empty store blocked_profiles should be 0");
  Require(std::fabs(empty_matrix.readiness_pct - 100.0) < 1e-9,
          "empty store readiness_pct should default to 100.0");
  Require(empty_matrix.blocker_counts.empty(),
          "empty store blocker_counts should be empty");
  Require(empty_matrix.warning_counts.empty(),
          "empty store warning_counts should be empty");
  Require(empty_matrix.blocked_profile_ids.empty(),
          "empty store blocked_profile_ids should be empty");

  const std::string expected_empty_matrix_json =
      R"({"total_active_profiles":0,"ready_profiles":0,"blocked_profiles":0,"readiness_pct":100.00,"blocker_counts":{},"warning_counts":{},"blocked_profile_ids":[]})";
  Require(prismd::FleetReadinessMatrixToJson(empty_matrix) ==
              expected_empty_matrix_json,
          "empty FleetReadinessMatrixToJson must match canonical JSON");

  // 2. Store where every profile has been soft-deleted must also yield an
  // empty readiness matrix without leaking blockers or warnings.
  const prismd::ProfileRecord deleted_a =
      store.CreateProfile("DeletedA", "missing-anchor-a", "chromium");
  const prismd::ProfileRecord deleted_b =
      store.CreateProfile("DeletedB", "missing-anchor-b", "gecko");
  Require(!deleted_a.id.empty() && !deleted_b.id.empty(),
          "created profiles for soft-delete test should have valid ids");
  Require(store.DeleteProfile(deleted_a.id),
          "soft-deleting deleted_a should succeed");
  Require(store.DeleteProfile(deleted_b.id),
          "soft-deleting deleted_b should succeed");

  const prismd::FleetReadinessMatrix all_deleted_matrix =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors);
  AssertReadinessInvariants(all_deleted_matrix);
  Require(all_deleted_matrix.total_active_profiles == 0,
          "all-deleted store total_active_profiles should be 0");
  Require(all_deleted_matrix.blocker_counts.empty(),
          "all-deleted store must not accumulate blocker counts");
  Require(all_deleted_matrix.warning_counts.empty(),
          "all-deleted store must not accumulate warning counts");
  Require(prismd::FleetReadinessMatrixToJson(all_deleted_matrix) ==
              expected_empty_matrix_json,
          "all-deleted store JSON must match empty canonical JSON");

  // 3. Completely empty audit ledger.
  const prismd::AuditTimelineStats empty_stats =
      prismd::ComputeAuditTimelineStats(ledger);
  Require(empty_stats.total_entries == 0,
          "empty ledger total_entries should be 0");
  Require(empty_stats.chain_valid, "empty ledger chain_valid should be true");
  Require(empty_stats.distinct_days == 0,
          "empty ledger distinct_days should be 0");
  Require(empty_stats.distinct_event_types == 0,
          "empty ledger distinct_event_types should be 0");
  Require(empty_stats.most_frequent_event.empty(),
          "empty ledger most_frequent_event should be empty");
  Require(empty_stats.by_day.empty(), "empty ledger by_day should be empty");
  Require(empty_stats.by_event_type.empty(),
          "empty ledger by_event_type should be empty");

  const std::string expected_empty_stats_json =
      R"({"total_entries":0,"chain_valid":true,"distinct_days":0,"distinct_event_types":0,"most_frequent_event":"","by_day":{},"by_event_type":{}})";
  Require(prismd::AuditTimelineStatsToJson(empty_stats) ==
              expected_empty_stats_json,
          "empty AuditTimelineStatsToJson must match canonical JSON");
}

void TestPopulatedReadinessMatrixAndBoundedRatios() {
  ScopedTempDir temp_dir("populated_ratios");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const std::filesystem::path fake_chromium = temp_dir.path / "chromium_bin";
  {
    std::ofstream bin_out(fake_chromium, std::ios::out | std::ios::binary);
    Require(bin_out.is_open(), "should create dummy chromium binary");
    bin_out << "prism-chromium-hardening-binary";
  }
  Require(store.RegisterEngine("chromium", "159.0.0", fake_chromium.string()),
          "registering chromium engine should succeed");

  const std::vector<prismd::AnchorSummary> anchors_none;
  const std::vector<prismd::AnchorSummary> anchors_one = {
      {"anc-win-01", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
  };
  const std::vector<prismd::AnchorSummary> anchors_two = {
      {"anc-win-01", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/Los_Angeles"},
  };
  const std::vector<prismd::AnchorSummary> anchors_all = {
      {"anc-win-01", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"anc-lin-01", "linux", "AMD Radeon RX 7800 XT", "Europe/Berlin"},
  };

  const prismd::ProfileRecord p1 =
      store.CreateProfile("RatioAlpha", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("RatioBeta", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("RatioGamma", "anc-lin-01", "chromium");
  const prismd::ProfileRecord p_del =
      store.CreateProfile("RatioDeleted", "anc-deleted", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() &&
              !p_del.id.empty(),
          "created profiles should have valid ids");
  Require(store.DeleteProfile(p_del.id),
          "soft-deleting p_del should succeed");

  // Start relay for p1 and an orphan relay for deleted profile p_del.
  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "http";
  cfg1.upstream_host = "127.0.0.1";
  cfg1.upstream_port = 18301;
  Require(relays.StartRelay(cfg1).has_value(),
          "starting relay for p1 should succeed");

  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = p_del.id;
  orphan_cfg.upstream_scheme = "http";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 18302;
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "starting orphan relay for deleted profile should succeed");

  // Case A: 0/3 ready -> 0.00%
  const prismd::FleetReadinessMatrix m0 =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors_none);
  AssertReadinessInvariants(m0);
  Require(m0.total_active_profiles == 3 && m0.ready_profiles == 0 &&
              m0.blocked_profiles == 3,
          "0/3 matrix counts should match");
  Require(std::fabs(m0.readiness_pct - 0.0) < 1e-9,
          "0/3 readiness_pct should be 0.0");
  Require(m0.blocker_counts.at("ANCHOR_NOT_FOUND") == 3,
          "0/3 ANCHOR_NOT_FOUND count should be 3");
  Require(m0.warning_counts.at("NO_ACTIVE_PROXY_RELAY") == 2,
          "0/3 NO_ACTIVE_PROXY_RELAY count should be 2 (p2, p3)");
  Require(m0.warning_counts.at("ENGINE_BINARY_UNREGISTERED") == 1,
          "0/3 ENGINE_BINARY_UNREGISTERED count should be 1 (p2 gecko)");
  Require(prismd::FleetReadinessMatrixToJson(m0).find(
              R"("readiness_pct":0.00)") != std::string::npos,
          "0/3 readiness_pct must serialize as 0.00");

  // Case B: 1/3 ready -> 33.33%
  const prismd::FleetReadinessMatrix m1 =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors_one);
  AssertReadinessInvariants(m1);
  Require(m1.total_active_profiles == 3 && m1.ready_profiles == 1 &&
              m1.blocked_profiles == 2,
          "1/3 matrix counts should match");
  Require(std::fabs(m1.readiness_pct - (100.0 / 3.0)) < 1e-9,
          "1/3 readiness_pct should be 33.333...");
  std::vector<std::string> expected_blocked_two = {p2.id, p3.id};
  std::sort(expected_blocked_two.begin(), expected_blocked_two.end());
  Require(m1.blocked_profile_ids == expected_blocked_two,
          "1/3 blocked_profile_ids should be sorted {p2, p3}");
  Require(prismd::FleetReadinessMatrixToJson(m1).find(
              R"("readiness_pct":33.33)") != std::string::npos,
          "1/3 readiness_pct must round to 33.33 in JSON");

  // Case C: 2/3 ready -> 66.67%
  const prismd::FleetReadinessMatrix m2 =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors_two);
  AssertReadinessInvariants(m2);
  Require(m2.total_active_profiles == 3 && m2.ready_profiles == 2 &&
              m2.blocked_profiles == 1,
          "2/3 matrix counts should match");
  Require(std::fabs(m2.readiness_pct - (200.0 / 3.0)) < 1e-9,
          "2/3 readiness_pct should be 66.666...");
  Require(m2.blocked_profile_ids == std::vector<std::string>{p3.id},
          "2/3 blocked_profile_ids should contain only p3");
  Require(prismd::FleetReadinessMatrixToJson(m2).find(
              R"("readiness_pct":66.67)") != std::string::npos,
          "2/3 readiness_pct must round to 66.67 in JSON");

  // Case D: 3/3 ready -> 100.00%
  const prismd::FleetReadinessMatrix m3 =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors_all);
  AssertReadinessInvariants(m3);
  Require(m3.total_active_profiles == 3 && m3.ready_profiles == 3 &&
              m3.blocked_profiles == 0,
          "3/3 matrix counts should match");
  Require(std::fabs(m3.readiness_pct - 100.0) < 1e-9,
          "3/3 readiness_pct should be 100.0");
  Require(m3.blocker_counts.empty(), "3/3 blocker_counts should be empty");
  Require(m3.blocked_profile_ids.empty(),
          "3/3 blocked_profile_ids should be empty");
  Require(prismd::FleetReadinessMatrixToJson(m3).find(
              R"("readiness_pct":100.00)") != std::string::npos,
          "3/3 readiness_pct must serialize as 100.00");

  relays.StopAll();
}

void TestPopulatedAuditTimelineTieBreakingAndTamperDetection() {
  ScopedTempDir temp_dir("timeline_tamper");
  const std::filesystem::path audit_dir = temp_dir.path / "audit";
  prismd::AuditLedger ledger(audit_dir);

  // Append tied frequencies: "alpha.action" (2) and "zeta.action" (2), plus
  // "mid.action" (1). Ascending std::map iteration with strict '>' must break
  // ties deterministically in favor of "alpha.action".
  Require(ledger.Append("zeta.action", "step=1").seq == 1,
          "ledger append 1 should succeed");
  Require(ledger.Append("alpha.action", "step=2").seq == 2,
          "ledger append 2 should succeed");
  Require(ledger.Append("mid.action", "step=3").seq == 3,
          "ledger append 3 should succeed");
  Require(ledger.Append("zeta.action", "step=4").seq == 4,
          "ledger append 4 should succeed");
  Require(ledger.Append("alpha.action", "step=5").seq == 5,
          "ledger append 5 should succeed");

  const prismd::AuditTimelineStats tied_stats =
      prismd::ComputeAuditTimelineStats(ledger);
  Require(tied_stats.total_entries == 5, "tied total_entries should be 5");
  Require(tied_stats.chain_valid, "tied ledger chain_valid should be true");
  Require(tied_stats.distinct_event_types == 3,
          "tied distinct_event_types should be 3");
  Require(tied_stats.most_frequent_event == "alpha.action",
          "frequency tie must resolve lexicographically to alpha.action");
  Require(tied_stats.by_event_type.at("alpha.action") == 2 &&
              tied_stats.by_event_type.at("mid.action") == 1 &&
              tied_stats.by_event_type.at("zeta.action") == 2,
          "tied by_event_type counts should match");

  // Break the tie in favor of "zeta.action" (now 3).
  Require(ledger.Append("zeta.action", "step=6").seq == 6,
          "ledger append 6 should succeed");
  const prismd::AuditTimelineStats untied_stats =
      prismd::ComputeAuditTimelineStats(ledger);
  Require(untied_stats.total_entries == 6, "untied total_entries should be 6");
  Require(untied_stats.chain_valid, "untied ledger chain_valid should be true");
  Require(untied_stats.most_frequent_event == "zeta.action",
          "most_frequent_event should update to zeta.action after 3rd entry");
  Require(untied_stats.distinct_days >= 1 &&
              untied_stats.distinct_days == untied_stats.by_day.size(),
          "distinct_days must match by_day size and be >= 1");

  std::size_t day_total = 0;
  for (const auto& [day, count] : untied_stats.by_day) {
    Require(day.size() == 10 && day[4] == '-' && day[7] == '-',
            "by_day keys must be YYYY-MM-DD");
    day_total += count;
  }
  Require(day_total == untied_stats.total_entries,
          "sum of by_day counts must equal total_entries");

  // Tamper with audit_ledger.log on disk and confirm chain_valid flips to false
  // while timeline counts remain intact.
  const std::filesystem::path log_file = audit_dir / "audit_ledger.log";
  std::ifstream in(log_file, std::ios::in | std::ios::binary);
  Require(in.is_open(), "audit_ledger.log must exist on disk");
  std::ostringstream buffer;
  buffer << in.rdbuf();
  in.close();

  std::string content = buffer.str();
  const std::size_t pos = content.find("mid.action");
  Require(pos != std::string::npos, "audit log must contain mid.action");
  content.replace(pos, std::string("mid.action").size(), "mid.tamper");

  std::ofstream out(log_file,
                    std::ios::out | std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "tampered audit log write stream must open");
  out << content;
  out.close();

  const prismd::AuditTimelineStats tampered_stats =
      prismd::ComputeAuditTimelineStats(ledger);
  Require(!tampered_stats.chain_valid,
          "tampered ledger must set chain_valid to false");
  Require(tampered_stats.total_entries == 6,
          "tampered ledger should still report all 6 parsed entries");
  const std::string tampered_json =
      prismd::AuditTimelineStatsToJson(tampered_stats);
  Require(tampered_json.find(R"("chain_valid":false)") != std::string::npos,
          "tampered AuditTimelineStatsToJson must emit chain_valid:false");
}

void TestJsonEscapingAndNonFiniteHardening() {
  // 1. FleetReadinessMatrixToJson escaping across all string containers and
  // clamping of NaN, +Inf, and -Inf readiness_pct to 0.00.
  std::string ctrl_key = "BLK\"\\";
  ctrl_key.push_back('\0');
  ctrl_key.push_back('\x01');
  ctrl_key.append("\b\f\n\r\t");
  ctrl_key.push_back('\x0b');
  ctrl_key.push_back('\x1f');

  std::string warn_key = "WRN\"\\";
  warn_key.push_back('\x07');
  warn_key.push_back('\n');

  std::string blocked_id = "prof\"\\";
  blocked_id.push_back('\0');
  blocked_id.append("\t\r\n");
  blocked_id.push_back('\x1e');

  const double non_finite_values[] = {
      std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity(),
      -std::numeric_limits<double>::infinity(),
  };

  const std::string expected_matrix_json =
      R"({"total_active_profiles":2,"ready_profiles":1,"blocked_profiles":1,"readiness_pct":0.00,"blocker_counts":{"BLK\"\\\u0000\u0001\b\f\n\r\t\u000b\u001f":3},"warning_counts":{"WRN\"\\\u0007\n":2},"blocked_profile_ids":["prof\"\\\u0000\t\r\n\u001e","plain-prof"]})";

  for (double bad_pct : non_finite_values) {
    prismd::FleetReadinessMatrix custom{};
    custom.total_active_profiles = 2;
    custom.ready_profiles = 1;
    custom.blocked_profiles = 1;
    custom.readiness_pct = bad_pct;
    custom.blocker_counts[ctrl_key] = 3;
    custom.warning_counts[warn_key] = 2;
    custom.blocked_profile_ids = {blocked_id, "plain-prof"};

    Require(prismd::FleetReadinessMatrixToJson(custom) == expected_matrix_json,
            "FleetReadinessMatrixToJson must escape control bytes and clamp "
            "NaN/+Inf/-Inf readiness_pct to 0.00");
  }

  // 2. AuditTimelineStatsToJson escaping across most_frequent_event, by_day,
  // and by_event_type keys.
  std::string tricky_event = "evt\"\\";
  tricky_event.push_back('\0');
  tricky_event.push_back('\x01');
  tricky_event.append("\b\f\n\r\t");
  tricky_event.push_back('\x07');
  tricky_event.push_back('\x1f');

  std::string tricky_day = "2026-12-08\"\\";
  tricky_day.push_back('\n');

  prismd::AuditTimelineStats custom_stats{};
  custom_stats.total_entries = 4;
  custom_stats.chain_valid = false;
  custom_stats.distinct_days = 2;
  custom_stats.distinct_event_types = 2;
  custom_stats.most_frequent_event = tricky_event;
  custom_stats.by_day = {{"2026-12-07", 1}, {tricky_day, 3}};
  custom_stats.by_event_type = {{tricky_event, 3}, {"plain.evt", 1}};

  const std::string expected_stats_json =
      R"({"total_entries":4,"chain_valid":false,"distinct_days":2,"distinct_event_types":2,"most_frequent_event":"evt\"\\\u0000\u0001\b\f\n\r\t\u0007\u001f","by_day":{"2026-12-07":1,"2026-12-08\"\\\n":3},"by_event_type":{"evt\"\\\u0000\u0001\b\f\n\r\t\u0007\u001f":3,"plain.evt":1}})";
  Require(prismd::AuditTimelineStatsToJson(custom_stats) == expected_stats_json,
          "AuditTimelineStatsToJson must escape quotes, backslashes, and "
          "control bytes accurately");
}

void TestDeterminismAcrossRepeatedInvocations() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const std::filesystem::path fake_chromium = temp_dir.path / "chromium_bin";
  {
    std::ofstream bin_out(fake_chromium, std::ios::out | std::ios::binary);
    Require(bin_out.is_open(), "should create dummy chromium binary");
    bin_out << "prism-chromium-det-binary";
  }
  Require(store.RegisterEngine("chromium", "159.0.0", fake_chromium.string()),
          "registering chromium engine should succeed");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"anc-mac-01", "macos", "Apple M3", "America/Los_Angeles"},
  };

  const prismd::ProfileRecord p1 =
      store.CreateProfile("DetZeta", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("DetAlpha", "missing-anc-1", "chromium");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("DetMu", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p4 =
      store.CreateProfile("DetBeta", "missing-anc-2", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() && !p4.id.empty(),
          "determinism profiles should have valid ids");

  prismd::ProxyRelayConfig cfg{};
  cfg.profile_id = p1.id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 18310;
  Require(relays.StartRelay(cfg).has_value(),
          "starting determinism relay should succeed");

  Require(ledger.Append("profile.created", p1.id).seq == 1,
          "determinism ledger append 1 should succeed");
  Require(ledger.Append("proxy.relay.started", p1.id).seq == 2,
          "determinism ledger append 2 should succeed");
  Require(ledger.Append("profile.created", p2.id).seq == 3,
          "determinism ledger append 3 should succeed");
  Require(ledger.Append("audit.verified", "ok=true").seq == 4,
          "determinism ledger append 4 should succeed");

  const prismd::FleetReadinessMatrix baseline_matrix =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors);
  AssertReadinessInvariants(baseline_matrix);
  const std::string baseline_matrix_json =
      prismd::FleetReadinessMatrixToJson(baseline_matrix);

  const prismd::AuditTimelineStats baseline_stats =
      prismd::ComputeAuditTimelineStats(ledger);
  const std::string baseline_stats_json =
      prismd::AuditTimelineStatsToJson(baseline_stats);

  for (int i = 0; i < 16; ++i) {
    const prismd::FleetReadinessMatrix m =
        prismd::BuildFleetReadinessMatrix(store, relays, anchors);
    AssertReadinessInvariants(m);
    Require(m.total_active_profiles == baseline_matrix.total_active_profiles &&
                m.ready_profiles == baseline_matrix.ready_profiles &&
                m.blocked_profiles == baseline_matrix.blocked_profiles &&
                std::fabs(m.readiness_pct - baseline_matrix.readiness_pct) <
                    1e-12 &&
                m.blocker_counts == baseline_matrix.blocker_counts &&
                m.warning_counts == baseline_matrix.warning_counts &&
                m.blocked_profile_ids == baseline_matrix.blocked_profile_ids,
            "repeated BuildFleetReadinessMatrix results must be identical");
    Require(prismd::FleetReadinessMatrixToJson(m) == baseline_matrix_json,
            "repeated FleetReadinessMatrixToJson must be byte-identical");

    const prismd::AuditTimelineStats s =
        prismd::ComputeAuditTimelineStats(ledger);
    Require(s.total_entries == baseline_stats.total_entries &&
                s.chain_valid == baseline_stats.chain_valid &&
                s.distinct_days == baseline_stats.distinct_days &&
                s.distinct_event_types == baseline_stats.distinct_event_types &&
                s.most_frequent_event == baseline_stats.most_frequent_event &&
                s.by_day == baseline_stats.by_day &&
                s.by_event_type == baseline_stats.by_event_type,
            "repeated ComputeAuditTimelineStats results must be identical");
    Require(prismd::AuditTimelineStatsToJson(s) == baseline_stats_json,
            "repeated AuditTimelineStatsToJson must be byte-identical");
  }

  relays.StopAll();
}

}  // namespace

int main() {
  TestEmptyStoresAndAllDeletedProfiles();
  TestPopulatedReadinessMatrixAndBoundedRatios();
  TestPopulatedAuditTimelineTieBreakingAndTamperDetection();
  TestJsonEscapingAndNonFiniteHardening();
  TestDeterminismAcrossRepeatedInvocations();

  std::cout
      << R"({"suite":"prismd_readiness_matrix_and_timeline_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
