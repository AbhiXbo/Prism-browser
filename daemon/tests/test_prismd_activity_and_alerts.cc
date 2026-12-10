// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Profile Activity Report and Fleet Alerts
// Evaluator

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
           ("prismd_activity_alerts_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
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

bool HasAlert(const prismd::FleetAlertsReport& report,
              const std::string& severity,
              const std::string& code,
              const std::string& profile_id) {
  for (const prismd::FleetAlertItem& item : report.alerts) {
    if (item.severity == severity && item.code == code &&
        item.profile_id == profile_id) {
      return true;
    }
  }
  return false;
}

void TestProfileActivityFilteringOrderingAndHashPrefix() {
  ScopedTempDir temp_dir("activity_filter");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  prismd::ProfileRecord target{};
  target.id = "prof-alpha-001";
  target.name = "Alpha Workspace";

  const prismd::AuditEntry e1 =
      ledger.Append("profile.create", "created prof-alpha-001 with anc-win-01");
  (void)ledger.Append("profile.create", "created prof-beta-002 with anc-mac-01");
  const prismd::AuditEntry e3 =
      ledger.Append("profile.launch", "launched prof-alpha-001");
  (void)ledger.Append("system.health", "periodic health check ok");
  const prismd::AuditEntry e5 =
      ledger.Append("custom.prof-alpha-001.sync", "synced bookmarks");

  const prismd::ProfileActivityReport report =
      prismd::BuildProfileActivityReport(target, ledger, 50);

  Require(report.profile_id == target.id,
          "profile_id should match requested profile");
  Require(report.profile_name == target.name,
          "profile_name should match requested profile");
  Require(report.limit == 50, "default limit should remain 50");
  Require(report.total_matching_events == 3,
          "total_matching_events should count only matching entries (3)");
  Require(report.returned_events == 3,
          "returned_events should equal 3 when below limit");
  Require(report.events.size() == 3, "events vector size should be 3");
  Require(report.last_event_at == e5.timestamp_utc,
          "last_event_at should match newest matching event timestamp");
  Require(!report.last_event_at.empty(),
          "last_event_at should be non-empty when matches exist");

  // Reverse-chronological order: e5, then e3, then e1.
  Require(report.events[0].event_type == e5.event,
          "first returned event should be newest matching entry (e5)");
  Require(report.events[0].detail == e5.detail,
          "first returned detail should match e5");
  Require(report.events[0].timestamp == e5.timestamp_utc,
          "first returned timestamp should match e5");
  Require(report.events[0].hash_prefix.size() == 16,
          "hash_prefix should be exactly 16 chars for SHA-256 hex hash");
  Require(report.events[0].hash_prefix == e5.hash.substr(0, 16),
          "first hash_prefix should match first 16 chars of e5 hash");

  Require(report.events[1].event_type == e3.event,
          "second returned event should be middle matching entry (e3)");
  Require(report.events[1].detail == e3.detail,
          "second returned detail should match e3");
  Require(report.events[1].hash_prefix == e3.hash.substr(0, 16),
          "second hash_prefix should match first 16 chars of e3 hash");

  Require(report.events[2].event_type == e1.event,
          "third returned event should be oldest matching entry (e1)");
  Require(report.events[2].detail == e1.detail,
          "third returned detail should match e1");
  Require(report.events[2].hash_prefix == e1.hash.substr(0, 16),
          "third hash_prefix should match first 16 chars of e1 hash");

  const std::string json = prismd::ProfileActivityToJson(report);
  const std::string expected_json =
      "{\"profile_id\":\"prof-alpha-001\","
      "\"profile_name\":\"Alpha Workspace\","
      "\"total_matching_events\":3,"
      "\"returned_events\":3,"
      "\"limit\":50,"
      "\"last_event_at\":\"" +
      report.last_event_at +
      "\",\"events\":["
      "{\"timestamp\":\"" +
      e5.timestamp_utc +
      "\",\"event_type\":\"custom.prof-alpha-001.sync\","
      "\"detail\":\"synced bookmarks\","
      "\"hash_prefix\":\"" +
      e5.hash.substr(0, 16) +
      "\"},"
      "{\"timestamp\":\"" +
      e3.timestamp_utc +
      "\",\"event_type\":\"profile.launch\","
      "\"detail\":\"launched prof-alpha-001\","
      "\"hash_prefix\":\"" +
      e3.hash.substr(0, 16) +
      "\"},"
      "{\"timestamp\":\"" +
      e1.timestamp_utc +
      "\",\"event_type\":\"profile.create\","
      "\"detail\":\"created prof-alpha-001 with anc-win-01\","
      "\"hash_prefix\":\"" +
      e1.hash.substr(0, 16) + "\"}]}";

  Require(json == expected_json,
          "populated ProfileActivityToJson should match canonical JSON");
}

void TestProfileActivityLimitClampingAndEmptyCases() {
  ScopedTempDir temp_dir("activity_limits");
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  prismd::ProfileRecord target{};
  target.id = "prof-clamp-007";
  target.name = "Clamp Profile";

  (void)ledger.Append("profile.step", "step 1 for prof-clamp-007");
  (void)ledger.Append("profile.step", "step 2 for prof-clamp-007");
  const prismd::AuditEntry newest =
      ledger.Append("profile.step", "step 3 for prof-clamp-007");

  // Limit 0 must clamp to 1.
  const prismd::ProfileActivityReport clamped_low =
      prismd::BuildProfileActivityReport(target, ledger, 0);
  Require(clamped_low.limit == 1, "limit 0 should clamp to 1");
  Require(clamped_low.total_matching_events == 3,
          "clamped low report should still count all 3 matching events");
  Require(clamped_low.returned_events == 1,
          "clamped low report should return 1 event");
  Require(clamped_low.events.size() == 1,
          "clamped low events size should be 1");
  Require(clamped_low.events[0].detail == newest.detail,
          "clamped low report should return only the newest event");
  Require(clamped_low.last_event_at == newest.timestamp_utc,
          "clamped low last_event_at should equal newest timestamp");

  // Limit 9999 must clamp to 500.
  const prismd::ProfileActivityReport clamped_high =
      prismd::BuildProfileActivityReport(target, ledger, 9999);
  Require(clamped_high.limit == 500, "limit 9999 should clamp to 500");
  Require(clamped_high.total_matching_events == 3,
          "clamped high report should count all 3 matching events");
  Require(clamped_high.returned_events == 3,
          "clamped high report should return all 3 events");

  // Unmatched profile returns 0 events and empty last_event_at.
  prismd::ProfileRecord missing{};
  missing.id = "prof-nonexistent";
  missing.name = "Ghost";
  const prismd::ProfileActivityReport empty_match =
      prismd::BuildProfileActivityReport(missing, ledger, 25);
  Require(empty_match.total_matching_events == 0,
          "unmatched profile total_matching_events should be 0");
  Require(empty_match.returned_events == 0,
          "unmatched profile returned_events should be 0");
  Require(empty_match.last_event_at.empty(),
          "unmatched profile last_event_at should be empty");
  Require(empty_match.events.empty(),
          "unmatched profile events should be empty");

  // Empty profile ID short-circuits safely.
  prismd::ProfileRecord empty_id{};
  empty_id.id = "";
  empty_id.name = "Unnamed";
  const prismd::ProfileActivityReport empty_id_report =
      prismd::BuildProfileActivityReport(empty_id, ledger, 0);
  Require(empty_id_report.limit == 1,
          "empty profile ID should still clamp limit 0 to 1");
  Require(empty_id_report.total_matching_events == 0,
          "empty profile ID should match 0 events");
  Require(empty_id_report.events.empty(),
          "empty profile ID should return empty events");
}

void TestProfileActivityToJsonEscaping() {
  prismd::ProfileActivityReport custom{};
  custom.profile_id = "prof\"\\1";
  custom.profile_name = "Name\n\t\r\b\f";
  custom.profile_name.push_back('\x07');
  custom.total_matching_events = 1;
  custom.returned_events = 1;
  custom.limit = 10;
  custom.last_event_at = "2026-12-07T00:00:00Z";
  custom.events.push_back(prismd::ProfileActivityEvent{
      "2026-12-07T00:00:00Z",
      "event\"type",
      "detail\\line\nnext",
      "0123456789abcdef",
  });

  Require(
      prismd::ProfileActivityToJson(custom) ==
          R"({"profile_id":"prof\"\\1","profile_name":"Name\n\t\r\b\f\u0007","total_matching_events":1,"returned_events":1,"limit":10,"last_event_at":"2026-12-07T00:00:00Z","events":[{"timestamp":"2026-12-07T00:00:00Z","event_type":"event\"type","detail":"detail\\line\nnext","hash_prefix":"0123456789abcdef"}]})",
      "ProfileActivityToJson must escape quotes, backslashes, and control "
      "chars");
}

