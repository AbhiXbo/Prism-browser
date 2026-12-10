// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Launch Readiness Matrix Aggregator and
// Audit Ledger Timeline Statistics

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
           ("prismd_rm_as_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestReadinessMatrixEmptyStore() {
  ScopedTempDir temp_dir("matrix_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  const std::vector<prismd::AnchorSummary> anchors;

  const prismd::FleetReadinessMatrix matrix =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors);

  Require(matrix.total_active_profiles == 0,
          "empty store total_active_profiles should be 0");
  Require(matrix.ready_profiles == 0,
          "empty store ready_profiles should be 0");
  Require(matrix.blocked_profiles == 0,
          "empty store blocked_profiles should be 0");
  Require(std::fabs(matrix.readiness_pct - 100.0) < 1e-9,
          "empty store readiness_pct should be 100.0");
  Require(matrix.blocker_counts.empty(),
          "empty store blocker_counts should be empty");
  Require(matrix.warning_counts.empty(),
          "empty store warning_counts should be empty");
  Require(matrix.blocked_profile_ids.empty(),
          "empty store blocked_profile_ids should be empty");

  const std::string expected_json =
      R"({"total_active_profiles":0,"ready_profiles":0,"blocked_profiles":0,"readiness_pct":100.00,"blocker_counts":{},"warning_counts":{},"blocked_profile_ids":[]})";
  Require(prismd::FleetReadinessMatrixToJson(matrix) == expected_json,
          "empty FleetReadinessMatrixToJson should match canonical JSON");
}

void TestReadinessMatrixReadyProfileWithRealAnchor() {
  ScopedTempDir temp_dir("matrix_ready");
  prismd::ProfileStore store(temp_dir.path / "profiles");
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
      {"real-windows11-rtx4070-us", "windows", "NVIDIA GeForce RTX 4070",
       "America/New_York"},
  };

  const prismd::ProfileRecord p_ready = store.CreateProfile(
      "ReadyRealAnchor", "real-windows11-rtx4070-us", "chromium");
  Require(!p_ready.id.empty(), "ready profile id should be non-empty");

  prismd::ProxyRelayConfig relay_cfg{};
  relay_cfg.profile_id = p_ready.id;
  relay_cfg.upstream_scheme = "http";
  relay_cfg.upstream_host = "127.0.0.1";
  relay_cfg.upstream_port = 18201;
  Require(relays.StartRelay(relay_cfg).has_value(),
          "starting relay for ready profile should succeed");

  const prismd::FleetReadinessMatrix matrix =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors);
  relays.StopAll();

  Require(matrix.total_active_profiles == 1,
          "ready store total_active_profiles should be 1");
  Require(matrix.ready_profiles == 1,
          "ready store ready_profiles should be 1");
  Require(matrix.blocked_profiles == 0,
          "ready store blocked_profiles should be 0");
  Require(std::fabs(matrix.readiness_pct - 100.0) < 1e-9,
          "ready store readiness_pct should be 100.0");
  Require(matrix.blocker_counts.empty(),
          "ready profile should have no blockers");
  Require(matrix.warning_counts.empty(),
          "ready profile with active relay and registered engine should have "
          "no warnings");
  Require(matrix.blocked_profile_ids.empty(),
          "ready store blocked_profile_ids should be empty");

  const std::string expected_json =
      R"({"total_active_profiles":1,"ready_profiles":1,"blocked_profiles":0,"readiness_pct":100.00,"blocker_counts":{},"warning_counts":{},"blocked_profile_ids":[]})";
  Require(prismd::FleetReadinessMatrixToJson(matrix) == expected_json,
          "ready FleetReadinessMatrixToJson should match canonical JSON");
}

