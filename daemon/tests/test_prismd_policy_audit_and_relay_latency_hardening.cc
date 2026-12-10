// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Policy Audit Aggregator
// and Relay Latency & Readiness Summary Evaluator

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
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
           ("prismd_policy_relay_harden_" + suffix + "_" + std::to_string(now));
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

void AssertFleetPolicyAuditInvariants(const prismd::FleetPolicyAudit& audit) {
  Require(audit.compliant_profiles + audit.non_compliant_profiles ==
              audit.total_profiles,
          "compliant + non_compliant must equal total_profiles");
  Require(audit.profiles.size() == audit.total_profiles,
          "profiles vector size must equal total_profiles");
  Require(std::isfinite(audit.compliance_pct),
          "compliance_pct must be finite");
  Require(audit.compliance_pct >= 0.0 && audit.compliance_pct <= 100.0,
          "compliance_pct must be bounded in [0, 100]");

  if (audit.total_profiles == 0) {
    Require(std::fabs(audit.compliance_pct - 0.0) < 1e-9,
            "zero total_profiles must have 0.0 compliance_pct");
    Require(audit.total_findings == 0,
            "zero total_profiles must have 0 total_findings");
  } else {
    const double expected_pct =
        (static_cast<double>(audit.compliant_profiles) * 100.0) /
        static_cast<double>(audit.total_profiles);
    Require(std::fabs(audit.compliance_pct - expected_pct) < 1e-9,
            "compliance_pct must equal compliant / total * 100");
  }

  std::size_t compliant_count = 0;
  std::size_t non_compliant_count = 0;
  std::size_t finding_sum = 0;
  for (const auto& entry : audit.profiles) {
    Require(entry.finding_count == entry.findings.size(),
            "entry finding_count must match findings.size()");
    Require(entry.compliant == entry.findings.empty(),
            "entry compliant flag must equal findings.empty()");
    if (entry.compliant) {
      ++compliant_count;
    } else {
      ++non_compliant_count;
    }
    finding_sum += entry.finding_count;
  }

  Require(compliant_count == audit.compliant_profiles,
          "counted compliant profiles must match compliant_profiles");
  Require(non_compliant_count == audit.non_compliant_profiles,
          "counted non-compliant profiles must match non_compliant_profiles");
  Require(finding_sum == audit.total_findings,
          "sum of entry finding_count must match total_findings");
}

void AssertRelayLatencySummaryInvariants(
    const prismd::RelayLatencySummary& summary) {
  Require(summary.active_relays + summary.inactive_relays ==
              summary.total_configured_relays,
          "active + inactive relays must equal total_configured_relays");
  Require(summary.http_relays + summary.socks5_relays <=
              summary.total_configured_relays,
          "http + socks5 relays must not exceed total_configured_relays");
  Require(summary.relays.size() == summary.total_configured_relays,
          "relays vector size must equal total_configured_relays");
  Require(std::isfinite(summary.ready_ratio_pct),
          "ready_ratio_pct must be finite");
  Require(summary.ready_ratio_pct >= 0.0 && summary.ready_ratio_pct <= 100.0,
          "ready_ratio_pct must be bounded in [0, 100]");

  if (summary.total_configured_relays == 0) {
    Require(std::fabs(summary.ready_ratio_pct - 0.0) < 1e-9,
            "zero configured relays must have 0.0 ready_ratio_pct");
  } else {
    const double expected_ratio =
        100.0 * static_cast<double>(summary.active_relays) /
        static_cast<double>(summary.total_configured_relays);
    Require(std::fabs(summary.ready_ratio_pct - expected_ratio) < 1e-9,
            "ready_ratio_pct must equal active / total * 100");
  }

  std::size_t counted_active = 0;
  std::size_t counted_inactive = 0;
  std::size_t counted_http = 0;
  std::size_t counted_socks5 = 0;
  for (std::size_t i = 0; i < summary.relays.size(); ++i) {
    const auto& item = summary.relays[i];
    Require(!item.profile_id.empty(),
            "relay item profile_id must be non-empty");
    Require(item.scheme != "direct",
            "direct scheme must not appear in configured relay items");
    if (item.active) {
      ++counted_active;
    } else {
      ++counted_inactive;
    }
    if (item.scheme == "http" || item.scheme == "https") {
      ++counted_http;
    } else if (item.scheme == "socks5" || item.scheme == "socks5h") {
      ++counted_socks5;
    }
    if (i > 0) {
      const auto& prev = summary.relays[i - 1];
      Require(prev.profile_id < item.profile_id ||
                  (prev.profile_id == item.profile_id &&
                   prev.scheme <= item.scheme),
              "relays vector must be sorted ascending by profile_id, scheme");
    }
  }

  Require(counted_active == summary.active_relays,
          "counted active items must match active_relays");
  Require(counted_inactive == summary.inactive_relays,
          "counted inactive items must match inactive_relays");
  Require(counted_http == summary.http_relays,
          "counted http items must match http_relays");
  Require(counted_socks5 == summary.socks5_relays,
          "counted socks5 items must match socks5_relays");
}

