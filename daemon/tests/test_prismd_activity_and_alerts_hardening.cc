// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Profile Activity Report and Fleet
// Alerts Evaluator

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "fleet_alerts.h"
#include "profile_activity.h"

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
           ("prismd_activity_alerts_hardening_" + suffix + "_" +
            std::to_string(now));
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

std::string ReadFileText(const std::filesystem::path& file_path) {
  std::ifstream in(file_path, std::ios::binary);
  Require(in.is_open(), "failed to open file for reading");
  std::ostringstream oss;
  oss << in.rdbuf();
  Require(!in.bad(), "failed to read file contents");
  return oss.str();
}

void WriteFileText(const std::filesystem::path& file_path,
                   const std::string& content) {
  std::filesystem::create_directories(file_path.parent_path());
  std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open file for writing");
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  Require(out.good(), "failed to write file bytes");
}

std::size_t CountAlerts(const prismd::FleetAlertsReport& report,
                        const std::string& severity,
                        const std::string& code,
                        const std::string& profile_id) {
  std::size_t count = 0;
  for (const prismd::FleetAlertItem& item : report.alerts) {
    if (item.severity == severity && item.code == code &&
        item.profile_id == profile_id) {
      ++count;
    }
  }
  return count;
}

bool EqualActivityReports(const prismd::ProfileActivityReport& lhs,
                          const prismd::ProfileActivityReport& rhs) {
  if (lhs.profile_id != rhs.profile_id ||
      lhs.profile_name != rhs.profile_name ||
      lhs.total_matching_events != rhs.total_matching_events ||
      lhs.returned_events != rhs.returned_events || lhs.limit != rhs.limit ||
      lhs.last_event_at != rhs.last_event_at ||
      lhs.events.size() != rhs.events.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.events.size(); ++i) {
    if (lhs.events[i].timestamp != rhs.events[i].timestamp ||
        lhs.events[i].event_type != rhs.events[i].event_type ||
        lhs.events[i].detail != rhs.events[i].detail ||
        lhs.events[i].hash_prefix != rhs.events[i].hash_prefix) {
      return false;
    }
  }
  return true;
}

bool EqualFleetReports(const prismd::FleetAlertsReport& lhs,
                       const prismd::FleetAlertsReport& rhs) {
  if (lhs.status != rhs.status || lhs.total_alerts != rhs.total_alerts ||
      lhs.critical_count != rhs.critical_count ||
      lhs.warning_count != rhs.warning_count ||
      lhs.info_count != rhs.info_count ||
      lhs.alerts.size() != rhs.alerts.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.alerts.size(); ++i) {
    if (lhs.alerts[i].severity != rhs.alerts[i].severity ||
        lhs.alerts[i].code != rhs.alerts[i].code ||
        lhs.alerts[i].message != rhs.alerts[i].message ||
        lhs.alerts[i].profile_id != rhs.alerts[i].profile_id) {
      return false;
    }
  }
  return true;
}