void TestReadinessMatrixMixedWarningsAndBlockers() {
  ScopedTempDir temp_dir("matrix_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");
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
      {"real-windows11-rtx4070-us", "windows", "NVIDIA GeForce RTX 4070",
       "America/New_York"},
  };

  // 1. Fully ready: valid real anchor, active relay, registered chromium.
  const prismd::ProfileRecord p_full = store.CreateProfile(
      "FullReady", "real-windows11-rtx4070-us", "chromium");
  // 2. Ready with proxy warning: valid real anchor, no relay, registered
  // chromium.
  const prismd::ProfileRecord p_warn = store.CreateProfile(
      "ReadyNoProxy", "real-windows11-rtx4070-us", "chromium");
  // 3. Blocked: missing anchor, no relay, registered chromium.
  const prismd::ProfileRecord p_blk1 = store.CreateProfile(
      "BlockedMissingAnchorA", "missing-anchor-alpha", "chromium");
  // 4. Blocked: missing anchor, no relay, unregistered gecko.
  const prismd::ProfileRecord p_blk2 = store.CreateProfile(
      "BlockedMissingAnchorAndEngine", "missing-anchor-beta", "gecko");
  // 5. Deleted profile: must be excluded from all counts and blocked IDs.
  const prismd::ProfileRecord p_del = store.CreateProfile(
      "DeletedBlocked", "missing-anchor-deleted", "gecko");

  Require(!p_full.id.empty() && !p_warn.id.empty() && !p_blk1.id.empty() &&
              !p_blk2.id.empty() && !p_del.id.empty(),
          "all created profiles should have non-empty ids");
  Require(store.DeleteProfile(p_del.id), "deleting p_del should succeed");

  prismd::ProxyRelayConfig relay_full{};
  relay_full.profile_id = p_full.id;
  relay_full.upstream_scheme = "http";
  relay_full.upstream_host = "127.0.0.1";
  relay_full.upstream_port = 18202;
  Require(relays.StartRelay(relay_full).has_value(),
          "starting relay for p_full should succeed");

  const prismd::FleetReadinessMatrix matrix =
      prismd::BuildFleetReadinessMatrix(store, relays, anchors);
  relays.StopAll();

  Require(matrix.total_active_profiles == 4,
          "total_active_profiles should be 4 (excluding deleted)");
  Require(matrix.ready_profiles == 2, "ready_profiles should be 2");
  Require(matrix.blocked_profiles == 2, "blocked_profiles should be 2");
  Require(std::fabs(matrix.readiness_pct - 50.0) < 1e-9,
          "readiness_pct should be 50.0");

  Require(matrix.blocker_counts.size() == 1,
          "blocker_counts should have 1 distinct code");
  Require(matrix.blocker_counts.at("ANCHOR_NOT_FOUND") == 2,
          "ANCHOR_NOT_FOUND blocker count should be 2");

  Require(matrix.warning_counts.size() == 2,
          "warning_counts should have 2 distinct codes");
  Require(matrix.warning_counts.at("NO_ACTIVE_PROXY_RELAY") == 3,
          "NO_ACTIVE_PROXY_RELAY warning count should be 3");
  Require(matrix.warning_counts.at("ENGINE_BINARY_UNREGISTERED") == 1,
          "ENGINE_BINARY_UNREGISTERED warning count should be 1");

  const std::string first_blocked = std::min(p_blk1.id, p_blk2.id);
  const std::string second_blocked = std::max(p_blk1.id, p_blk2.id);
  Require(matrix.blocked_profile_ids.size() == 2,
          "blocked_profile_ids should contain 2 profiles");
  Require(matrix.blocked_profile_ids[0] == first_blocked &&
              matrix.blocked_profile_ids[1] == second_blocked,
          "blocked_profile_ids should be sorted lexicographically ascending");

  const std::string expected_json =
      R"({"total_active_profiles":4,"ready_profiles":2,"blocked_profiles":2,"readiness_pct":50.00,"blocker_counts":{"ANCHOR_NOT_FOUND":2},"warning_counts":{"ENGINE_BINARY_UNREGISTERED":1,"NO_ACTIVE_PROXY_RELAY":3},"blocked_profile_ids":[")" +
      first_blocked + R"(",")" + second_blocked + R"("]})";
  Require(prismd::FleetReadinessMatrixToJson(matrix) == expected_json,
          "mixed FleetReadinessMatrixToJson should match canonical JSON");
}

