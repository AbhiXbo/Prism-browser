// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Daemon Release Manifest Builder
// and Proxy Coverage Auditor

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
           ("prismd_rm_pa_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestEmptyStoresManifestAndProxyAudit() {
  ScopedTempDir temp_dir("empty_stores");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  const std::vector<prismd::AnchorSummary> anchors;

  const prismd::DaemonReleaseManifest manifest =
      prismd::BuildDaemonReleaseManifest("0.1.0-dev", store, snapshots, relays,
                                         ledger, anchors);

  Require(manifest.version == "0.1.0-dev",
          "empty store manifest version should match input");
  Require(manifest.architecture == "2-layer-native-cpp20-flutter",
          "empty store architecture invariant should match");
  Require(manifest.license == "MIT OR Apache-2.0",
          "empty store license invariant should match");
  Require(manifest.cpp_standard == "C++20",
          "empty store cpp_standard invariant should match");
  Require(!manifest.python_runtime_dependency,
          "empty store python_runtime_dependency should be false");
  Require(!manifest.js_injection_enabled,
          "empty store js_injection_enabled should be false");
  Require(manifest.active_profiles == 0, "empty store active_profiles == 0");
  Require(manifest.total_snapshots == 0, "empty store total_snapshots == 0");
  Require(manifest.active_relays == 0, "empty store active_relays == 0");
  Require(manifest.builtin_anchors == 0, "empty store builtin_anchors == 0");
  Require(manifest.audit_chain_valid,
          "empty store audit_chain_valid should be true");

  const std::string expected_manifest_json =
      R"({"version":"0.1.0-dev","architecture":"2-layer-native-cpp20-flutter","license":"MIT OR Apache-2.0","cpp_standard":"C++20","python_runtime_dependency":false,"js_injection_enabled":false,"active_profiles":0,"total_snapshots":0,"active_relays":0,"builtin_anchors":0,"audit_chain_valid":true})";
  Require(prismd::DaemonReleaseManifestToJson(manifest) ==
              expected_manifest_json,
          "empty store manifest JSON must match canonical representation");

  const prismd::ProxyCoverageAudit audit =
      prismd::AuditProxyCoverage(store, relays);
  Require(audit.total_active_profiles == 0,
          "empty store proxy audit total_active_profiles == 0");
  Require(audit.proxied_profiles == 0,
          "empty store proxy audit proxied_profiles == 0");
  Require(audit.direct_profiles == 0,
          "empty store proxy audit direct_profiles == 0");
  Require(std::fabs(audit.coverage_pct - 100.0) < 1e-9,
          "empty store proxy audit coverage_pct should default to 100.0");
  Require(audit.authenticated_relays == 0,
          "empty store proxy audit authenticated_relays == 0");
  Require(audit.unauthenticated_relays == 0,
          "empty store proxy audit unauthenticated_relays == 0");
  Require(audit.unprotected_profile_ids.empty(),
          "empty store proxy audit unprotected_profile_ids should be empty");

  const std::string expected_audit_json =
      R"({"total_active_profiles":0,"proxied_profiles":0,"direct_profiles":0,"coverage_pct":100.00,"authenticated_relays":0,"unauthenticated_relays":0,"unprotected_profile_ids":[]})";
  Require(prismd::ProxyCoverageAuditToJson(audit) == expected_audit_json,
          "empty store proxy audit JSON must match canonical representation");
}