void TestEmptyStoresAndLedgers() {
  ScopedTempDir temp_dir("empty_stores");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  const std::vector<prismd::AnchorSummary> empty_anchors;

  // Empty ledger with a valid profile record.
  prismd::ProfileRecord profile{};
  profile.id = "prof-empty-001";
  profile.name = "Empty Ledger Profile";

  const prismd::ProfileActivityReport empty_default =
      prismd::BuildProfileActivityReport(profile, ledger);
  Require(empty_default.profile_id == "prof-empty-001",
          "empty ledger report profile_id mismatch");
  Require(empty_default.profile_name == "Empty Ledger Profile",
          "empty ledger report profile_name mismatch");
  Require(empty_default.limit == 50,
          "empty ledger default limit should be 50");
  Require(empty_default.total_matching_events == 0,
          "empty ledger total_matching_events should be 0");
  Require(empty_default.returned_events == 0,
          "empty ledger returned_events should be 0");
  Require(empty_default.last_event_at.empty(),
          "empty ledger last_event_at should be empty");
  Require(empty_default.events.empty(),
          "empty ledger events vector should be empty");
  Require(
      prismd::ProfileActivityToJson(empty_default) ==
          R"({"profile_id":"prof-empty-001","profile_name":"Empty Ledger Profile","total_matching_events":0,"returned_events":0,"limit":50,"last_event_at":"","events":[]})",
      "empty ledger ProfileActivityToJson should match canonical JSON");

  // Empty ledger with limit clamping extremes and empty profile ID.
  prismd::ProfileRecord empty_id{};
  empty_id.id = "";
  empty_id.name = "";
  const prismd::ProfileActivityReport low_clamp =
      prismd::BuildProfileActivityReport(empty_id, ledger, 0);
  Require(low_clamp.limit == 1, "limit 0 must clamp to 1 on empty ledger");
  Require(low_clamp.total_matching_events == 0,
          "empty profile ID must match 0 events");
  Require(low_clamp.returned_events == 0,
          "empty profile ID must return 0 events");

  const prismd::ProfileActivityReport high_clamp =
      prismd::BuildProfileActivityReport(profile, ledger, 50000);
  Require(high_clamp.limit == 500,
          "limit 50000 must clamp to 500 on empty ledger");
  Require(high_clamp.events.empty(),
          "high-clamped empty ledger should return no events");

  // Completely empty fleet stores, ledger, relays, and anchors.
  const prismd::FleetAlertsReport empty_fleet = prismd::EvaluateFleetAlerts(
      store, snapshots, relays, ledger, empty_anchors);
  Require(empty_fleet.status == "ok", "empty fleet status should be ok");
  Require(empty_fleet.total_alerts == 0, "empty fleet should have 0 alerts");
  Require(empty_fleet.critical_count == 0,
          "empty fleet critical_count should be 0");
  Require(empty_fleet.warning_count == 0,
          "empty fleet warning_count should be 0");
  Require(empty_fleet.info_count == 0, "empty fleet info_count should be 0");
  Require(empty_fleet.alerts.empty(),
          "empty fleet alerts vector should be empty");
  Require(
      prismd::FleetAlertsToJson(empty_fleet) ==
          R"({"status":"ok","total_alerts":0,"critical_count":0,"warning_count":0,"info_count":0,"alerts":[]})",
      "empty fleet FleetAlertsToJson should match canonical JSON");
}

void TestPopulatedProfileActivityBoundariesAndOrdering() {
  ScopedTempDir temp_dir("populated_activity");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  prismd::ProfileRecord alpha{};
  alpha.id = "prof-hard-alpha";
  alpha.name = "Hardening Alpha";

  prismd::ProfileRecord beta{};
  beta.id = "prof-hard-beta";
  beta.name = "Hardening Beta";

  const prismd::AuditEntry a1 =
      ledger.Append("profile.create", "created prof-hard-alpha");
  (void)ledger.Append("profile.create", "created prof-hard-beta");
  const prismd::AuditEntry a2 =
      ledger.Append("audit.prof-hard-alpha.policy", "policy applied");
  (void)ledger.Append("system.heartbeat", "daemon alive");
  const prismd::AuditEntry a3 =
      ledger.Append("profile.snapshot", "snapshot for prof-hard-alpha");
  const prismd::AuditEntry a4 =
      ledger.Append("prof-hard-alpha", "exact event match for prof-hard-alpha");

  // Full report for alpha: 4 matching entries in reverse-chronological order.
  const prismd::ProfileActivityReport full =
      prismd::BuildProfileActivityReport(alpha, ledger, 50);
  Require(full.total_matching_events == 4,
          "alpha should have 4 matching events");
  Require(full.returned_events == 4, "alpha should return all 4 events");
  Require(full.events.size() == 4, "alpha events vector size should be 4");
  Require(full.last_event_at == a4.timestamp_utc,
          "alpha last_event_at should match newest matching entry a4");
  Require(full.events[0].event_type == a4.event &&
              full.events[0].detail == a4.detail &&
              full.events[0].hash_prefix == a4.hash.substr(0, 16),
          "events[0] should be a4 with 16-char hash_prefix");
  Require(full.events[1].event_type == a3.event &&
              full.events[1].detail == a3.detail &&
              full.events[1].hash_prefix == a3.hash.substr(0, 16),
          "events[1] should be a3 with 16-char hash_prefix");
  Require(full.events[2].event_type == a2.event &&
              full.events[2].detail == a2.detail &&
              full.events[2].hash_prefix == a2.hash.substr(0, 16),
          "events[2] should be a2 with 16-char hash_prefix");
  Require(full.events[3].event_type == a1.event &&
              full.events[3].detail == a1.detail &&
              full.events[3].hash_prefix == a1.hash.substr(0, 16),
          "events[3] should be a1 with 16-char hash_prefix");

  // Partial limit truncation (limit = 2) keeps total_matching_events == 4.
  const prismd::ProfileActivityReport top2 =
      prismd::BuildProfileActivityReport(alpha, ledger, 2);
  Require(top2.limit == 2, "limit 2 should be preserved");
  Require(top2.total_matching_events == 4,
          "truncated report must still count all 4 matching events");
  Require(top2.returned_events == 2,
          "truncated report must return exactly 2 events");
  Require(top2.events.size() == 2, "truncated events size should be 2");
  Require(top2.last_event_at == a4.timestamp_utc,
          "truncated last_event_at should remain newest matching timestamp");
  Require(top2.events[0].detail == a4.detail &&
              top2.events[1].detail == a3.detail,
          "truncated report should return the 2 newest matching entries");

  // Beta sees only its own 1 matching event.
  const prismd::ProfileActivityReport beta_report =
      prismd::BuildProfileActivityReport(beta, ledger, 500);
  Require(beta_report.limit == 500, "limit 500 boundary should be preserved");
  Require(beta_report.total_matching_events == 1,
          "beta should match exactly 1 event");
  Require(beta_report.returned_events == 1, "beta should return 1 event");
  Require(beta_report.events.size() == 1, "beta events size should be 1");
  Require(beta_report.events[0].detail == "created prof-hard-beta",
          "beta event detail mismatch");
}