prismd::AnchorSummary MakeAnchor(const std::string& id) {
  prismd::AnchorSummary a{};
  a.anchor_id = id;
  return a;
}

void TestEmptyStores() {
  ScopedTempDir temp_dir("empty_stores");
  prismd::ProfileStore empty_store(temp_dir.path / "empty_profiles");
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const std::vector<prismd::AnchorSummary> builtin_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");

  // FleetPolicyAudit with empty store + empty anchors
  {
    const prismd::FleetPolicyAudit audit =
        prismd::BuildFleetPolicyAudit(empty_store, empty_anchors);
    AssertFleetPolicyAuditInvariants(audit);
    Require(audit.total_profiles == 0,
            "empty store + empty anchors total_profiles must be 0");
    const std::string json = prismd::FleetPolicyAuditToJson(audit);
    Require(!HasRawControlChar(json),
            "empty FleetPolicyAudit JSON must not contain raw control bytes");
    Require(
        json ==
            R"({"total_profiles":0,"compliant_profiles":0,"non_compliant_profiles":0,"compliance_pct":0.00,"total_findings":0,"profiles":[]})",
        "empty FleetPolicyAudit JSON must match canonical schema");
  }

  // FleetPolicyAudit with empty store + built-in anchors
  {
    const prismd::FleetPolicyAudit audit =
        prismd::BuildFleetPolicyAudit(empty_store, builtin_anchors);
    AssertFleetPolicyAuditInvariants(audit);
    Require(audit.total_profiles == 0,
            "empty store + builtin anchors total_profiles must be 0");
  }

  // FleetPolicyAudit where all profiles have been deleted
  {
    prismd::ProfileStore deleted_only(temp_dir.path / "deleted_only");
    const auto p1 = deleted_only.CreateProfile("Ghost1", "missing-1", "chromium");
    const auto p2 = deleted_only.CreateProfile("Ghost2", "missing-2", "gecko");
    Require(deleted_only.DeleteProfile(p1.id) &&
                deleted_only.DeleteProfile(p2.id),
            "deleting all profiles should succeed");
    const prismd::FleetPolicyAudit audit =
        prismd::BuildFleetPolicyAudit(deleted_only, builtin_anchors);
    AssertFleetPolicyAuditInvariants(audit);
    Require(audit.total_profiles == 0 && audit.total_findings == 0,
            "all-deleted store must report 0 profiles and 0 findings");
  }

  // RelayLatencySummary with empty store + empty relay manager
  {
    prismd::ProxyRelayManager relays;
    const prismd::RelayLatencySummary summary =
        prismd::BuildRelayLatencySummary(empty_store, relays);
    AssertRelayLatencySummaryInvariants(summary);
    Require(summary.total_configured_relays == 0,
            "empty store + empty relays must have 0 configured relays");
    const std::string json = prismd::RelayLatencySummaryToJson(summary);
    Require(!HasRawControlChar(json),
            "empty RelayLatencySummary JSON must not contain raw control bytes");
    Require(
        json ==
            R"({"total_configured_relays":0,"active_relays":0,"inactive_relays":0,"http_relays":0,"socks5_relays":0,"ready_ratio_pct":0.00,"relays":[]})",
        "empty RelayLatencySummary JSON must match canonical schema");
  }

  // RelayLatencySummary with empty store + orphan active relay
  {
    prismd::ProxyRelayManager relays;
    prismd::ProxyRelayConfig orphan{};
    orphan.profile_id = "orphan-no-profile";
    orphan.upstream_scheme = "http";
    orphan.upstream_host = "127.0.0.1";
    orphan.upstream_port = 8080;
    Require(relays.StartRelay(orphan).has_value(),
            "StartRelay for orphan should succeed");

    const prismd::RelayLatencySummary summary =
        prismd::BuildRelayLatencySummary(empty_store, relays);
    AssertRelayLatencySummaryInvariants(summary);
    Require(summary.total_configured_relays == 0,
            "orphan relay without matching store profile must be ignored");
    relays.StopAll();
  }
}

