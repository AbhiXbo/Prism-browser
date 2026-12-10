// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Policy Audit Aggregator
// and Relay Latency & Readiness Summary Evaluator

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "fleet_policy_audit.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "relay_latency_summary.h"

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
           ("prismd_policy_relay_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetPolicyAuditEmptyStore() {
  ScopedTempDir temp_dir("policy_audit_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");

  const prismd::FleetPolicyAudit audit =
      prismd::BuildFleetPolicyAudit(store, anchors);

  Require(audit.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(audit.compliant_profiles == 0,
          "empty store compliant_profiles should be 0");
  Require(audit.non_compliant_profiles == 0,
          "empty store non_compliant_profiles should be 0");
  Require(std::fabs(audit.compliance_pct - 0.0) < 1e-9,
          "empty store compliance_pct should be 0.0");
  Require(audit.total_findings == 0,
          "empty store total_findings should be 0");
  Require(audit.profiles.empty(),
          "empty store profiles list should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"compliant_profiles":0,"non_compliant_profiles":0,"compliance_pct":0.00,"total_findings":0,"profiles":[]})";
  Require(prismd::FleetPolicyAuditToJson(audit) == expected_json,
          "empty FleetPolicyAuditToJson should match canonical JSON");
}

void TestFleetPolicyAuditCompliantProfile() {
  ScopedTempDir temp_dir("policy_audit_compliant");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors should return non-empty anchors");

  bool found_real_anchor = false;
  for (const auto& anchor : anchors) {
    if (anchor.anchor_id == "real-windows11-rtx4070-us") {
      found_real_anchor = true;
      break;
    }
  }
  Require(found_real_anchor,
          "real-windows11-rtx4070-us should exist in built-in samples");

  const prismd::ProfileRecord profile = store.CreateProfile(
      "WinWorkstation", "real-windows11-rtx4070-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");

  const prismd::FleetPolicyAudit audit =
      prismd::BuildFleetPolicyAudit(store, anchors);

  Require(audit.total_profiles == 1,
          "compliant profile total_profiles should be 1");
  Require(audit.compliant_profiles == 1,
          "compliant profile compliant_profiles should be 1");
  Require(audit.non_compliant_profiles == 0,
          "compliant profile non_compliant_profiles should be 0");
  Require(std::fabs(audit.compliance_pct - 100.0) < 1e-9,
          "compliant profile compliance_pct should be 100.0");
  Require(audit.total_findings == 0,
          "compliant profile total_findings should be 0");
  Require(audit.profiles.size() == 1,
          "compliant profile audit entries should have size 1");
  Require(audit.profiles[0].profile_id == profile.id,
          "audit entry profile_id should match created profile");
  Require(audit.profiles[0].name == "WinWorkstation",
          "audit entry name should match created profile");
  Require(audit.profiles[0].compliant,
          "audit entry should be marked compliant");
  Require(audit.profiles[0].finding_count == 0,
          "audit entry finding_count should be 0");
  Require(audit.profiles[0].findings.empty(),
          "audit entry findings should be empty");

  const std::string expected_json =
      std::string(R"({"total_profiles":1,"compliant_profiles":1,"non_compliant_profiles":0,"compliance_pct":100.00,"total_findings":0,"profiles":[{"profile_id":")") +
      profile.id +
      R"(","name":"WinWorkstation","compliant":true,"finding_count":0,"findings":[]}]})";
  Require(prismd::FleetPolicyAuditToJson(audit) == expected_json,
          "compliant FleetPolicyAuditToJson should match canonical JSON");
}