void TestFleetAlertsCleanAnchoredProfileWithSnapshot() {
  ScopedTempDir temp_dir("alerts_clean");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
  };

  const prismd::ProfileRecord profile =
      store.CreateProfile("CleanProfile", "anc-win-01", "chromium");
  Require(snapshots.CreateSnapshot(profile, "baseline").has_value(),
          "baseline snapshot creation should succeed");
  (void)ledger.Append("profile.create", "created " + profile.id);

  // Deleted profile with bad anchor and no snapshots must be ignored.
  const prismd::ProfileRecord deleted_profile =
      store.CreateProfile("DeletedProfile", "anc-deleted-bad", "gecko");
  Require(store.DeleteProfile(deleted_profile.id),
          "DeleteProfile should succeed");

  const prismd::FleetAlertsReport report =
      prismd::EvaluateFleetAlerts(store, snapshots, relays, ledger, anchors);

  Require(report.status == "ok", "clean fleet status should be ok");
  Require(report.total_alerts == 0, "clean fleet should have 0 total alerts");
  Require(report.critical_count == 0, "clean fleet critical_count should be 0");
  Require(report.warning_count == 0, "clean fleet warning_count should be 0");
  Require(report.info_count == 0, "clean fleet info_count should be 0");
  Require(report.alerts.empty(), "clean fleet alerts vector should be empty");
  Require(
      prismd::FleetAlertsToJson(report) ==
          R"({"status":"ok","total_alerts":0,"critical_count":0,"warning_count":0,"info_count":0,"alerts":[]})",
      "clean FleetAlertsToJson should match canonical JSON");
}