void TestPopulatedFleetPolicyAuditHardening() {
  ScopedTempDir temp_dir("populated_policy");

  // Custom anchor catalog including duplicate IDs and an empty anchor_id
  // (empty anchor_id must not validate profiles with empty anchor_id)
  const std::vector<prismd::AnchorSummary> custom_anchors = {
      MakeAnchor(""),
      MakeAnchor("anchor-win11"),
      MakeAnchor("anchor-win11"),
      MakeAnchor("anchor-mac14"),
  };

  const std::filesystem::path wal_dir = temp_dir.path / "wal_store";
  std::filesystem::create_directories(wal_dir);
  {
    std::ofstream ofs(wal_dir / "profiles.wal.tsv", std::ios::binary);
    ofs << "p-01\tWinChrome\tanchor-win11\tchromium\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-02\tMacGecko\tanchor-mac14\tgecko\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-03\tUpperCaseEngine\tanchor-win11\tChromium\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-04\t   \tanchor-mac14\tgecko\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-05\tEmptyAnchor\t\tchromium\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-06\t   \tunknown-anchor\twebkit\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-07\tDeletedBad\tmissing-anchor\tinvalid\t2026-01-01T00:00:00Z\t1\n";
  }

  prismd::ProfileStore store(wal_dir);
  const prismd::FleetPolicyAudit audit =
      prismd::BuildFleetPolicyAudit(store, custom_anchors);
  AssertFleetPolicyAuditInvariants(audit);

  Require(audit.total_profiles == 6,
          "populated WAL audit must include 6 active profiles");
  Require(audit.compliant_profiles == 2,
          "populated WAL audit must have 2 compliant profiles");
  Require(audit.non_compliant_profiles == 4,
          "populated WAL audit must have 4 non-compliant profiles");
  Require(std::fabs(audit.compliance_pct - (200.0 / 6.0)) < 1e-9,
          "compliance_pct must equal 2/6 * 100");
  Require(audit.total_findings == 6,
          "total_findings must be 1+1+1+3 = 6");

  Require(audit.profiles[0].profile_id == "p-01" && audit.profiles[0].compliant,
          "p-01 must be compliant");
  Require(audit.profiles[1].profile_id == "p-02" && audit.profiles[1].compliant,
          "p-02 must be compliant");
  Require(audit.profiles[2].profile_id == "p-03" &&
              !audit.profiles[2].compliant &&
              audit.profiles[2].finding_count == 1 &&
              audit.profiles[2].findings[0] ==
                  "Unsupported engine flavor 'Chromium' (expected 'chromium' or 'gecko')",
          "p-03 must reject case-mismatched engine flavor");
  Require(audit.profiles[3].profile_id == "p-04" &&
              !audit.profiles[3].compliant &&
              audit.profiles[3].finding_count == 1 &&
              audit.profiles[3].findings[0] == "Profile name is empty",
          "p-04 must reject whitespace-only name");
  Require(audit.profiles[4].profile_id == "p-05" &&
              !audit.profiles[4].compliant &&
              audit.profiles[4].finding_count == 1 &&
              audit.profiles[4].findings[0] == "Hardware anchor is empty",
          "p-05 must reject empty anchor even when catalog has empty anchor_id");
  Require(audit.profiles[5].profile_id == "p-06" &&
              !audit.profiles[5].compliant &&
              audit.profiles[5].finding_count == 3 &&
              audit.profiles[5].findings[0] == "Profile name is empty" &&
              audit.profiles[5].findings[1] ==
                  "Unsupported engine flavor 'webkit' (expected 'chromium' or 'gecko')" &&
              audit.profiles[5].findings[2] ==
                  "Unknown hardware anchor 'unknown-anchor'",
          "p-06 must accumulate all 3 findings in deterministic rule order");

  const std::string json = prismd::FleetPolicyAuditToJson(audit);
  Require(!HasRawControlChar(json),
          "populated FleetPolicyAudit JSON must not contain raw control bytes");
  Require(json.find("\"compliance_pct\":33.33") != std::string::npos,
          "2/6 compliance_pct must format to 33.33");
  Require(json.find("p-07") == std::string::npos,
          "deleted profile p-07 must not appear in audit JSON");
}

