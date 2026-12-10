// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Daemon Release Manifest Builder and Proxy
// Coverage Auditor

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
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_audit.h"
#include "proxy_relay.h"
#include "release_manifest.h"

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
           ("prismd_man_pa_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestReleaseManifestEmptyFleet() {
  ScopedTempDir temp_dir("manifest_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  const std::vector<prismd::AnchorSummary> anchors;

  const prismd::DaemonReleaseManifest manifest =
      prismd::BuildDaemonReleaseManifest("0.1.0-dev", store, snapshots, relays,
                                         ledger, anchors);

  Require(manifest.version == "0.1.0-dev",
          "empty manifest version should match input");
  Require(manifest.architecture == "2-layer-native-cpp20-flutter",
          "architecture should be 2-layer-native-cpp20-flutter");
  Require(manifest.license == "MIT OR Apache-2.0",
          "license should be MIT OR Apache-2.0");
  Require(manifest.cpp_standard == "C++20", "cpp_standard should be C++20");
  Require(!manifest.python_runtime_dependency,
          "python_runtime_dependency should be false");
  Require(!manifest.js_injection_enabled,
          "js_injection_enabled should be false");
  Require(manifest.active_profiles == 0, "empty active_profiles should be 0");
  Require(manifest.total_snapshots == 0, "empty total_snapshots should be 0");
  Require(manifest.active_relays == 0, "empty active_relays should be 0");
  Require(manifest.builtin_anchors == 0, "empty builtin_anchors should be 0");
  Require(manifest.audit_chain_valid,
          "empty ledger audit_chain_valid should be true");

  const std::string expected_json =
      R"({"version":"0.1.0-dev","architecture":"2-layer-native-cpp20-flutter","license":"MIT OR Apache-2.0","cpp_standard":"C++20","python_runtime_dependency":false,"js_injection_enabled":false,"active_profiles":0,"total_snapshots":0,"active_relays":0,"builtin_anchors":0,"audit_chain_valid":true})";
  Require(prismd::DaemonReleaseManifestToJson(manifest) == expected_json,
          "empty DaemonReleaseManifestToJson should match canonical JSON");
}

void TestReleaseManifestPopulatedFleetAndDeletedExclusion() {
  ScopedTempDir temp_dir("manifest_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord p1 =
      store.CreateProfile("ManifestAlpha", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("ManifestBeta", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p_del =
      store.CreateProfile("ManifestDeleted", "anc-lin-01", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p_del.id.empty(),
          "created profiles should have non-empty ids");

  Require(snapshots.CreateSnapshot(p1, "snap-1").has_value(),
          "snapshot 1 for p1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-2").has_value(),
          "snapshot 2 for p1 should succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-3").has_value(),
          "snapshot 1 for p2 should succeed");

  Require(store.DeleteProfile(p_del.id),
          "deleting p_del should succeed");

  prismd::ProxyRelayConfig relay_cfg{};
  relay_cfg.profile_id = p1.id;
  relay_cfg.upstream_scheme = "http";
  relay_cfg.upstream_host = "127.0.0.1";
  relay_cfg.upstream_port = 18091;
  Require(relays.StartRelay(relay_cfg).has_value(),
          "starting relay for p1 should succeed");

  Require(ledger.Append("profile.create", "id=" + p1.id).seq == 1,
          "first audit entry should have seq == 1");
  Require(ledger.Append("profile.create", "id=" + p2.id).seq == 2,
          "second audit entry should have seq == 2");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "NVIDIA RTX 4070", "America/New_York"},
      {"anc-mac-01", "macos", "Apple M3", "America/Los_Angeles"},
      {"anc-lin-01", "linux", "Mesa Intel", "UTC"},
  };

  const prismd::DaemonReleaseManifest manifest =
      prismd::BuildDaemonReleaseManifest("0.2.0", store, snapshots, relays,
                                         ledger, anchors);
  relays.StopAll();

  Require(manifest.version == "0.2.0", "populated version should be 0.2.0");
  Require(manifest.architecture == "2-layer-native-cpp20-flutter",
          "populated architecture should match invariant");
  Require(manifest.license == "MIT OR Apache-2.0",
          "populated license should match invariant");
  Require(manifest.cpp_standard == "C++20",
          "populated cpp_standard should be C++20");
  Require(!manifest.python_runtime_dependency,
          "populated python_runtime_dependency should be false");
  Require(!manifest.js_injection_enabled,
          "populated js_injection_enabled should be false");
  Require(manifest.active_profiles == 2,
          "active_profiles should exclude deleted profile (2)");
  Require(manifest.total_snapshots == 3, "total_snapshots should be 3");
  Require(manifest.active_relays == 1, "active_relays should be 1");
  Require(manifest.builtin_anchors == 3, "builtin_anchors should be 3");
  Require(manifest.audit_chain_valid,
          "valid ledger should set audit_chain_valid == true");

  const std::string expected_json =
      R"({"version":"0.2.0","architecture":"2-layer-native-cpp20-flutter","license":"MIT OR Apache-2.0","cpp_standard":"C++20","python_runtime_dependency":false,"js_injection_enabled":false,"active_profiles":2,"total_snapshots":3,"active_relays":1,"builtin_anchors":3,"audit_chain_valid":true})";
  Require(prismd::DaemonReleaseManifestToJson(manifest) == expected_json,
          "populated DaemonReleaseManifestToJson should match canonical JSON");
}