void TestPopulatedFleetLifecycleAndOrphanRelays() {
  ScopedTempDir temp_dir("populated_lifecycle");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord p1 =
      store.CreateProfile("HardenAlpha", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("HardenBeta", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("HardenGamma", "anc-lin-01", "chromium");
  const prismd::ProfileRecord p_del =
      store.CreateProfile("HardenDeleted", "anc-win-01", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() &&
              !p_del.id.empty(),
          "created profiles should have valid ids");

  Require(snapshots.CreateSnapshot(p1, "snap-a1").has_value(),
          "p1 snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-a2").has_value(),
          "p1 snapshot 2 should succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-b1").has_value(),
          "p2 snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p3, "snap-c1").has_value(),
          "p3 snapshot 1 should succeed");

  Require(store.DeleteProfile(p_del.id),
          "soft-deleting p_del should succeed");

  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "http";
  cfg1.upstream_host = "127.0.0.1";
  cfg1.upstream_port = 18101;
  cfg1.username = "u1";
  cfg1.password = "p1";
  Require(relays.StartRelay(cfg1).has_value(),
          "starting authenticated relay for p1 should succeed");

  prismd::ProxyRelayConfig cfg2{};
  cfg2.profile_id = p2.id;
  cfg2.upstream_scheme = "socks5";
  cfg2.upstream_host = "127.0.0.1";
  cfg2.upstream_port = 11102;
  Require(relays.StartRelay(cfg2).has_value(),
          "starting unauthenticated relay for p2 should succeed");

  // Orphan relay bound to a deleted profile id: should count in relay totals
  // without inflating proxied_profiles beyond active profiles.
  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = p_del.id;
  orphan_cfg.upstream_scheme = "http";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 18103;
  orphan_cfg.username = "orphan-user";
  orphan_cfg.password = "orphan-pass";
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "starting orphan relay for deleted profile should succeed");

  Require(ledger.Append("profile.create", p1.id).seq == 1,
          "ledger entry 1 should succeed");
  Require(ledger.Append("profile.create", p2.id).seq == 2,
          "ledger entry 2 should succeed");
  Require(ledger.Append("profile.delete", p_del.id).seq == 3,
          "ledger entry 3 should succeed");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "NVIDIA RTX 4080", "America/New_York"},
      {"anc-mac-01", "macos", "Apple M3 Max", "America/Los_Angeles"},
      {"anc-lin-01", "linux", "AMD Radeon RX 7800 XT", "Europe/Berlin"},
      {"anc-win-02", "windows", "Intel Iris Xe", "Asia/Tokyo"},
  };

  const prismd::DaemonReleaseManifest manifest =
      prismd::BuildDaemonReleaseManifest("0.3.0-rc1", store, snapshots, relays,
                                         ledger, anchors);
  Require(manifest.version == "0.3.0-rc1", "manifest version should match");
  Require(manifest.active_profiles == 3,
          "manifest active_profiles should be 3 (excluding deleted)");
  Require(manifest.total_snapshots == 4,
          "manifest total_snapshots should be 4");
  Require(manifest.active_relays == 3,
          "manifest active_relays should include all 3 active relays");
  Require(manifest.builtin_anchors == 4,
          "manifest builtin_anchors should be 4");
  Require(manifest.audit_chain_valid,
          "manifest audit_chain_valid should be true for intact ledger");

  const prismd::ProxyCoverageAudit audit_partial =
      prismd::AuditProxyCoverage(store, relays);
  Require(audit_partial.total_active_profiles == 3,
          "partial audit total_active_profiles should be 3");
  Require(audit_partial.proxied_profiles == 2,
          "partial audit proxied_profiles should be 2 (orphan excluded)");
  Require(audit_partial.direct_profiles == 1,
          "partial audit direct_profiles should be 1");
  Require(std::fabs(audit_partial.coverage_pct - (200.0 / 3.0)) < 1e-9,
          "partial audit coverage_pct should be 66.666...");
  Require(audit_partial.authenticated_relays == 2,
          "partial audit authenticated_relays should be 2");
  Require(audit_partial.unauthenticated_relays == 1,
          "partial audit unauthenticated_relays should be 1");
  Require(audit_partial.unprotected_profile_ids ==
              std::vector<std::string>{p3.id},
          "partial audit unprotected_profile_ids should contain only p3");

  const std::string partial_json =
      prismd::ProxyCoverageAuditToJson(audit_partial);
  Require(partial_json.find(R"("coverage_pct":66.67)") != std::string::npos,
          "2/3 coverage_pct should round to 66.67 in JSON");

  // Stop p2 relay -> 1/3 coverage (33.33%), 2 unprotected sorted.
  Require(relays.StopRelay(p2.id), "stopping p2 relay should succeed");
  const prismd::ProxyCoverageAudit audit_one_third =
      prismd::AuditProxyCoverage(store, relays);
  Require(audit_one_third.proxied_profiles == 1,
          "after stopping p2, proxied_profiles should be 1");
  Require(audit_one_third.direct_profiles == 2,
          "after stopping p2, direct_profiles should be 2");
  Require(audit_one_third.authenticated_relays == 2,
          "after stopping p2, authenticated_relays should remain 2");
  Require(audit_one_third.unauthenticated_relays == 0,
          "after stopping p2, unauthenticated_relays should be 0");
  std::vector<std::string> expected_two_unprotected = {p2.id, p3.id};
  std::sort(expected_two_unprotected.begin(), expected_two_unprotected.end());
  Require(audit_one_third.unprotected_profile_ids == expected_two_unprotected,
          "unprotected_profile_ids after stopping p2 should be sorted {p2,p3}");
  Require(prismd::ProxyCoverageAuditToJson(audit_one_third)
                  .find(R"("coverage_pct":33.33)") != std::string::npos,
          "1/3 coverage_pct should round to 33.33 in JSON");

  // Cover all active profiles (re-add p2, add p3) -> 100.00% coverage.
  Require(relays.StartRelay(cfg2).has_value(),
          "restarting p2 relay should succeed");
  prismd::ProxyRelayConfig cfg3{};
  cfg3.profile_id = p3.id;
  cfg3.upstream_scheme = "http";
  cfg3.upstream_host = "127.0.0.1";
  cfg3.upstream_port = 18104;
  Require(relays.StartRelay(cfg3).has_value(),
          "starting p3 relay should succeed");

  const prismd::ProxyCoverageAudit audit_full =
      prismd::AuditProxyCoverage(store, relays);
  relays.StopAll();

  Require(audit_full.total_active_profiles == 3,
          "full coverage total_active_profiles should be 3");
  Require(audit_full.proxied_profiles == 3,
          "full coverage proxied_profiles should be 3");
  Require(audit_full.direct_profiles == 0,
          "full coverage direct_profiles should be 0");
  Require(std::fabs(audit_full.coverage_pct - 100.0) < 1e-9,
          "full coverage coverage_pct should be 100.0");
  Require(audit_full.unprotected_profile_ids.empty(),
          "full coverage unprotected_profile_ids should be empty");
  Require(prismd::ProxyCoverageAuditToJson(audit_full)
                  .find(R"("coverage_pct":100.00)") != std::string::npos,
          "full coverage JSON must serialize coverage_pct as 100.00");
}