void TestPopulatedRelayLatencyAndBoundedStats() {
  ScopedTempDir temp_dir("populated_relays");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const auto p_http_a = store.CreateProfile(
      "HttpA", "real-windows11-rtx4070-us", "chromium");
  const auto p_http_b = store.CreateProfile(
      "HttpB", "real-windows11-rtx4070-us", "gecko");
  const auto p_socks = store.CreateProfile(
      "SocksC", "real-windows11-rtx4070-us", "chromium");
  const auto p_no_relay = store.CreateProfile(
      "NoRelayD", "real-windows11-rtx4070-us", "chromium");
  const auto p_deleted = store.CreateProfile(
      "DeletedE", "real-windows11-rtx4070-us", "gecko");
  Require(!p_http_a.id.empty() && !p_http_b.id.empty() && !p_socks.id.empty() &&
              !p_no_relay.id.empty() && !p_deleted.id.empty(),
          "all created profile IDs must be non-empty");

  auto start = [&](const std::string& pid, const std::string& scheme,
                   uint16_t port) {
    prismd::ProxyRelayConfig cfg{};
    cfg.profile_id = pid;
    cfg.upstream_scheme = scheme;
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = port;
    Require(relays.StartRelay(cfg).has_value(), "StartRelay should succeed");
  };

  start(p_http_a.id, "http", 18080);
  start(p_http_b.id, "http", 18081);
  start(p_socks.id, "socks5", 11080);
  start(p_deleted.id, "http", 18082);
  start("orphan-relay-id", "socks5", 11081);
  Require(store.DeleteProfile(p_deleted.id),
          "DeleteProfile should succeed for deleted relay profile");

  // Full 3 active relays (2 http, 1 socks5)
  const prismd::RelayLatencySummary full =
      prismd::BuildRelayLatencySummary(store, relays);
  AssertRelayLatencySummaryInvariants(full);
  Require(full.total_configured_relays == 3,
          "full summary total_configured_relays must be 3");
  Require(full.active_relays == 3 && full.inactive_relays == 0,
          "full summary must have 3 active, 0 inactive");
  Require(full.http_relays == 2 && full.socks5_relays == 1,
          "full summary must have 2 http and 1 socks5");
  Require(std::fabs(full.ready_ratio_pct - 100.0) < 1e-9,
          "full summary ready_ratio_pct must be 100.0");

  const std::string full_json = prismd::RelayLatencySummaryToJson(full);
  Require(!HasRawControlChar(full_json),
          "populated RelayLatencySummary JSON must have no raw control bytes");
  Require(full_json.find(p_deleted.id) == std::string::npos,
          "deleted profile must not appear in RelayLatencySummary JSON");
  Require(full_json.find("orphan-relay-id") == std::string::npos,
          "orphan relay must not appear in RelayLatencySummary JSON");
  Require(full_json.find(p_no_relay.id) == std::string::npos,
          "profile without relay must not appear in RelayLatencySummary JSON");

  // Step down relays one by one and verify bounded invariants at every step
  Require(relays.StopRelay(p_http_a.id), "StopRelay(p_http_a) should succeed");
  const prismd::RelayLatencySummary two =
      prismd::BuildRelayLatencySummary(store, relays);
  AssertRelayLatencySummaryInvariants(two);
  Require(two.total_configured_relays == 2 && two.http_relays == 1 &&
              two.socks5_relays == 1,
          "after stopping one http relay, 1 http and 1 socks5 remain");

  Require(relays.StopRelay(p_socks.id), "StopRelay(p_socks) should succeed");
  const prismd::RelayLatencySummary one =
      prismd::BuildRelayLatencySummary(store, relays);
  AssertRelayLatencySummaryInvariants(one);
  Require(one.total_configured_relays == 1 && one.http_relays == 1 &&
              one.socks5_relays == 0,
          "after stopping socks5 relay, 1 http relay remains");

  relays.StopAll();
  const prismd::RelayLatencySummary zero =
      prismd::BuildRelayLatencySummary(store, relays);
  AssertRelayLatencySummaryInvariants(zero);
  Require(zero.total_configured_relays == 0 &&
              std::fabs(zero.ready_ratio_pct - 0.0) < 1e-9,
          "after StopAll, 0 relays and 0.0 ready_ratio_pct remain");
}