void TestFleetPolicyAuditNonCompliantProfilesAndWalValidation() {
  ScopedTempDir temp_dir("policy_audit_mixed");
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors should return non-empty anchors");

  // Part A: CreateProfile API with compliant, unknown-anchor, and deleted profiles
  {
    prismd::ProfileStore store(temp_dir.path / "api_profiles");
    const prismd::ProfileRecord p_ok = store.CreateProfile(
        "CompliantWin", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord p_bad_anchor = store.CreateProfile(
        "BadAnchorProfile", "nonexistent-anchor-404", "gecko");
    const prismd::ProfileRecord p_deleted = store.CreateProfile(
        "DeletedBad", "missing-anchor", "chromium");
    Require(store.DeleteProfile(p_deleted.id),
            "DeleteProfile should succeed");

    const prismd::FleetPolicyAudit audit =
        prismd::BuildFleetPolicyAudit(store, anchors);

    Require(audit.total_profiles == 2,
            "API store audit total_profiles should be 2 (excluding deleted)");
    Require(audit.compliant_profiles == 1,
            "API store audit compliant_profiles should be 1");
    Require(audit.non_compliant_profiles == 1,
            "API store audit non_compliant_profiles should be 1");
    Require(std::fabs(audit.compliance_pct - 50.0) < 1e-9,
            "API store audit compliance_pct should be 50.0");
    Require(audit.total_findings == 1,
            "API store audit total_findings should be 1");
    Require(audit.profiles.size() == 2,
            "API store audit profiles vector should have size 2");
    Require(audit.profiles[0].profile_id == p_ok.id &&
                audit.profiles[0].compliant &&
                audit.profiles[0].finding_count == 0,
            "first API profile should be compliant");
    Require(audit.profiles[1].profile_id == p_bad_anchor.id &&
                !audit.profiles[1].compliant &&
                audit.profiles[1].finding_count == 1 &&
                audit.profiles[1].findings.size() == 1 &&
                audit.profiles[1].findings[0] ==
                    "Unknown hardware anchor 'nonexistent-anchor-404'",
            "second API profile should report unknown hardware anchor");
  }

  // Part B: WAL-loaded store exercising invalid engine flavor, unknown anchor,
  // blank name, empty anchor, and deleted exclusion in one fleet audit
  {
    const std::filesystem::path wal_dir = temp_dir.path / "wal_profiles";
    std::filesystem::create_directories(wal_dir);
    {
      std::ofstream ofs(wal_dir / "profiles.wal.tsv", std::ios::binary);
      ofs << "prof-ok\tCompliantWin\treal-windows11-rtx4070-us\tchromium\t2026-01-01T00:00:00Z\t0\n";
      ofs << "prof-bad-anchor\tBadAnchorProfile\tnonexistent-anchor-404\tgecko\t2026-01-01T00:00:00Z\t0\n";
      ofs << "prof-bad-engine\tBadEngineAndAnchor\tghost-anchor-999\twebkit\t2026-01-01T00:00:00Z\t0\n";
      ofs << "prof-blank\t   \t\tchromium\t2026-01-01T00:00:00Z\t0\n";
      ofs << "prof-deleted\tDeletedBad\tmissing-anchor\tinvalid-engine\t2026-01-01T00:00:00Z\t1\n";
    }

    prismd::ProfileStore wal_store(wal_dir);
    const prismd::FleetPolicyAudit audit =
        prismd::BuildFleetPolicyAudit(wal_store, anchors);

    Require(audit.total_profiles == 4,
            "WAL mixed audit total_profiles should be 4 (excluding deleted)");
    Require(audit.compliant_profiles == 1,
            "WAL mixed audit compliant_profiles should be 1");
    Require(audit.non_compliant_profiles == 3,
            "WAL mixed audit non_compliant_profiles should be 3");
    Require(std::fabs(audit.compliance_pct - 25.0) < 1e-9,
            "WAL mixed audit compliance_pct should be 25.0");
    Require(audit.total_findings == 5,
            "WAL mixed audit total_findings should be 5");
    Require(audit.profiles.size() == 4,
            "WAL mixed audit profiles vector should have size 4");

    Require(audit.profiles[0].profile_id == "prof-ok" &&
                audit.profiles[0].compliant &&
                audit.profiles[0].finding_count == 0 &&
                audit.profiles[0].findings.empty(),
            "first WAL profile should be compliant with 0 findings");

    Require(audit.profiles[1].profile_id == "prof-bad-anchor" &&
                !audit.profiles[1].compliant &&
                audit.profiles[1].finding_count == 1 &&
                audit.profiles[1].findings.size() == 1 &&
                audit.profiles[1].findings[0] ==
                    "Unknown hardware anchor 'nonexistent-anchor-404'",
            "second WAL profile should report unknown hardware anchor");

    Require(audit.profiles[2].profile_id == "prof-bad-engine" &&
                !audit.profiles[2].compliant &&
                audit.profiles[2].finding_count == 2 &&
                audit.profiles[2].findings.size() == 2 &&
                audit.profiles[2].findings[0] ==
                    "Unsupported engine flavor 'webkit' (expected 'chromium' or 'gecko')" &&
                audit.profiles[2].findings[1] ==
                    "Unknown hardware anchor 'ghost-anchor-999'",
            "third WAL profile should report invalid engine flavor and unknown anchor");

    Require(audit.profiles[3].profile_id == "prof-blank" &&
                !audit.profiles[3].compliant &&
                audit.profiles[3].finding_count == 2 &&
                audit.profiles[3].findings.size() == 2 &&
                audit.profiles[3].findings[0] == "Profile name is empty" &&
                audit.profiles[3].findings[1] == "Hardware anchor is empty",
            "fourth WAL profile should report blank name and empty anchor");

    const std::string expected_json =
        R"json({"total_profiles":4,"compliant_profiles":1,"non_compliant_profiles":3,"compliance_pct":25.00,"total_findings":5,"profiles":[{"profile_id":"prof-ok","name":"CompliantWin","compliant":true,"finding_count":0,"findings":[]},{"profile_id":"prof-bad-anchor","name":"BadAnchorProfile","compliant":false,"finding_count":1,"findings":["Unknown hardware anchor 'nonexistent-anchor-404'"]},{"profile_id":"prof-bad-engine","name":"BadEngineAndAnchor","compliant":false,"finding_count":2,"findings":["Unsupported engine flavor 'webkit' (expected 'chromium' or 'gecko')","Unknown hardware anchor 'ghost-anchor-999'"]},{"profile_id":"prof-blank","name":"   ","compliant":false,"finding_count":2,"findings":["Profile name is empty","Hardware anchor is empty"]}]})json";

    Require(prismd::FleetPolicyAuditToJson(audit) == expected_json,
            "WAL mixed FleetPolicyAuditToJson should match canonical JSON");
  }
}

void TestFleetPolicyAuditToJsonEscapingAndNonFinite() {
  prismd::FleetPolicyAudit custom{};
  custom.total_profiles = 1;
  custom.compliant_profiles = 0;
  custom.non_compliant_profiles = 1;
  custom.compliance_pct = std::numeric_limits<double>::quiet_NaN();
  custom.total_findings = 1;

  prismd::ProfilePolicyAuditEntry entry{};
  entry.profile_id = "id\"\\x";
  entry.name = "N\"\\\b\f\n\r\t";
  entry.name.push_back('\x07');
  entry.compliant = false;
  entry.finding_count = 1;
  entry.findings.push_back("bad\"\\finding\nline2");
  custom.profiles.push_back(entry);

  const std::string expected_json =
      R"({"total_profiles":1,"compliant_profiles":0,"non_compliant_profiles":1,"compliance_pct":0.00,"total_findings":1,"profiles":[{"profile_id":"id\"\\x","name":"N\"\\\b\f\n\r\t\u0007","compliant":false,"finding_count":1,"findings":["bad\"\\finding\nline2"]}]})";
  Require(prismd::FleetPolicyAuditToJson(custom) == expected_json,
          "FleetPolicyAuditToJson must escape special chars and clamp non-finite compliance_pct to 0.00");
}