void TestReleaseManifestTamperedAuditChain() {
  ScopedTempDir temp_dir("manifest_tampered_audit");
  const std::filesystem::path audit_dir = temp_dir.path / "audit";

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(audit_dir);
  const std::vector<prismd::AnchorSummary> anchors;

  Require(ledger.Append("daemon.start", "ok").seq == 1,
          "audit append 1 should succeed");
  Require(ledger.Append("manifest.check", "ok").seq == 2,
          "audit append 2 should succeed");
  Require(ledger.VerifyChain(), "audit chain should be valid before tampering");

  const std::filesystem::path log_file = audit_dir / "audit_ledger.log";
  std::ifstream in(log_file, std::ios::in | std::ios::binary);
  Require(in.is_open(), "audit_ledger.log should exist for tampering test");
  std::ostringstream buffer;
  buffer << in.rdbuf();
  in.close();

  std::string content = buffer.str();
  const std::size_t pos = content.find("manifest.check");
  Require(pos != std::string::npos, "audit log should contain manifest.check");
  content.replace(pos, std::string("manifest.check").size(), "manifest.forge");

  std::ofstream out(log_file,
                    std::ios::out | std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "tampering write stream should open");
  out << content;
  out.close();

  const prismd::DaemonReleaseManifest manifest =
      prismd::BuildDaemonReleaseManifest("0.1.0-dev", store, snapshots, relays,
                                         ledger, anchors);

  Require(!manifest.audit_chain_valid,
          "tampered audit chain must set audit_chain_valid == false");
  const std::string json = prismd::DaemonReleaseManifestToJson(manifest);
  Require(json.find(R"("audit_chain_valid":false)") != std::string::npos,
          "tampered manifest JSON must serialize audit_chain_valid as false");
}

void TestReleaseManifestToJsonEscaping() {
  prismd::DaemonReleaseManifest custom{};
  custom.version = "1.0\"\\rc\b\f\n\r\t";
  custom.version.push_back('\x07');
  custom.architecture = "2-layer-native-cpp20-flutter";
  custom.license = "MIT OR Apache-2.0";
  custom.cpp_standard = "C++20";
  custom.python_runtime_dependency = false;
  custom.js_injection_enabled = false;
  custom.active_profiles = 4;
  custom.total_snapshots = 9;
  custom.active_relays = 2;
  custom.builtin_anchors = 5;
  custom.audit_chain_valid = false;

  const std::string expected_json =
      R"({"version":"1.0\"\\rc\b\f\n\r\t\u0007","architecture":"2-layer-native-cpp20-flutter","license":"MIT OR Apache-2.0","cpp_standard":"C++20","python_runtime_dependency":false,"js_injection_enabled":false,"active_profiles":4,"total_snapshots":9,"active_relays":2,"builtin_anchors":5,"audit_chain_valid":false})";
  Require(prismd::DaemonReleaseManifestToJson(custom) == expected_json,
          "DaemonReleaseManifestToJson must escape quotes, backslashes, and "
          "control chars");
}