void TestBoundedLatencyStatsAndNonFiniteClamping() {
  // Partial readiness ratios and non-finite guards on RelayLatencySummaryToJson
  const double non_finites[] = {
      std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity(),
      -std::numeric_limits<double>::infinity(),
  };

  for (const double nf : non_finites) {
    prismd::RelayLatencySummary summary{};
    summary.total_configured_relays = 3;
    summary.active_relays = 1;
    summary.inactive_relays = 2;
    summary.http_relays = 2;
    summary.socks5_relays = 1;
    summary.ready_ratio_pct = nf;
    const std::string json = prismd::RelayLatencySummaryToJson(summary);
    Require(!HasRawControlChar(json),
            "non-finite RelayLatencySummary JSON must have no control bytes");
    Require(json.find("\"ready_ratio_pct\":0.00") != std::string::npos,
            "non-finite ready_ratio_pct must be clamped to 0.00");
    Require(json.find("nan") == std::string::npos &&
                json.find("NaN") == std::string::npos &&
                json.find("inf") == std::string::npos &&
                json.find("Inf") == std::string::npos,
            "RelayLatencySummary JSON must never emit nan or inf");
  }

  for (const double nf : non_finites) {
    prismd::FleetPolicyAudit audit{};
    audit.total_profiles = 2;
    audit.compliant_profiles = 1;
    audit.non_compliant_profiles = 1;
    audit.compliance_pct = nf;
    audit.total_findings = 1;
    const std::string json = prismd::FleetPolicyAuditToJson(audit);
    Require(!HasRawControlChar(json),
            "non-finite FleetPolicyAudit JSON must have no control bytes");
    Require(json.find("\"compliance_pct\":0.00") != std::string::npos,
            "non-finite compliance_pct must be clamped to 0.00");
    Require(json.find("nan") == std::string::npos &&
                json.find("NaN") == std::string::npos &&
                json.find("inf") == std::string::npos &&
                json.find("Inf") == std::string::npos,
            "FleetPolicyAudit JSON must never emit nan or inf");
  }

  // Bounded partial ratio formatting (1/3 -> 33.33, 2/3 -> 66.67)
  prismd::RelayLatencySummary partial{};
  partial.total_configured_relays = 3;
  partial.active_relays = 2;
  partial.inactive_relays = 1;
  partial.http_relays = 2;
  partial.socks5_relays = 1;
  partial.ready_ratio_pct = 200.0 / 3.0;
  const std::string partial_json = prismd::RelayLatencySummaryToJson(partial);
  Require(partial_json.find("\"ready_ratio_pct\":66.67") != std::string::npos,
          "2/3 ready_ratio_pct must format to 66.67");
}