void TestPopulatedFleetAlertsCombinedSeveritiesAndEdgeCases() {
  ScopedTempDir temp_dir("populated_alerts");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  RelayGuard relay_guard{relays};
  const std::filesystem::path audit_dir = temp_dir.path / "audit";

  // Include an empty anchor_id entry to verify it is ignored by valid_anchor_ids.
  const std::vector<prismd::AnchorSummary> anchors = {
      {"", "linux", "Invalid Empty Anchor", "UTC"},
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
  };

  // 1. Clean active profile: valid anchor + snapshot + relay -> 0 alerts.
  const prismd::ProfileRecord clean_prof =
      store.CreateProfile("Clean", "anc-win-01", "chromium");
  Require(snapshots.CreateSnapshot(clean_prof, "snap-clean").has_value(),
          "clean profile snapshot should succeed");
  prismd::ProxyRelayConfig clean_relay{};
  clean_relay.profile_id = clean_prof.id;
  clean_relay.upstream_scheme = "http";
  clean_relay.upstream_host = "127.0.0.1";
  clean_relay.upstream_port = 18101;
  Require(relays.StartRelay(clean_relay).has_value(),
          "clean profile relay start should succeed");

  // 2. Active profile with empty anchor_id + snapshot -> UNKNOWN_ANCHOR only.
  const prismd::ProfileRecord empty_anchor_prof =
      store.CreateProfile("EmptyAnchor", "", "chromium");
  Require(
      snapshots.CreateSnapshot(empty_anchor_prof, "snap-empty-anc").has_value(),
      "empty-anchor profile snapshot should succeed");

  // 3. Active profile with unknown anchor + no snapshots -> UNKNOWN_ANCHOR +
  // NO_SNAPSHOTS.
  const prismd::ProfileRecord bad_both_prof =
      store.CreateProfile("BadBoth", "anc-missing-404", "gecko");

  // 4. Deleted profile with unknown anchor, no snapshots, AND an active relay:
  //    must NOT emit UNKNOWN_ANCHOR or NO_SNAPSHOTS, MUST emit ORPHANED_RELAY.
  const prismd::ProfileRecord deleted_with_relay =
      store.CreateProfile("DeletedRelayed", "anc-deleted-99", "gecko");
  prismd::ProxyRelayConfig deleted_relay{};
  deleted_relay.profile_id = deleted_with_relay.id;
  deleted_relay.upstream_scheme = "socks5";
  deleted_relay.upstream_host = "127.0.0.1";
  deleted_relay.upstream_port = 18102;
  Require(relays.StartRelay(deleted_relay).has_value(),
          "relay start for soon-to-be-deleted profile should succeed");
  Require(store.DeleteProfile(deleted_with_relay.id),
          "DeleteProfile should succeed");

  // 5. Orphaned relay bound to a completely nonexistent profile.
  const std::string ghost_id = "prof-ghost-relay-999";
  prismd::ProxyRelayConfig ghost_relay{};
  ghost_relay.profile_id = ghost_id;
  ghost_relay.upstream_scheme = "http";
  ghost_relay.upstream_host = "127.0.0.1";
  ghost_relay.upstream_port = 18103;
  Require(relays.StartRelay(ghost_relay).has_value(),
          "ghost relay start should succeed");

  // First evaluate with a valid audit ledger: status must be "warning".
  {
    prismd::AuditLedger valid_ledger(audit_dir);
    (void)valid_ledger.Append("profile.create", "created " + clean_prof.id);
    (void)valid_ledger.Append("profile.launch", "launched " + clean_prof.id);
    Require(valid_ledger.VerifyChain(), "valid ledger should verify");

    const prismd::FleetAlertsReport warn_report = prismd::EvaluateFleetAlerts(
        store, snapshots, relays, valid_ledger, anchors);

    Require(warn_report.status == "warning",
            "warnings + info without critical should set status to warning");
    Require(warn_report.critical_count == 0,
            "valid ledger should have 0 critical alerts");
    Require(warn_report.warning_count == 4,
            "expected 4 warnings (2 UNKNOWN_ANCHOR + 2 ORPHANED_RELAY)");
    Require(warn_report.info_count == 1,
            "expected 1 info alert (NO_SNAPSHOTS for bad_both_prof)");
    Require(warn_report.total_alerts == 5,
            "total_alerts should equal critical + warning + info (5)");
    Require(warn_report.alerts.size() == warn_report.total_alerts,
            "alerts vector size must equal total_alerts");

    Require(CountAlerts(warn_report, "warning", "UNKNOWN_ANCHOR",
                        empty_anchor_prof.id) == 1,
            "empty anchor_id profile should emit UNKNOWN_ANCHOR");
    Require(CountAlerts(warn_report, "warning", "UNKNOWN_ANCHOR",
                        bad_both_prof.id) == 1,
            "unknown anchor profile should emit UNKNOWN_ANCHOR");
    Require(CountAlerts(warn_report, "info", "NO_SNAPSHOTS",
                        bad_both_prof.id) == 1,
            "no-snapshot active profile should emit NO_SNAPSHOTS");
    Require(CountAlerts(warn_report, "warning", "UNKNOWN_ANCHOR",
                        deleted_with_relay.id) == 0,
            "deleted profile must not emit UNKNOWN_ANCHOR");
    Require(CountAlerts(warn_report, "info", "NO_SNAPSHOTS",
                        deleted_with_relay.id) == 0,
            "deleted profile must not emit NO_SNAPSHOTS");
    Require(CountAlerts(warn_report, "warning", "ORPHANED_RELAY",
                        deleted_with_relay.id) == 1,
            "relay bound to deleted profile must emit ORPHANED_RELAY");
    Require(CountAlerts(warn_report, "warning", "ORPHANED_RELAY", ghost_id) == 1,
            "relay bound to missing profile must emit ORPHANED_RELAY");
    Require(CountAlerts(warn_report, "warning", "ORPHANED_RELAY",
                        clean_prof.id) == 0,
            "relay bound to active profile must not emit ORPHANED_RELAY");
  }

  // Tamper the audit ledger and re-evaluate: status must escalate to "critical".
  const std::filesystem::path log_path = audit_dir / "audit_ledger.log";
  std::string raw = ReadFileText(log_path);
  const std::size_t pos = raw.find("launched ");
  Require(pos != std::string::npos,
          "expected persisted audit entry detail in audit_ledger.log");
  raw.replace(pos, 8, "CORRUPT!");
  WriteFileText(log_path, raw);

  prismd::AuditLedger broken_ledger(audit_dir);
  Require(!broken_ledger.VerifyChain(),
          "corrupted audit ledger must fail VerifyChain()");

  const prismd::FleetAlertsReport crit_report = prismd::EvaluateFleetAlerts(
      store, snapshots, relays, broken_ledger, anchors);
  Require(crit_report.status == "critical",
          "critical alert must override warning and info status");
  Require(crit_report.critical_count == 1,
          "expected 1 critical alert (AUDIT_CHAIN_BROKEN)");
  Require(crit_report.warning_count == 4,
          "expected 4 warning alerts preserved alongside critical");
  Require(crit_report.info_count == 1,
          "expected 1 info alert preserved alongside critical");
  Require(crit_report.total_alerts == 6, "expected 6 total alerts");
  Require(CountAlerts(crit_report, "critical", "AUDIT_CHAIN_BROKEN", "") == 1,
          "AUDIT_CHAIN_BROKEN must be emitted with empty profile_id");
  Require(crit_report.alerts[0].code == "AUDIT_CHAIN_BROKEN" &&
              crit_report.alerts[0].severity == "critical",
          "AUDIT_CHAIN_BROKEN should be emitted first");
}