void TestFleetAlertsUnknownAnchorAndNoSnapshots() {
  ScopedTempDir temp_dir("alerts_anchor_snap");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
  };

  // Case 1: Known anchor, no snapshots -> NO_SNAPSHOTS (info), status == "ok".
  const prismd::ProfileRecord no_snap_profile =
      store.CreateProfile("NoSnap", "anc-win-01", "chromium");

  const prismd::FleetAlertsReport info_only =
      prismd::EvaluateFleetAlerts(store, snapshots, relays, ledger, anchors);

  Require(info_only.status == "ok",
          "info-only alerts should keep fleet status at ok");
  Require(info_only.total_alerts == 1,
          "no-snapshot profile should emit 1 alert");
  Require(info_only.critical_count == 0, "info-only critical_count should be 0");
  Require(info_only.warning_count == 0, "info-only warning_count should be 0");
  Require(info_only.info_count == 1, "info-only info_count should be 1");
  Require(HasAlert(info_only, "info", "NO_SNAPSHOTS", no_snap_profile.id),
          "NO_SNAPSHOTS info alert should reference profile_id");

  // Case 2: Unknown anchor with snapshot -> UNKNOWN_ANCHOR (warning),
  // status == "warning".
  const prismd::ProfileRecord bad_anchor_profile =
      store.CreateProfile("BadAnchor", "anc-unknown-99", "gecko");
  Require(snapshots.CreateSnapshot(bad_anchor_profile, "snap-1").has_value(),
          "snapshot for bad-anchor profile should succeed");

  const prismd::FleetAlertsReport with_warning =
      prismd::EvaluateFleetAlerts(store, snapshots, relays, ledger, anchors);

  Require(with_warning.status == "warning",
          "unknown anchor should elevate fleet status to warning");
  Require(with_warning.total_alerts == 2,
          "expected 2 alerts (NO_SNAPSHOTS + UNKNOWN_ANCHOR)");
  Require(with_warning.critical_count == 0, "critical_count should be 0");
  Require(with_warning.warning_count == 1, "warning_count should be 1");
  Require(with_warning.info_count == 1, "info_count should be 1");
  Require(
      HasAlert(with_warning, "warning", "UNKNOWN_ANCHOR", bad_anchor_profile.id),
      "UNKNOWN_ANCHOR warning should reference bad-anchor profile_id");
  Require(HasAlert(with_warning, "info", "NO_SNAPSHOTS", no_snap_profile.id),
          "NO_SNAPSHOTS info should still be present");
}

void TestFleetAlertsOrphanedRelay() {
  ScopedTempDir temp_dir("alerts_orphan_relay");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
  };

  const prismd::ProfileRecord active =
      store.CreateProfile("ActiveWithRelay", "anc-win-01", "chromium");
  Require(snapshots.CreateSnapshot(active, "snap-1").has_value(),
          "snapshot for active profile should succeed");

  prismd::ProxyRelayConfig active_cfg{};
  active_cfg.profile_id = active.id;
  active_cfg.upstream_scheme = "http";
  active_cfg.upstream_host = "127.0.0.1";
  active_cfg.upstream_port = 18080;
  Require(relays.StartRelay(active_cfg).has_value(),
          "starting relay for active profile should succeed");

  const std::string orphan_id = "prof-orphan-missing-404";
  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = orphan_id;
  orphan_cfg.upstream_scheme = "socks5";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 11080;
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "starting relay for missing profile should succeed");

  const prismd::FleetAlertsReport report =
      prismd::EvaluateFleetAlerts(store, snapshots, relays, ledger, anchors);

  relays.StopAll();

  Require(report.status == "warning",
          "orphaned relay should set fleet status to warning");
  Require(report.total_alerts == 1,
          "only the orphaned relay should generate an alert");
  Require(report.critical_count == 0, "critical_count should be 0");
  Require(report.warning_count == 1, "warning_count should be 1");
  Require(report.info_count == 0, "info_count should be 0");
  Require(HasAlert(report, "warning", "ORPHANED_RELAY", orphan_id),
          "ORPHANED_RELAY warning should reference orphaned profile_id");
}