void TestProxyAuditEmptyFleet() {
  ScopedTempDir temp_dir("proxy_audit_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProxyCoverageAudit audit =
      prismd::AuditProxyCoverage(store, relays);

  Require(audit.total_active_profiles == 0,
          "empty fleet total_active_profiles should be 0");
  Require(audit.proxied_profiles == 0,
          "empty fleet proxied_profiles should be 0");
  Require(audit.direct_profiles == 0,
          "empty fleet direct_profiles should be 0");
  Require(std::fabs(audit.coverage_pct - 100.0) < 1e-9,
          "empty fleet coverage_pct should be 100.0");
  Require(audit.authenticated_relays == 0,
          "empty fleet authenticated_relays should be 0");
  Require(audit.unauthenticated_relays == 0,
          "empty fleet unauthenticated_relays should be 0");
  Require(audit.unprotected_profile_ids.empty(),
          "empty fleet unprotected_profile_ids should be empty");

  const std::string expected_json =
      R"({"total_active_profiles":0,"proxied_profiles":0,"direct_profiles":0,"coverage_pct":100.00,"authenticated_relays":0,"unauthenticated_relays":0,"unprotected_profile_ids":[]})";
  Require(prismd::ProxyCoverageAuditToJson(audit) == expected_json,
          "empty ProxyCoverageAuditToJson should match canonical JSON");
}

void TestProxyAuditTwoActiveProfilesZeroRelaysSorted() {
  ScopedTempDir temp_dir("proxy_audit_two_zero");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 =
      store.CreateProfile("DirectZeta", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("DirectAlpha", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p_del =
      store.CreateProfile("DirectDeleted", "anc-lin-01", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p_del.id.empty(),
          "created profiles should have non-empty ids");
  Require(store.DeleteProfile(p_del.id),
          "deleting p_del should succeed");

  const prismd::ProxyCoverageAudit audit =
      prismd::AuditProxyCoverage(store, relays);

  Require(audit.total_active_profiles == 2,
          "total_active_profiles should be 2 (excluding deleted profile)");
  Require(audit.proxied_profiles == 0, "proxied_profiles should be 0");
  Require(audit.direct_profiles == 2, "direct_profiles should be 2");
  Require(std::fabs(audit.coverage_pct - 0.0) < 1e-9,
          "coverage_pct with 2 active profiles and 0 relays should be 0.0");
  Require(audit.authenticated_relays == 0, "authenticated_relays should be 0");
  Require(audit.unauthenticated_relays == 0,
          "unauthenticated_relays should be 0");
  Require(audit.unprotected_profile_ids.size() == 2,
          "unprotected_profile_ids.size() should be 2");
  Require(std::is_sorted(audit.unprotected_profile_ids.begin(),
                         audit.unprotected_profile_ids.end()),
          "unprotected_profile_ids must be sorted lexicographically");

  std::vector<std::string> expected_ids = {p1.id, p2.id};
  std::sort(expected_ids.begin(), expected_ids.end());
  Require(audit.unprotected_profile_ids == expected_ids,
          "unprotected_profile_ids should match sorted active profile ids");

  const std::string expected_json =
      R"({"total_active_profiles":2,"proxied_profiles":0,"direct_profiles":2,"coverage_pct":0.00,"authenticated_relays":0,"unauthenticated_relays":0,"unprotected_profile_ids":[")" +
      expected_ids[0] + R"(",")" + expected_ids[1] + R"("]})";
  Require(prismd::ProxyCoverageAuditToJson(audit) == expected_json,
          "2-active/0-relay ProxyCoverageAuditToJson should match canonical "
          "JSON");
}