void TestJsonEscapingAllControlBytes() {
  // Build a string containing every ASCII control byte 0x00..0x1F plus quote and backslash
  std::string all_controls;
  all_controls.push_back('"');
  all_controls.push_back('\\');
  for (unsigned int b = 0x00U; b <= 0x1FU; ++b) {
    all_controls.push_back(static_cast<char>(b));
  }

  // FleetPolicyAuditToJson escaping across profile_id, name, and findings
  {
    prismd::FleetPolicyAudit audit{};
    audit.total_profiles = 1;
    audit.compliant_profiles = 0;
    audit.non_compliant_profiles = 1;
    audit.compliance_pct = 0.0;
    audit.total_findings = 1;

    prismd::ProfilePolicyAuditEntry entry{};
    entry.profile_id = "id-" + all_controls;
    entry.name = "name-" + all_controls;
    entry.compliant = false;
    entry.finding_count = 1;
    entry.findings.push_back("finding-" + all_controls);
    audit.profiles.push_back(entry);

    const std::string json = prismd::FleetPolicyAuditToJson(audit);
    Require(!HasRawControlChar(json),
            "FleetPolicyAuditToJson must emit zero raw control bytes (<0x20)");
    Require(json.find("\\\"\\\\") != std::string::npos,
            "FleetPolicyAuditToJson must escape quote and backslash");
    Require(json.find("\\b") != std::string::npos &&
                json.find("\\f") != std::string::npos &&
                json.find("\\n") != std::string::npos &&
                json.find("\\r") != std::string::npos &&
                json.find("\\t") != std::string::npos,
            "FleetPolicyAuditToJson must emit standard short control escapes");
    Require(json.find("\\u0000") != std::string::npos &&
                json.find("\\u0001") != std::string::npos &&
                json.find("\\u001b") != std::string::npos &&
                json.find("\\u001f") != std::string::npos,
            "FleetPolicyAuditToJson must emit \\u00xx for non-shorthand controls");
  }

  // RelayLatencySummaryToJson escaping across profile_id and scheme
  {
    prismd::RelayLatencySummary summary{};
    summary.total_configured_relays = 1;
    summary.active_relays = 1;
    summary.inactive_relays = 0;
    summary.http_relays = 0;
    summary.socks5_relays = 0;
    summary.ready_ratio_pct = 100.0;

    prismd::RelayStatusItem item{};
    item.profile_id = "pid-" + all_controls;
    item.scheme = "sch-" + all_controls;
    item.active = true;
    summary.relays.push_back(item);

    const std::string json = prismd::RelayLatencySummaryToJson(summary);
    Require(!HasRawControlChar(json),
            "RelayLatencySummaryToJson must emit zero raw control bytes (<0x20)");
    Require(json.find("\\\"\\\\") != std::string::npos,
            "RelayLatencySummaryToJson must escape quote and backslash");
    Require(json.find("\\b") != std::string::npos &&
                json.find("\\f") != std::string::npos &&
                json.find("\\n") != std::string::npos &&
                json.find("\\r") != std::string::npos &&
                json.find("\\t") != std::string::npos,
            "RelayLatencySummaryToJson must emit standard short control escapes");
    Require(json.find("\\u0000") != std::string::npos &&
                json.find("\\u0007") != std::string::npos &&
                json.find("\\u001e") != std::string::npos &&
                json.find("\\u001f") != std::string::npos,
            "RelayLatencySummaryToJson must emit \\u00xx for non-shorthand controls");
  }
}