void TestFleetAlertsTamperedAuditChain() {
  ScopedTempDir temp_dir("alerts_tampered_audit");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  const std::filesystem::path audit_dir = temp_dir.path / "audit";

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
  };

  const prismd::ProfileRecord profile =
      store.CreateProfile("Anchored", "anc-win-01", "chromium");
  Require(snapshots.CreateSnapshot(profile, "snap-1").has_value(),
          "snapshot creation should succeed");

  {
    prismd::AuditLedger writer(audit_dir);
    (void)writer.Append("profile.create", "created " + profile.id);
    (void)writer.Append("profile.launch", "launched " + profile.id);
    Require(writer.VerifyChain(), "untampered audit chain should verify");
  }

  // Tamper with the persisted audit ledger log without recomputing hashes.
  const std::filesystem::path log_path = audit_dir / "audit_ledger.log";
  std::string raw = ReadFileText(log_path);
  const std::size_t pos = raw.find("launched ");
  Require(pos != std::string::npos,
          "expected persisted audit entry detail in audit_ledger.log");
  raw.replace(pos, 8, "TAMPERED");
  WriteFileText(log_path, raw);

  prismd::AuditLedger tampered_ledger(audit_dir);
  Require(!tampered_ledger.VerifyChain(),
          "tampered audit ledger should fail VerifyChain()");

  const prismd::FleetAlertsReport report = prismd::EvaluateFleetAlerts(
      store, snapshots, relays, tampered_ledger, anchors);

  Require(report.status == "critical",
          "tampered audit chain should set fleet status to critical");
  Require(report.total_alerts == 1,
          "tampered audit chain on clean fleet should produce 1 alert");
  Require(report.critical_count == 1, "critical_count should be 1");
  Require(report.warning_count == 0, "warning_count should be 0");
  Require(report.info_count == 0, "info_count should be 0");
  Require(HasAlert(report, "critical", "AUDIT_CHAIN_BROKEN", ""),
          "AUDIT_CHAIN_BROKEN critical alert should have empty profile_id");

  const std::string json = prismd::FleetAlertsToJson(report);
  Require(
      json ==
          R"({"status":"critical","total_alerts":1,"critical_count":1,"warning_count":0,"info_count":0,"alerts":[{"severity":"critical","code":"AUDIT_CHAIN_BROKEN","message":"Audit ledger hash chain verification failed.","profile_id":""}]})",
      "critical FleetAlertsToJson should match canonical JSON");
}

void TestFleetAlertsToJsonEscaping() {
  prismd::FleetAlertsReport custom{};
  custom.status = "critical";
  custom.total_alerts = 2;
  custom.critical_count = 1;
  custom.warning_count = 1;
  custom.info_count = 0;

  std::string msg = "bad \"anchor\" \\\b\f\n\r\t";
  msg.push_back('\x07');

  custom.alerts.push_back(prismd::FleetAlertItem{
      "critical",
      "AUDIT_CHAIN_BROKEN",
      "chain\nbroken",
      "",
  });
  custom.alerts.push_back(prismd::FleetAlertItem{
      "warning",
      "UNKNOWN_ANCHOR",
      msg,
      "prof\"\\9",
  });

  Require(
      prismd::FleetAlertsToJson(custom) ==
          R"({"status":"critical","total_alerts":2,"critical_count":1,"warning_count":1,"info_count":0,"alerts":[{"severity":"critical","code":"AUDIT_CHAIN_BROKEN","message":"chain\nbroken","profile_id":""},{"severity":"warning","code":"UNKNOWN_ANCHOR","message":"bad \"anchor\" \\\b\f\n\r\t\u0007","profile_id":"prof\"\\9"}]})",
      "FleetAlertsToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestProfileActivityFilteringOrderingAndHashPrefix();
  TestProfileActivityLimitClampingAndEmptyCases();
  TestProfileActivityToJsonEscaping();

  TestFleetAlertsCleanAnchoredProfileWithSnapshot();
  TestFleetAlertsUnknownAnchorAndNoSnapshots();
  TestFleetAlertsOrphanedRelay();
  TestFleetAlertsTamperedAuditChain();
  TestFleetAlertsToJsonEscaping();

  std::cout << R"({"suite":"prismd_activity_and_alerts","status":"PASS"})"
            << "\n";
  return 0;
}