void TestJsonEscapingExhaustive() {
  // 1. ProfileActivityToJson escaping across all string fields including NUL
  //    and control characters 0x00..0x1f plus UTF-8 pass-through.
  prismd::ProfileActivityReport act{};
  act.profile_id = std::string("id\"\x5c\x00\x01\x1f", 7);
  act.profile_name = "Name\b\f\n\r\t ~UTF8-\xC3\xA9";
  act.total_matching_events = 2;
  act.returned_events = 1;
  act.limit = 25;
  act.last_event_at = "2026-12-08\"T00:00:00Z";

  prismd::ProfileActivityEvent ev{};
  ev.timestamp = "ts\t\\1";
  ev.event_type = std::string("ev\x00\x0b\"type", 9);
  ev.detail = "line1\r\nline2\b\f\\end";
  ev.hash_prefix = "deadbeef\"\\01";
  act.events.push_back(ev);

  const std::string expected_act_json =
      "{\"profile_id\":\"id\\\"\\\\\\u0000\\u0001\\u001f\","
      "\"profile_name\":\"Name\\b\\f\\n\\r\\t ~UTF8-\xC3\xA9\","
      "\"total_matching_events\":2,"
      "\"returned_events\":1,"
      "\"limit\":25,"
      "\"last_event_at\":\"2026-12-08\\\"T00:00:00Z\","
      "\"events\":[{"
      "\"timestamp\":\"ts\\t\\\\1\","
      "\"event_type\":\"ev\\u0000\\u000b\\\"type\","
      "\"detail\":\"line1\\r\\nline2\\b\\f\\\\end\","
      "\"hash_prefix\":\"deadbeef\\\"\\\\01\"}]}";

  Require(prismd::ProfileActivityToJson(act) == expected_act_json,
          "ProfileActivityToJson failed exhaustive escaping check");

  // 2. FleetAlertsToJson escaping across all string fields including NUL and
  //    control characters.
  prismd::FleetAlertsReport flt{};
  flt.status = "warn\"\\ing";
  flt.total_alerts = 1;
  flt.critical_count = 0;
  flt.warning_count = 1;
  flt.info_count = 0;

  prismd::FleetAlertItem item{};
  item.severity = "warn\ting";
  item.code = "CODE\"\\1";
  item.message = std::string("msg\b\f\n\r\t\x00\x1b\x1f", 11);
  item.profile_id = "prof\"\\\n\x07";
  flt.alerts.push_back(item);

  const std::string expected_flt_json =
      "{\"status\":\"warn\\\"\\\\ing\","
      "\"total_alerts\":1,"
      "\"critical_count\":0,"
      "\"warning_count\":1,"
      "\"info_count\":0,"
      "\"alerts\":[{"
      "\"severity\":\"warn\\ting\","
      "\"code\":\"CODE\\\"\\\\1\","
      "\"message\":\"msg\\b\\f\\n\\r\\t\\u0000\\u001b\\u001f\","
      "\"profile_id\":\"prof\\\"\\\\\\n\\u0007\"}]}";

  Require(prismd::FleetAlertsToJson(flt) == expected_flt_json,
          "FleetAlertsToJson failed exhaustive escaping check");

  // 3. End-to-end escaping of special characters inside an unknown anchor_id
  //    propagated into FleetAlertsReport::message.
  ScopedTempDir temp_dir("anchor_escape");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-valid-01", "windows", "GPU", "UTC"},
  };

  const prismd::ProfileRecord special =
      store.CreateProfile("SpecialAnchor", "anc\"\\bad\n1", "chromium");
  Require(snapshots.CreateSnapshot(special, "snap-1").has_value(),
          "snapshot for special-anchor profile should succeed");

  const prismd::FleetAlertsReport special_report =
      prismd::EvaluateFleetAlerts(store, snapshots, relays, ledger, anchors);
  Require(special_report.warning_count == 1 && special_report.total_alerts == 1,
          "special anchor should emit exactly 1 UNKNOWN_ANCHOR alert");
  const std::string special_json = prismd::FleetAlertsToJson(special_report);
  Require(
      special_json.find(
          R"("message":"Profile references an unknown hardware anchor: anc\"\\bad\n1")") !=
          std::string::npos,
      "end-to-end FleetAlertsToJson must escape special chars in anchor_id");
}