void TestDeterminism() {
  ScopedTempDir temp_dir("determinism");
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-a"),
      MakeAnchor("anchor-b"),
  };

  // FleetPolicyAudit determinism across repeated calls and reopened store
  const std::filesystem::path wal_dir = temp_dir.path / "det_policy";
  std::filesystem::create_directories(wal_dir);
  {
    std::ofstream ofs(wal_dir / "profiles.wal.tsv", std::ios::binary);
    ofs << "p-z\tZulu\tanchor-a\tchromium\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-a\tAlpha\tmissing\tgecko\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-m\tMike\tanchor-b\twebkit\t2026-01-01T00:00:00Z\t0\n";
  }

  prismd::ProfileStore store_a(wal_dir);
  const std::string baseline_audit_json =
      prismd::FleetPolicyAuditToJson(prismd::BuildFleetPolicyAudit(store_a, anchors));
  for (int i = 0; i < 5; ++i) {
    const std::string repeated_json = prismd::FleetPolicyAuditToJson(
        prismd::BuildFleetPolicyAudit(store_a, anchors));
    Require(repeated_json == baseline_audit_json,
            "FleetPolicyAuditToJson must be deterministic across repeated calls");
  }
  prismd::ProfileStore store_reopened(wal_dir);
  const std::string reopened_audit_json = prismd::FleetPolicyAuditToJson(
      prismd::BuildFleetPolicyAudit(store_reopened, anchors));
  Require(reopened_audit_json == baseline_audit_json,
          "FleetPolicyAuditToJson must be identical after reopening WAL store");

  // RelayLatencySummary determinism across repeated calls and opposite WAL order
  const std::filesystem::path wal_fwd = temp_dir.path / "det_relay_fwd";
  const std::filesystem::path wal_rev = temp_dir.path / "det_relay_rev";
  std::filesystem::create_directories(wal_fwd);
  std::filesystem::create_directories(wal_rev);
  {
    std::ofstream ofs(wal_fwd / "profiles.wal.tsv", std::ios::binary);
    ofs << "p-alpha\tAlpha\tanchor-a\tchromium\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-beta\tBeta\tanchor-b\tgecko\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-gamma\tGamma\tanchor-a\tchromium\t2026-01-01T00:00:00Z\t0\n";
  }
  {
    std::ofstream ofs(wal_rev / "profiles.wal.tsv", std::ios::binary);
    ofs << "p-gamma\tGamma\tanchor-a\tchromium\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-beta\tBeta\tanchor-b\tgecko\t2026-01-01T00:00:00Z\t0\n";
    ofs << "p-alpha\tAlpha\tanchor-a\tchromium\t2026-01-01T00:00:00Z\t0\n";
  }

  prismd::ProfileStore store_fwd(wal_fwd);
  prismd::ProfileStore store_rev(wal_rev);
  prismd::ProxyRelayManager relays;

  auto start_relay = [&](const std::string& pid, const std::string& scheme,
                         uint16_t port) {
    prismd::ProxyRelayConfig cfg{};
    cfg.profile_id = pid;
    cfg.upstream_scheme = scheme;
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = port;
    Require(relays.StartRelay(cfg).has_value(),
            "StartRelay in determinism test should succeed");
  };
  start_relay("p-gamma", "socks5", 12080);
  start_relay("p-alpha", "http", 12081);
  start_relay("p-beta", "http", 12082);

  const prismd::RelayLatencySummary summary_fwd =
      prismd::BuildRelayLatencySummary(store_fwd, relays);
  AssertRelayLatencySummaryInvariants(summary_fwd);
  const std::string baseline_relay_json =
      prismd::RelayLatencySummaryToJson(summary_fwd);

  for (int i = 0; i < 5; ++i) {
    const std::string repeated_json = prismd::RelayLatencySummaryToJson(
        prismd::BuildRelayLatencySummary(store_fwd, relays));
    Require(repeated_json == baseline_relay_json,
            "RelayLatencySummaryToJson must be deterministic across repeated calls");
  }

  const std::string reversed_relay_json = prismd::RelayLatencySummaryToJson(
      prismd::BuildRelayLatencySummary(store_rev, relays));
  Require(reversed_relay_json == baseline_relay_json,
          "RelayLatencySummaryToJson must be invariant to profile store order");

  relays.StopAll();
}

}  // namespace

int main() {
  TestEmptyStores();
  TestPopulatedFleetPolicyAuditHardening();
  TestPopulatedRelayLatencyAndBoundedStats();
  TestBoundedLatencyStatsAndNonFiniteClamping();
  TestJsonEscapingAllControlBytes();
  TestDeterminism();

  std::cout
      << R"({"suite":"prismd_policy_audit_and_relay_latency_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