void TestRelayLatencySummaryEmptyStore() {
  ScopedTempDir temp_dir("relay_latency_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::RelayLatencySummary summary =
      prismd::BuildRelayLatencySummary(store, relays);

  Require(summary.total_configured_relays == 0,
          "empty store total_configured_relays should be 0");
  Require(summary.active_relays == 0,
          "empty store active_relays should be 0");
  Require(summary.inactive_relays == 0,
          "empty store inactive_relays should be 0");
  Require(summary.http_relays == 0,
          "empty store http_relays should be 0");
  Require(summary.socks5_relays == 0,
          "empty store socks5_relays should be 0");
  Require(std::fabs(summary.ready_ratio_pct - 0.0) < 1e-9,
          "empty store ready_ratio_pct should be 0.0");
  Require(summary.relays.empty(),
          "empty store relays list should be empty");

  const std::string expected_json =
      R"({"total_configured_relays":0,"active_relays":0,"inactive_relays":0,"http_relays":0,"socks5_relays":0,"ready_ratio_pct":0.00,"relays":[]})";
  Require(prismd::RelayLatencySummaryToJson(summary) == expected_json,
          "empty RelayLatencySummaryToJson should match canonical JSON");
}

void TestRelayLatencySummaryPopulatedHttpAndSocks5() {
  ScopedTempDir temp_dir("relay_latency_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p_http = store.CreateProfile(
      "HttpRelayProfile", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_socks5 = store.CreateProfile(
      "Socks5RelayProfile", "real-windows11-rtx4070-us", "gecko");
  const prismd::ProfileRecord p_no_relay = store.CreateProfile(
      "NoRelayProfile", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedRelayProfile", "real-windows11-rtx4070-us", "chromium");

  Require(!p_http.id.empty() && !p_socks5.id.empty() &&
              !p_no_relay.id.empty() && !p_deleted.id.empty(),
          "all created profile ids should be non-empty");

  prismd::ProxyRelayConfig http_cfg;
  http_cfg.profile_id = p_http.id;
  http_cfg.upstream_scheme = "http";
  http_cfg.upstream_host = "127.0.0.1";
  http_cfg.upstream_port = 8080;
  Require(relays.StartRelay(http_cfg).has_value(),
          "StartRelay for http profile should succeed");

  prismd::ProxyRelayConfig socks5_cfg;
  socks5_cfg.profile_id = p_socks5.id;
  socks5_cfg.upstream_scheme = "socks5";
  socks5_cfg.upstream_host = "127.0.0.1";
  socks5_cfg.upstream_port = 1080;
  Require(relays.StartRelay(socks5_cfg).has_value(),
          "StartRelay for socks5 profile should succeed");

  prismd::ProxyRelayConfig deleted_cfg;
  deleted_cfg.profile_id = p_deleted.id;
  deleted_cfg.upstream_scheme = "http";
  deleted_cfg.upstream_host = "127.0.0.1";
  deleted_cfg.upstream_port = 8081;
  Require(relays.StartRelay(deleted_cfg).has_value(),
          "StartRelay for deleted profile should succeed");
  Require(store.DeleteProfile(p_deleted.id),
          "DeleteProfile should succeed");

  // Orphan relay not associated with any profile in store should be ignored
  prismd::ProxyRelayConfig orphan_cfg;
  orphan_cfg.profile_id = "orphan-profile-not-in-store";
  orphan_cfg.upstream_scheme = "http";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 8082;
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "StartRelay for orphan profile should succeed");

  const prismd::RelayLatencySummary summary =
      prismd::BuildRelayLatencySummary(store, relays);

  Require(summary.total_configured_relays == 2,
          "populated store total_configured_relays should be 2");
  Require(summary.active_relays == 2,
          "populated store active_relays should be 2");
  Require(summary.inactive_relays == 0,
          "populated store inactive_relays should be 0");
  Require(summary.http_relays == 1,
          "populated store http_relays should be 1");
  Require(summary.socks5_relays == 1,
          "populated store socks5_relays should be 1");
  Require(std::fabs(summary.ready_ratio_pct - 100.0) < 1e-9,
          "populated store ready_ratio_pct should be 100.0");
  Require(summary.relays.size() == 2,
          "populated store relays vector should have size 2");
  Require(summary.relays[0].profile_id <= summary.relays[1].profile_id,
          "relays vector should be sorted ascending by profile_id");

  const std::string first_id = summary.relays[0].profile_id;
  const std::string second_id = summary.relays[1].profile_id;
  const std::string first_scheme = (first_id == p_http.id) ? "http" : "socks5";
  const std::string second_scheme =
      (second_id == p_http.id) ? "http" : "socks5";

  Require(summary.relays[0].scheme == first_scheme && summary.relays[0].active,
          "first relay item should match expected scheme and be active");
  Require(summary.relays[1].scheme == second_scheme && summary.relays[1].active,
          "second relay item should match expected scheme and be active");

  const std::string expected_json =
      std::string(R"({"total_configured_relays":2,"active_relays":2,"inactive_relays":0,"http_relays":1,"socks5_relays":1,"ready_ratio_pct":100.00,"relays":[)") +
      R"({"profile_id":")" + first_id + R"(","scheme":")" + first_scheme +
      R"(","active":true},{"profile_id":")" + second_id + R"(","scheme":")" +
      second_scheme + R"(","active":true}]})";
  Require(prismd::RelayLatencySummaryToJson(summary) == expected_json,
          "populated RelayLatencySummaryToJson should match canonical JSON");

  // Stopping the http relay leaves only the socks5 relay configured & active
  Require(relays.StopRelay(p_http.id),
          "StopRelay for http profile should succeed");
  const prismd::RelayLatencySummary after_stop =
      prismd::BuildRelayLatencySummary(store, relays);
  Require(after_stop.total_configured_relays == 1,
          "after stopping http relay, total_configured_relays should be 1");
  Require(after_stop.active_relays == 1,
          "after stopping http relay, active_relays should be 1");
  Require(after_stop.http_relays == 0,
          "after stopping http relay, http_relays should be 0");
  Require(after_stop.socks5_relays == 1,
          "after stopping http relay, socks5_relays should be 1");
  Require(std::fabs(after_stop.ready_ratio_pct - 100.0) < 1e-9,
          "after stopping http relay, ready_ratio_pct should be 100.0");

  relays.StopAll();
}