void TestTamperedAuditLedgerPropagation() {
  ScopedTempDir temp_dir("tampered_ledger");
  const std::filesystem::path audit_dir = temp_dir.path / "audit";
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(audit_dir);
  const std::vector<prismd::AnchorSummary> anchors;

  Require(ledger.Append("daemon.boot", "v1").seq == 1,
          "ledger boot entry should succeed");
  Require(ledger.Append("relay.start", "p1").seq == 2,
          "ledger relay entry should succeed");
  Require(ledger.VerifyChain(), "ledger should verify before tampering");

  const prismd::DaemonReleaseManifest before =
      prismd::BuildDaemonReleaseManifest("0.1.0-dev", store, snapshots, relays,
                                         ledger, anchors);
  Require(before.audit_chain_valid,
          "manifest audit_chain_valid should be true before tampering");

  const std::filesystem::path log_file = audit_dir / "audit_ledger.log";
  std::ifstream in(log_file, std::ios::in | std::ios::binary);
  Require(in.is_open(), "audit_ledger.log must exist");
  std::ostringstream buffer;
  buffer << in.rdbuf();
  in.close();

  std::string content = buffer.str();
  const std::size_t pos = content.find("relay.start");
  Require(pos != std::string::npos, "audit log must contain relay.start");
  content.replace(pos, std::string("relay.start").size(), "relay.tampr");

  std::ofstream out(log_file,
                    std::ios::out | std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "tampered audit log write stream must open");
  out << content;
  out.close();

  const prismd::DaemonReleaseManifest after =
      prismd::BuildDaemonReleaseManifest("0.1.0-dev", store, snapshots, relays,
                                         ledger, anchors);
  Require(!after.audit_chain_valid,
          "manifest audit_chain_valid must flip to false after tampering");
  Require(prismd::DaemonReleaseManifestToJson(after)
                  .find(R"("audit_chain_valid":false)") != std::string::npos,
          "tampered manifest JSON must serialize audit_chain_valid:false");
}