void TestReadinessMatrixJsonEscapingAndNonFinite() {
  prismd::FleetReadinessMatrix custom{};
  custom.total_active_profiles = 1;
  custom.ready_profiles = 0;
  custom.blocked_profiles = 1;
  custom.readiness_pct = std::numeric_limits<double>::quiet_NaN();

  std::string tricky_code = "BLK\"\\Code\b\f\n\r\t";
  tricky_code.push_back('\x07');
  custom.blocker_counts[tricky_code] = 2;
  custom.warning_counts["WARN\"1"] = 1;
  custom.blocked_profile_ids = {"prof\"\\id\n1"};

  const std::string expected_json =
      R"({"total_active_profiles":1,"ready_profiles":0,"blocked_profiles":1,"readiness_pct":0.00,"blocker_counts":{"BLK\"\\Code\b\f\n\r\t\u0007":2},"warning_counts":{"WARN\"1":1},"blocked_profile_ids":["prof\"\\id\n1"]})";
  Require(prismd::FleetReadinessMatrixToJson(custom) == expected_json,
          "FleetReadinessMatrixToJson must escape special chars and clamp "
          "non-finite readiness_pct to 0.00");
}

void TestAuditTimelineStatsEmptyLedger() {
  ScopedTempDir temp_dir("audit_stats_empty");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::AuditTimelineStats stats =
      prismd::ComputeAuditTimelineStats(ledger);

  Require(stats.total_entries == 0, "empty ledger total_entries should be 0");
  Require(stats.chain_valid, "empty ledger chain_valid should be true");
  Require(stats.distinct_days == 0, "empty ledger distinct_days should be 0");
  Require(stats.distinct_event_types == 0,
          "empty ledger distinct_event_types should be 0");
  Require(stats.most_frequent_event.empty(),
          "empty ledger most_frequent_event should be empty");
  Require(stats.by_day.empty(), "empty ledger by_day should be empty");
  Require(stats.by_event_type.empty(),
          "empty ledger by_event_type should be empty");

  const std::string expected_json =
      R"({"total_entries":0,"chain_valid":true,"distinct_days":0,"distinct_event_types":0,"most_frequent_event":"","by_day":{},"by_event_type":{}})";
  Require(prismd::AuditTimelineStatsToJson(stats) == expected_json,
          "empty AuditTimelineStatsToJson should match canonical JSON");
}