void TestProxyAuditMixedCoverageAndAuthRelays() {
  ScopedTempDir temp_dir("proxy_audit_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 =
      store.CreateProfile("MixedOne", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("MixedTwo", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("MixedThree", "anc-lin-01", "chromium");
  const prismd::ProfileRecord p4 =
      store.CreateProfile("MixedFour", "anc-win-01", "gecko");

  prismd::ProxyRelayConfig auth_cfg{};
  auth_cfg.profile_id = p1.id;
  auth_cfg.upstream_scheme = "http";
  auth_cfg.upstream_host = "127.0.0.1";
  auth_cfg.upstream_port = 18092;
  auth_cfg.username = "relay-user";
  auth_cfg.password = "relay-pass";
  Require(relays.StartRelay(auth_cfg).has_value(),
          "starting authenticated relay should succeed");

  prismd::ProxyRelayConfig unauth_cfg{};
  unauth_cfg.profile_id = p2.id;
  unauth_cfg.upstream_scheme = "socks5";
  unauth_cfg.upstream_host = "127.0.0.1";
  unauth_cfg.upstream_port = 11092;
  Require(relays.StartRelay(unauth_cfg).has_value(),
          "starting unauthenticated relay should succeed");

  const prismd::ProxyCoverageAudit audit =
      prismd::AuditProxyCoverage(store, relays);
  relays.StopAll();

  Require(audit.total_active_profiles == 4, "total_active_profiles should be 4");
  Require(audit.proxied_profiles == 2, "proxied_profiles should be 2");
  Require(audit.direct_profiles == 2, "direct_profiles should be 2");
  Require(std::fabs(audit.coverage_pct - 50.0) < 1e-9,
          "coverage_pct with 2/4 proxied profiles should be 50.0");
  Require(audit.authenticated_relays == 1, "authenticated_relays should be 1");
  Require(audit.unauthenticated_relays == 1,
          "unauthenticated_relays should be 1");
  Require(audit.unprotected_profile_ids.size() == 2,
          "unprotected_profile_ids should contain 2 profiles");
  Require(std::is_sorted(audit.unprotected_profile_ids.begin(),
                         audit.unprotected_profile_ids.end()),
          "mixed unprotected_profile_ids must be sorted");

  std::vector<std::string> expected_unprotected = {p3.id, p4.id};
  std::sort(expected_unprotected.begin(), expected_unprotected.end());
  Require(audit.unprotected_profile_ids == expected_unprotected,
          "unprotected_profile_ids should match sorted p3/p4 ids");

  const std::string json = prismd::ProxyCoverageAuditToJson(audit);
  Require(
      json.find(R"({"total_active_profiles":4,"proxied_profiles":2,"direct_profiles":2,"coverage_pct":50.00,"authenticated_relays":1,"unauthenticated_relays":1,"unprotected_profile_ids":[)") ==
          0,
      "mixed ProxyCoverageAuditToJson header should match canonical JSON");
}

void TestProxyAuditToJsonEscapingAndNonFinite() {
  prismd::ProxyCoverageAudit custom{};
  custom.total_active_profiles = 2;
  custom.proxied_profiles = 0;
  custom.direct_profiles = 2;
  custom.coverage_pct = std::numeric_limits<double>::quiet_NaN();
  custom.authenticated_relays = 0;
  custom.unauthenticated_relays = 0;

  std::string tricky_id = "prof\"\\1\b\f\n\r\t";
  tricky_id.push_back('\x07');
  custom.unprotected_profile_ids = {tricky_id, "prof-2"};

  const std::string expected_json =
      R"({"total_active_profiles":2,"proxied_profiles":0,"direct_profiles":2,"coverage_pct":0.00,"authenticated_relays":0,"unauthenticated_relays":0,"unprotected_profile_ids":["prof\"\\1\b\f\n\r\t\u0007","prof-2"]})";
  Require(prismd::ProxyCoverageAuditToJson(custom) == expected_json,
          "ProxyCoverageAuditToJson must escape special chars and clamp "
          "non-finite coverage_pct to 0.00");
}

}  // namespace

int main() {
  TestReleaseManifestEmptyFleet();
  TestReleaseManifestPopulatedFleetAndDeletedExclusion();
  TestReleaseManifestTamperedAuditChain();
  TestReleaseManifestToJsonEscaping();

  TestProxyAuditEmptyFleet();
  TestProxyAuditTwoActiveProfilesZeroRelaysSorted();
  TestProxyAuditMixedCoverageAndAuthRelays();
  TestProxyAuditToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_system_manifest_and_proxy_audit","status":"PASS"})"
            << "\n";
  return 0;
}