void TestDeterminismAcrossRepeatedAndReloadedEvaluations() {
  ScopedTempDir temp_dir("determinism");
  const std::filesystem::path profiles_dir = temp_dir.path / "profiles";
  const std::filesystem::path snapshots_dir = temp_dir.path / "snapshots";
  const std::filesystem::path audit_dir = temp_dir.path / "audit";

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
      {"anc-mac-01", "macos", "Apple M3 Max", "UTC"},
  };

  prismd::ProfileRecord p1{};
  {
    prismd::ProfileStore store(profiles_dir);
    prismd::SnapshotStore snapshots(snapshots_dir);
    prismd::AuditLedger ledger(audit_dir);

    p1 = store.CreateProfile("DetOne", "anc-win-01", "chromium");
    const prismd::ProfileRecord p2 =
        store.CreateProfile("DetTwo", "anc-unknown-77", "gecko");
    Require(snapshots.CreateSnapshot(p1, "snap-det-1").has_value(),
            "DetOne snapshot should succeed");

    (void)ledger.Append("profile.create", "created " + p1.id);
    (void)ledger.Append("profile.create", "created " + p2.id);
    (void)ledger.Append("profile.launch", "launched " + p1.id);
    (void)ledger.Append("profile.sync", "synced " + p1.id);
  }

  prismd::ProfileStore store_a(profiles_dir);
  prismd::SnapshotStore snapshots_a(snapshots_dir);
  prismd::AuditLedger ledger_a(audit_dir);
  prismd::ProxyRelayManager relays;
  RelayGuard relay_guard{relays};

  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = "prof-det-orphan";
  orphan_cfg.upstream_scheme = "http";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 18110;
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "orphan relay start should succeed");

  // Activity determinism across repeated evaluations and reloaded ledger.
  const prismd::ProfileActivityReport act_baseline =
      prismd::BuildProfileActivityReport(p1, ledger_a, 2);
  const std::string act_json_baseline =
      prismd::ProfileActivityToJson(act_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::ProfileActivityReport act_again =
        prismd::BuildProfileActivityReport(p1, ledger_a, 2);
    Require(EqualActivityReports(act_baseline, act_again),
            "repeated BuildProfileActivityReport must be deterministic");
    Require(prismd::ProfileActivityToJson(act_again) == act_json_baseline,
            "repeated ProfileActivityToJson must be byte-for-byte identical");
  }

  prismd::AuditLedger ledger_b(audit_dir);
  const prismd::ProfileActivityReport act_reloaded =
      prismd::BuildProfileActivityReport(p1, ledger_b, 2);
  Require(EqualActivityReports(act_baseline, act_reloaded),
          "reloaded AuditLedger must yield identical ProfileActivityReport");
  Require(prismd::ProfileActivityToJson(act_reloaded) == act_json_baseline,
          "reloaded AuditLedger must yield identical ProfileActivityToJson");

  // Fleet alerts determinism across repeated evaluations and reloaded stores.
  const prismd::FleetAlertsReport flt_baseline = prismd::EvaluateFleetAlerts(
      store_a, snapshots_a, relays, ledger_a, anchors);
  const std::string flt_json_baseline = prismd::FleetAlertsToJson(flt_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::FleetAlertsReport flt_again = prismd::EvaluateFleetAlerts(
        store_a, snapshots_a, relays, ledger_a, anchors);
    Require(EqualFleetReports(flt_baseline, flt_again),
            "repeated EvaluateFleetAlerts must be deterministic");
    Require(prismd::FleetAlertsToJson(flt_again) == flt_json_baseline,
            "repeated FleetAlertsToJson must be byte-for-byte identical");
  }

  prismd::ProfileStore store_b(profiles_dir);
  prismd::SnapshotStore snapshots_b(snapshots_dir);
  const prismd::FleetAlertsReport flt_reloaded = prismd::EvaluateFleetAlerts(
      store_b, snapshots_b, relays, ledger_b, anchors);
  Require(EqualFleetReports(flt_baseline, flt_reloaded),
          "reloaded stores must yield identical FleetAlertsReport");
  Require(prismd::FleetAlertsToJson(flt_reloaded) == flt_json_baseline,
          "reloaded stores must yield identical FleetAlertsToJson");
}

}  // namespace

int main() {
  TestEmptyStoresAndLedgers();
  TestPopulatedProfileActivityBoundariesAndOrdering();
  TestPopulatedFleetAlertsCombinedSeveritiesAndEdgeCases();
  TestJsonEscapingExhaustive();
  TestDeterminismAcrossRepeatedAndReloadedEvaluations();

  std::cout << R"({"suite":"prismd_activity_and_alerts_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