void TestAuditTimelineStatsPopulatedLedger() {
  ScopedTempDir temp_dir("audit_stats_populated");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::AuditEntry e1 =
      ledger.Append("profile.created", "id=p1 anchor=real-windows11-rtx4070-us");
  const prismd::AuditEntry e2 =
      ledger.Append("proxy.relay.started", "id=p1 port=18201");
  const prismd::AuditEntry e3 =
      ledger.Append("profile.created", "id=p2 anchor=real-windows11-rtx4070-us");
  const prismd::AuditEntry e4 =
      ledger.Append("vault.sealed", "profiles=2");
  const prismd::AuditEntry e5 =
      ledger.Append("proxy.relay.started", "id=p2 port=18202");
  const prismd::AuditEntry e6 =
      ledger.Append("profile.created", "id=p3 anchor=real-windows11-rtx4070-us");
  const prismd::AuditEntry e7 =
      ledger.Append("audit.verified", "ok=true");

  Require(e1.seq == 1 && e7.seq == 7,
          "appended audit entries should have sequential numbers 1..7");

  const prismd::AuditTimelineStats stats =
      prismd::ComputeAuditTimelineStats(ledger);

  Require(stats.total_entries == 7, "populated total_entries should be 7");
  Require(stats.chain_valid, "populated ledger chain_valid should be true");
  Require(stats.distinct_event_types == 4,
          "populated distinct_event_types should be 4");
  Require(stats.most_frequent_event == "profile.created",
          "most_frequent_event should be profile.created");

  Require(stats.by_event_type.size() == 4,
          "by_event_type should contain 4 action categories");
  Require(stats.by_event_type.at("audit.verified") == 1,
          "audit.verified count should be 1");
  Require(stats.by_event_type.at("profile.created") == 3,
          "profile.created count should be 3");
  Require(stats.by_event_type.at("proxy.relay.started") == 2,
          "proxy.relay.started count should be 2");
  Require(stats.by_event_type.at("vault.sealed") == 1,
          "vault.sealed count should be 1");

  Require(stats.distinct_days >= 1 && stats.distinct_days == stats.by_day.size(),
          "distinct_days should match by_day map size and be >= 1");
  std::size_t day_sum = 0;
  for (const auto& [day, count] : stats.by_day) {
    Require(day.size() == 10 && day[4] == '-' && day[7] == '-',
            "by_day keys should be YYYY-MM-DD");
    day_sum += count;
  }
  Require(day_sum == 7, "sum of by_day counts should equal total_entries");

  // Build expected by_day JSON dynamically from verified stats.by_day in case
  // the test straddles UTC midnight, while verifying exact canonical structure.
  std::string expected_by_day = "{";
  bool first_day = true;
  for (const auto& [day, count] : stats.by_day) {
    if (!first_day) {
      expected_by_day.push_back(',');
    }
    first_day = false;
    expected_by_day.append("\"" + day + "\":" + std::to_string(count));
  }
  expected_by_day.push_back('}');

  const std::string expected_json =
      R"({"total_entries":7,"chain_valid":true,"distinct_days":)" +
      std::to_string(stats.distinct_days) +
      R"(,"distinct_event_types":4,"most_frequent_event":"profile.created","by_day":)" +
      expected_by_day +
      R"(,"by_event_type":{"audit.verified":1,"profile.created":3,"proxy.relay.started":2,"vault.sealed":1}})";
  Require(prismd::AuditTimelineStatsToJson(stats) == expected_json,
          "populated AuditTimelineStatsToJson should match canonical JSON");
}

void TestAuditTimelineStatsJsonEscapingAndInvalidChain() {
  prismd::AuditTimelineStats custom{};
  custom.total_entries = 3;
  custom.chain_valid = false;
  custom.distinct_days = 2;
  custom.distinct_event_types = 2;

  std::string tricky_event = "evt\"\\type\b\f\n\r\t";
  tricky_event.push_back('\x07');
  custom.most_frequent_event = tricky_event;
  custom.by_day = {{"2026-12-06", 1}, {"2026-12-07", 2}};
  custom.by_event_type = {{tricky_event, 2}, {"plain.event", 1}};

  const std::string expected_json =
      R"({"total_entries":3,"chain_valid":false,"distinct_days":2,"distinct_event_types":2,"most_frequent_event":"evt\"\\type\b\f\n\r\t\u0007","by_day":{"2026-12-06":1,"2026-12-07":2},"by_event_type":{"evt\"\\type\b\f\n\r\t\u0007":2,"plain.event":1}})";
  Require(prismd::AuditTimelineStatsToJson(custom) == expected_json,
          "AuditTimelineStatsToJson must escape special chars and serialize "
          "chain_valid=false accurately");
}

}  // namespace

int main() {
  TestReadinessMatrixEmptyStore();
  TestReadinessMatrixReadyProfileWithRealAnchor();
  TestReadinessMatrixMixedWarningsAndBlockers();
  TestReadinessMatrixJsonEscapingAndNonFinite();

  TestAuditTimelineStatsEmptyLedger();
  TestAuditTimelineStatsPopulatedLedger();
  TestAuditTimelineStatsJsonEscapingAndInvalidChain();

  std::cout << R"({"suite":"prismd_readiness_matrix_and_audit_stats","status":"PASS"})"
            << "\n";
  return 0;
}