void TestRelayLatencySummaryToJsonEscapingAndNonFinite() {
  prismd::RelayLatencySummary custom{};
  custom.total_configured_relays = 2;
  custom.active_relays = 1;
  custom.inactive_relays = 1;
  custom.http_relays = 1;
  custom.socks5_relays = 1;
  custom.ready_ratio_pct = std::numeric_limits<double>::infinity();

  prismd::RelayStatusItem item_active{};
  item_active.profile_id = "p\"\\\b\f\n\r\t";
  item_active.profile_id.push_back('\x07');
  item_active.scheme = "http";
  item_active.active = true;

  prismd::RelayStatusItem item_inactive{};
  item_inactive.profile_id = "p2";
  item_inactive.scheme = "socks5\"\\x";
  item_inactive.active = false;

  custom.relays.push_back(item_active);
  custom.relays.push_back(item_inactive);

  const std::string expected_json =
      R"({"total_configured_relays":2,"active_relays":1,"inactive_relays":1,"http_relays":1,"socks5_relays":1,"ready_ratio_pct":0.00,"relays":[{"profile_id":"p\"\\\b\f\n\r\t\u0007","scheme":"http","active":true},{"profile_id":"p2","scheme":"socks5\"\\x","active":false}]})";
  Require(prismd::RelayLatencySummaryToJson(custom) == expected_json,
          "RelayLatencySummaryToJson must escape special chars and clamp non-finite ready_ratio_pct to 0.00");
}

}  // namespace

int main() {
  TestFleetPolicyAuditEmptyStore();
  TestFleetPolicyAuditCompliantProfile();
  TestFleetPolicyAuditNonCompliantProfilesAndWalValidation();
  TestFleetPolicyAuditToJsonEscapingAndNonFinite();

  TestRelayLatencySummaryEmptyStore();
  TestRelayLatencySummaryPopulatedHttpAndSocks5();
  TestRelayLatencySummaryToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_policy_audit_and_relay_latency","status":"PASS"})"
            << "\n";
  return 0;
}