void TestVersionStringPropagation() {
  ScopedTempDir temp_dir("version_propagation");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  const std::vector<prismd::AnchorSummary> anchors;

  // 1. Empty version string.
  const prismd::DaemonReleaseManifest empty_ver =
      prismd::BuildDaemonReleaseManifest("", store, snapshots, relays, ledger,
                                         anchors);
  Require(empty_ver.version.empty(),
          "empty version string must propagate unchanged");
  Require(prismd::DaemonReleaseManifestToJson(empty_ver)
                  .find(R"({"version":"",)") == 0,
          "empty version must serialize as empty JSON string");

  // 2. SemVer with pre-release and build metadata.
  const std::string semver = "2.4.1-beta.7+git.9a8b7c6";
  const prismd::DaemonReleaseManifest semver_manifest =
      prismd::BuildDaemonReleaseManifest(semver, store, snapshots, relays,
                                         ledger, anchors);
  Require(semver_manifest.version == semver,
          "semver version string must propagate verbatim");
  Require(prismd::DaemonReleaseManifestToJson(semver_manifest)
                  .find(R"({"version":"2.4.1-beta.7+git.9a8b7c6",)") == 0,
          "semver version must serialize verbatim in JSON");

  // 3. Version string containing characters requiring JSON escaping.
  std::string special_ver = "0.9\"\\rc\n\t";
  special_ver.push_back('\x1f');
  const prismd::DaemonReleaseManifest special_manifest =
      prismd::BuildDaemonReleaseManifest(special_ver, store, snapshots, relays,
                                         ledger, anchors);
  Require(special_manifest.version == special_ver,
          "special-char version string must propagate verbatim into struct");
  Require(prismd::DaemonReleaseManifestToJson(special_manifest)
                  .find(R"({"version":"0.9\"\\rc\n\t\u001f",)") == 0,
          "special-char version string must be properly JSON-escaped");
}

void TestJsonEscapingAndNonFiniteHardening() {
  // 1. Release manifest escaping across all string fields + control chars
  // including NUL (\x00), SOH (\x01), BEL (\x07), US (\x1f) and bool flags.
  prismd::DaemonReleaseManifest custom{};
  custom.version = "v\"\\";
  custom.version.push_back('\0');
  custom.version.push_back('\x01');
  custom.version.append("\b\f\n\r\t");
  custom.version.push_back('\x1f');
  custom.architecture = "arch\"\\line\nnext";
  custom.license = "MIT\tOR\rApache-2.0";
  custom.cpp_standard = "C++20\"strict\"";
  custom.python_runtime_dependency = true;
  custom.js_injection_enabled = true;
  custom.active_profiles = 7;
  custom.total_snapshots = 11;
  custom.active_relays = 3;
  custom.builtin_anchors = 19;
  custom.audit_chain_valid = false;

  const std::string expected_manifest =
      R"({"version":"v\"\\\u0000\u0001\b\f\n\r\t\u001f","architecture":"arch\"\\line\nnext","license":"MIT\tOR\rApache-2.0","cpp_standard":"C++20\"strict\"","python_runtime_dependency":true,"js_injection_enabled":true,"active_profiles":7,"total_snapshots":11,"active_relays":3,"builtin_anchors":19,"audit_chain_valid":false})";
  Require(prismd::DaemonReleaseManifestToJson(custom) == expected_manifest,
          "DaemonReleaseManifestToJson must escape all string fields and "
          "control bytes accurately");

  // 2. Proxy coverage audit escaping + non-finite coverage_pct clamping.
  const double non_finite_values[] = {
      std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity(),
      -std::numeric_limits<double>::infinity(),
  };

  std::string tricky_id = "id\"\\";
  tricky_id.push_back('\0');
  tricky_id.append("\b\f\n\r\t");
  tricky_id.push_back('\x0b');
  tricky_id.push_back('\x1f');

  const std::string expected_audit =
      R"({"total_active_profiles":3,"proxied_profiles":1,"direct_profiles":2,"coverage_pct":0.00,"authenticated_relays":1,"unauthenticated_relays":0,"unprotected_profile_ids":["id\"\\\u0000\b\f\n\r\t\u000b\u001f","plain-id"]})";

  for (double bad_pct : non_finite_values) {
    prismd::ProxyCoverageAudit audit{};
    audit.total_active_profiles = 3;
    audit.proxied_profiles = 1;
    audit.direct_profiles = 2;
    audit.coverage_pct = bad_pct;
    audit.authenticated_relays = 1;
    audit.unauthenticated_relays = 0;
    audit.unprotected_profile_ids = {tricky_id, "plain-id"};

    Require(prismd::ProxyCoverageAuditToJson(audit) == expected_audit,
            "ProxyCoverageAuditToJson must escape control bytes and clamp "
            "NaN/+Inf/-Inf coverage_pct to 0.00");
  }
}

void TestDeterminismAcrossRepeatedInvocations() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord p1 =
      store.CreateProfile("DetZeta", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("DetAlpha", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("DetMu", "anc-lin-01", "chromium");
  const prismd::ProfileRecord p4 =
      store.CreateProfile("DetBeta", "anc-win-01", "gecko");

  Require(snapshots.CreateSnapshot(p1, "det-s1").has_value(),
          "det snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p3, "det-s2").has_value(),
          "det snapshot 2 should succeed");

  prismd::ProxyRelayConfig cfg{};
  cfg.profile_id = p2.id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 18110;
  cfg.username = "det-u";
  cfg.password = "det-p";
  Require(relays.StartRelay(cfg).has_value(),
          "starting determinism relay should succeed");

  Require(ledger.Append("det.event", "payload").seq == 1,
          "determinism ledger append should succeed");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "NVIDIA RTX 4070", "UTC"},
      {"anc-mac-01", "macos", "Apple M3", "UTC"},
  };

  const std::string baseline_manifest_json =
      prismd::DaemonReleaseManifestToJson(prismd::BuildDaemonReleaseManifest(
          "0.1.0-dev", store, snapshots, relays, ledger, anchors));
  const prismd::ProxyCoverageAudit baseline_audit =
      prismd::AuditProxyCoverage(store, relays);
  const std::string baseline_audit_json =
      prismd::ProxyCoverageAuditToJson(baseline_audit);

  Require(std::is_sorted(baseline_audit.unprotected_profile_ids.begin(),
                         baseline_audit.unprotected_profile_ids.end()),
          "baseline unprotected_profile_ids must be sorted");
  Require(baseline_audit.unprotected_profile_ids.size() == 3,
          "baseline unprotected_profile_ids should have 3 entries");

  for (int i = 0; i < 16; ++i) {
    const std::string manifest_json =
        prismd::DaemonReleaseManifestToJson(prismd::BuildDaemonReleaseManifest(
            "0.1.0-dev", store, snapshots, relays, ledger, anchors));
    Require(manifest_json == baseline_manifest_json,
            "repeated BuildDaemonReleaseManifest + ToJson must be "
            "byte-identical");

    const prismd::ProxyCoverageAudit audit =
        prismd::AuditProxyCoverage(store, relays);
    const std::string audit_json = prismd::ProxyCoverageAuditToJson(audit);
    Require(audit.unprotected_profile_ids ==
                baseline_audit.unprotected_profile_ids,
            "repeated AuditProxyCoverage unprotected_profile_ids must be "
            "identical");
    Require(audit_json == baseline_audit_json,
            "repeated AuditProxyCoverage + ToJson must be byte-identical");
  }

  relays.StopAll();
}

}  // namespace

int main() {
  TestEmptyStoresManifestAndProxyAudit();
  TestPopulatedFleetLifecycleAndOrphanRelays();
  TestTamperedAuditLedgerPropagation();
  TestVersionStringPropagation();
  TestJsonEscapingAndNonFiniteHardening();
  TestDeterminismAcrossRepeatedInvocations();

  std::cout
      << R"({"suite":"prismd_release_manifest_and_proxy_audit_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
