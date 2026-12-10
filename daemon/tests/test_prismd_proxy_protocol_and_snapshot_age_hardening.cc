// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Proxy Protocol Summary
// and Fleet Profile Snapshot Age & Coverage Report

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_protocol_summary.h"
#include "proxy_relay.h"
#include "snapshot_age_report.h"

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
           ("prismd_pp_sa_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void AssertProxySummaryInvariants(const prismd::ProxyProtocolSummary& summary) {
  Require(summary.profiles_with_proxy + summary.profiles_without_proxy ==
              summary.total_profiles,
          "profiles_with_proxy + profiles_without_proxy must equal total_profiles");
  Require(std::isfinite(summary.relay_coverage_pct),
          "relay_coverage_pct must be finite");
  Require(summary.relay_coverage_pct >= 0.0 &&
              summary.relay_coverage_pct <= 100.0,
          "relay_coverage_pct must be bounded in [0.0, 100.0]");

  std::size_t bucket_sum = 0;
  double pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_protocol.size(); ++i) {
    const auto& b = summary.by_protocol[i];
    Require(b.count > 0, "bucket count must be positive");
    Require(std::isfinite(b.percentage), "bucket percentage must be finite");
    Require(b.percentage >= 0.0 && b.percentage <= 100.0,
            "bucket percentage must be bounded in [0.0, 100.0]");
    bucket_sum += b.count;
    pct_sum += b.percentage;
    if (i > 0) {
      const auto& prev = summary.by_protocol[i - 1];
      const bool ordered =
          (prev.count > b.count) ||
          (prev.count == b.count && prev.protocol < b.protocol);
      Require(ordered,
              "by_protocol must be sorted by count desc then protocol asc");
    }
  }
  Require(bucket_sum == summary.total_profiles,
          "sum of bucket counts must equal total_profiles");
  if (summary.total_profiles == 0) {
    Require(summary.by_protocol.empty(),
            "by_protocol must be empty when total_profiles == 0");
    Require(std::fabs(summary.relay_coverage_pct) < 1e-9,
            "relay_coverage_pct must be 0.0 when total_profiles == 0");
  } else {
    Require(std::fabs(pct_sum - 100.0) < 1e-6,
            "sum of bucket percentages must equal 100.0");
  }
}

void AssertSnapshotReportInvariants(const prismd::SnapshotAgeReport& report) {
  Require(report.total_profiles == report.profiles.size(),
          "total_profiles must match profiles.size()");
  Require(report.profiles_with_snapshots + report.profiles_without_snapshots ==
              report.total_profiles,
          "profiles_with_snapshots + profiles_without_snapshots must equal total_profiles");
  Require(std::isfinite(report.coverage_pct), "coverage_pct must be finite");
  Require(report.coverage_pct >= 0.0 && report.coverage_pct <= 100.0,
          "coverage_pct must be bounded in [0.0, 100.0]");

  std::size_t snap_sum = 0;
  std::size_t with_snaps = 0;
  std::size_t without_snaps = 0;
  for (std::size_t i = 0; i < report.profiles.size(); ++i) {
    const auto& entry = report.profiles[i];
    if (i > 0) {
      Require(report.profiles[i - 1].profile_id < entry.profile_id,
              "profiles must be strictly sorted lexicographically by profile_id");
    }
    snap_sum += entry.snapshot_count;
    if (entry.snapshot_count == 0) {
      ++without_snaps;
      Require(entry.latest_snapshot_id.empty(),
              "missing snapshot entry must have empty latest_snapshot_id");
      Require(entry.status == "missing",
              "zero-snapshot entry status must be missing");
    } else {
      ++with_snaps;
      Require(!entry.latest_snapshot_id.empty(),
              "fresh snapshot entry must have non-empty latest_snapshot_id");
      Require(entry.status == "fresh",
              "non-zero-snapshot entry status must be fresh");
    }
  }
  Require(snap_sum == report.total_snapshots,
          "sum of entry snapshot_count must equal total_snapshots");
  Require(with_snaps == report.profiles_with_snapshots,
          "counted with_snaps must match report.profiles_with_snapshots");
  Require(without_snaps == report.profiles_without_snapshots,
          "counted without_snaps must match report.profiles_without_snapshots");
}

void TestEmptyStoresAndAllDeletedExclusion() {
  ScopedTempDir temp_dir("empty_and_deleted");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  // 1. Completely empty stores.
  const auto empty_proxy = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(empty_proxy);
  Require(empty_proxy.total_profiles == 0 && empty_proxy.active_relays == 0,
          "empty proxy summary must have zero profiles and zero relays");
  Require(prismd::ProxyProtocolSummaryToJson(empty_proxy) ==
              R"({"total_profiles":0,"profiles_with_proxy":0,"profiles_without_proxy":0,"active_relays":0,"relay_coverage_pct":0.00,"by_protocol":[]})",
          "empty proxy summary JSON mismatch");

  const auto empty_snap = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(empty_snap);
  Require(empty_snap.total_profiles == 0 && empty_snap.total_snapshots == 0,
          "empty snapshot report must have zero profiles and zero snapshots");
  Require(prismd::SnapshotAgeReportToJson(empty_snap) ==
              R"({"total_profiles":0,"profiles_with_snapshots":0,"profiles_without_snapshots":0,"total_snapshots":0,"coverage_pct":0.00,"profiles":[]})",
          "empty snapshot report JSON mismatch");

  // 2. Orphan active relay with no matching profile in store.
  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = "orphan-nonexistent-profile";
  orphan_cfg.upstream_scheme = "socks5";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 1080;
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "starting orphan relay should succeed");

  const auto orphan_proxy = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(orphan_proxy);
  Require(orphan_proxy.total_profiles == 0,
          "orphan relay must not inflate total_profiles");
  Require(orphan_proxy.active_relays == 1,
          "orphan relay must be reflected in active_relays");
  Require(orphan_proxy.profiles_with_proxy == 0 &&
              orphan_proxy.profiles_without_proxy == 0,
          "orphan relay must not count as a profile with proxy");
  Require(orphan_proxy.by_protocol.empty(),
          "orphan relay must not emit protocol buckets when total_profiles == 0");

  // 3. Create profile, attach relay & snapshot, then delete the profile.
  const prismd::ProfileRecord doomed = store.CreateProfile(
      "DoomedProfile", "real-windows11-rtx4070-us", "chromium");
  Require(!doomed.id.empty(), "doomed profile id should be non-empty");

  prismd::ProxyRelayConfig doomed_cfg{};
  doomed_cfg.profile_id = doomed.id;
  doomed_cfg.upstream_scheme = "http";
  doomed_cfg.upstream_host = "127.0.0.1";
  doomed_cfg.upstream_port = 8080;
  Require(relays.StartRelay(doomed_cfg).has_value(),
          "starting relay for doomed profile should succeed");
  Require(snapshots.CreateSnapshot(doomed, "pre-delete").has_value(),
          "creating snapshot for doomed profile should succeed");

  Require(store.DeleteProfile(doomed.id), "deleting doomed profile should succeed");

  const auto all_deleted_proxy = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(all_deleted_proxy);
  Require(all_deleted_proxy.total_profiles == 0 &&
              all_deleted_proxy.active_relays == 2,
          "deleted profile must be excluded while active_relays counts running relays");

  const auto all_deleted_snap = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(all_deleted_snap);
  Require(all_deleted_snap.total_profiles == 0 &&
              all_deleted_snap.total_snapshots == 0,
          "deleted profile and its snapshots must be excluded from snapshot report");

  relays.StopAll();
}

void TestPopulatedRelaysLifecycleAndBuckets() {
  ScopedTempDir temp_dir("populated_relays");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const auto p1 =
      store.CreateProfile("RelayOne", "real-windows11-rtx4070-us", "chromium");
  const auto p2 =
      store.CreateProfile("RelayTwo", "real-macos15-m3pro-us", "chromium");
  const auto p3 =
      store.CreateProfile("RelayThree", "real-linux-rtx4080-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profiles must have non-empty ids");

  // Unsupported schemes must be rejected cleanly.
  for (const char* bad_scheme : {"https", "socks4", "", "ftp"}) {
    prismd::ProxyRelayConfig bad_cfg{};
    bad_cfg.profile_id = p1.id;
    bad_cfg.upstream_scheme = bad_scheme;
    bad_cfg.upstream_host = "127.0.0.1";
    bad_cfg.upstream_port = 8443;
    Require(!relays.StartRelay(bad_cfg).has_value(),
            "unsupported relay scheme must fail to start");
  }

  // Start 1 http and 1 socks5 relay; p3 stays direct (1/3 each, tie-break order: direct, http, socks5).
  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "socks5";
  cfg1.upstream_host = "127.0.0.1";
  cfg1.upstream_port = 1080;
  Require(relays.StartRelay(cfg1).has_value(), "p1 socks5 relay should start");

  prismd::ProxyRelayConfig cfg2{};
  cfg2.profile_id = p2.id;
  cfg2.upstream_scheme = "http";
  cfg2.upstream_host = "127.0.0.1";
  cfg2.upstream_port = 8080;
  Require(relays.StartRelay(cfg2).has_value(), "p2 http relay should start");

  const auto s1 = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(s1);
  Require(s1.total_profiles == 3 && s1.profiles_with_proxy == 2 &&
              s1.profiles_without_proxy == 1 && s1.active_relays == 2,
          "s1 counts mismatch");
  Require(s1.by_protocol.size() == 3, "s1 should have 3 equal buckets");
  Require(s1.by_protocol[0].protocol == "direct" &&
              s1.by_protocol[1].protocol == "http" &&
              s1.by_protocol[2].protocol == "socks5",
          "equal-count buckets must sort alphabetically: direct, http, socks5");
  const std::string s1_json = prismd::ProxyProtocolSummaryToJson(s1);
  Require(s1_json ==
              R"({"total_profiles":3,"profiles_with_proxy":2,"profiles_without_proxy":1,"active_relays":2,"relay_coverage_pct":66.67,"by_protocol":[{"protocol":"direct","count":1,"percentage":33.33},{"protocol":"http","count":1,"percentage":33.33},{"protocol":"socks5","count":1,"percentage":33.33}]})",
          "s1 JSON rounding and order mismatch");

  // Reassign p2 from http to socks5 (replaces existing relay for p2).
  prismd::ProxyRelayConfig cfg2_socks{};
  cfg2_socks.profile_id = p2.id;
  cfg2_socks.upstream_scheme = "socks5";
  cfg2_socks.upstream_host = "127.0.0.1";
  cfg2_socks.upstream_port = 1081;
  Require(relays.StartRelay(cfg2_socks).has_value(),
          "replacing p2 relay with socks5 should succeed");

  const auto s2 = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(s2);
  Require(s2.active_relays == 2 && s2.profiles_with_proxy == 2,
          "replacing relay must not duplicate active_relays");
  Require(s2.by_protocol.size() == 2 &&
              s2.by_protocol[0].protocol == "socks5" &&
              s2.by_protocol[0].count == 2 &&
              s2.by_protocol[1].protocol == "direct" &&
              s2.by_protocol[1].count == 1,
          "s2 should have socks5(2) then direct(1)");

  // Stop p1 relay -> 1 socks5, 2 direct.
  Require(relays.StopRelay(p1.id), "StopRelay(p1.id) should succeed");
  const auto s3 = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(s3);
  Require(s3.active_relays == 1 && s3.profiles_with_proxy == 1 &&
              s3.profiles_without_proxy == 2,
          "s3 counts after StopRelay mismatch");
  Require(s3.by_protocol.size() == 2 &&
              s3.by_protocol[0].protocol == "direct" &&
              s3.by_protocol[0].count == 2 &&
              s3.by_protocol[1].protocol == "socks5" &&
              s3.by_protocol[1].count == 1,
          "s3 should have direct(2) then socks5(1)");

  // StopAll -> 0% relay coverage, 100% direct.
  relays.StopAll();
  const auto s4 = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(s4);
  Require(s4.active_relays == 0 && s4.profiles_with_proxy == 0 &&
              s4.profiles_without_proxy == 3 &&
              std::fabs(s4.relay_coverage_pct) < 1e-9,
          "s4 after StopAll should have 0% coverage");
  Require(s4.by_protocol.size() == 1 &&
              s4.by_protocol[0].protocol == "direct" &&
              s4.by_protocol[0].count == 3 &&
              std::fabs(s4.by_protocol[0].percentage - 100.0) < 1e-9,
          "s4 after StopAll should have single direct(3, 100%) bucket");
}

void TestPopulatedSnapshotsAndAgeBounds() {
  ScopedTempDir temp_dir("populated_snapshots");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const auto p_alpha =
      store.CreateProfile("Alpha", "real-windows11-rtx4070-us", "chromium");
  const auto p_beta =
      store.CreateProfile("Beta", "real-macos15-m3pro-us", "chromium");
  const auto p_gamma =
      store.CreateProfile("Gamma", "real-linux-rtx4080-de", "gecko");
  Require(!p_alpha.id.empty() && !p_beta.id.empty() && !p_gamma.id.empty(),
          "profiles must be created with valid ids");

  // Stage 0: 0 snapshots -> 0.00% coverage, all missing.
  const auto r0 = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(r0);
  Require(r0.total_profiles == 3 && r0.profiles_with_snapshots == 0 &&
              r0.profiles_without_snapshots == 3 && r0.total_snapshots == 0 &&
              std::fabs(r0.coverage_pct) < 1e-9,
          "stage 0 should have 0% coverage");

  // Stage 1: 1 snapshot on p_alpha -> 33.33% coverage.
  const auto a1 = snapshots.CreateSnapshot(p_alpha, "snap-a1");
  Require(a1.has_value() &&
              snapshots.VerifySnapshot(p_alpha.id, a1->snapshot_id),
          "a1 snapshot should create and verify");
  const auto r1 = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(r1);
  Require(r1.profiles_with_snapshots == 1 &&
              r1.profiles_without_snapshots == 2 && r1.total_snapshots == 1 &&
              std::fabs(r1.coverage_pct - (100.0 / 3.0)) < 1e-6,
          "stage 1 should have 33.33% coverage");
  Require(prismd::SnapshotAgeReportToJson(r1).find(R"("coverage_pct":33.33)") !=
              std::string::npos,
          "stage 1 JSON should format 1/3 coverage as 33.33");

  // Stage 2: Add 4 more snapshots to p_alpha (5 total) -> coverage stays 33.33%, latest updates.
  for (int i = 2; i <= 5; ++i) {
    const auto sn =
        snapshots.CreateSnapshot(p_alpha, "snap-a" + std::to_string(i));
    Require(sn.has_value(), "incremental snapshot creation should succeed");
  }
  const auto alpha_listed = snapshots.ListSnapshots(p_alpha.id);
  Require(alpha_listed.size() == 5, "p_alpha should have 5 snapshots");
  const std::string alpha_latest = alpha_listed.back().snapshot_id;

  const auto r2 = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(r2);
  Require(r2.profiles_with_snapshots == 1 && r2.total_snapshots == 5 &&
              std::fabs(r2.coverage_pct - (100.0 / 3.0)) < 1e-6,
          "adding snapshots to an already-covered profile must not exceed 1/3 coverage");
  bool checked_alpha = false;
  for (const auto& entry : r2.profiles) {
    if (entry.profile_id == p_alpha.id) {
      checked_alpha = true;
      Require(entry.snapshot_count == 5 &&
                  entry.latest_snapshot_id == alpha_latest &&
                  entry.status == "fresh",
              "p_alpha entry must reflect 5 snapshots and latest snapshot_id");
    }
  }
  Require(checked_alpha, "p_alpha must be present in report");

  // Stage 3: Cover p_beta and p_gamma -> 100.00% coverage upper bound.
  const auto b1 = snapshots.CreateSnapshot(p_beta, "snap-b1");
  const auto g1 = snapshots.CreateSnapshot(p_gamma, "snap-g1");
  Require(b1.has_value() && g1.has_value(),
          "p_beta and p_gamma snapshots should succeed");
  const auto r3 = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(r3);
  Require(r3.profiles_with_snapshots == 3 &&
              r3.profiles_without_snapshots == 0 && r3.total_snapshots == 7 &&
              std::fabs(r3.coverage_pct - 100.0) < 1e-9,
          "stage 3 must reach exact 100.0% coverage upper bound");
  Require(prismd::SnapshotAgeReportToJson(r3).find(R"("coverage_pct":100.00)") !=
              std::string::npos,
          "stage 3 JSON should format 100% coverage as 100.00");
}

void TestJsonEscapingAndNonFiniteBounds() {
  // 1. ProxyProtocolSummaryToJson escaping + non-finite clamping.
  prismd::ProxyProtocolSummary proxy_custom{};
  proxy_custom.total_profiles = 3;
  proxy_custom.profiles_with_proxy = 3;
  proxy_custom.profiles_without_proxy = 0;
  proxy_custom.active_relays = 3;
  proxy_custom.relay_coverage_pct = -std::numeric_limits<double>::infinity();

  std::string ctrl_proto("a\"\\");
  ctrl_proto.push_back('\b');
  ctrl_proto.push_back('\f');
  ctrl_proto.push_back('\n');
  ctrl_proto.push_back('\r');
  ctrl_proto.push_back('\t');
  ctrl_proto.push_back('\0');
  ctrl_proto.push_back('\x01');
  ctrl_proto.push_back('\x1b');
  ctrl_proto.push_back('\x1f');

  proxy_custom.by_protocol.push_back(
      {ctrl_proto, 1, std::numeric_limits<double>::quiet_NaN()});
  proxy_custom.by_protocol.push_back(
      {"utf8-\xC3\xA9", 1, std::numeric_limits<double>::infinity()});
  proxy_custom.by_protocol.push_back(
      {"socks5", 1, -std::numeric_limits<double>::infinity()});

  const std::string expected_proxy_json =
      "{\"total_profiles\":3,\"profiles_with_proxy\":3,\"profiles_without_proxy\":0,"
      "\"active_relays\":3,\"relay_coverage_pct\":0.00,\"by_protocol\":["
      "{\"protocol\":\"a\\\"\\\\\\b\\f\\n\\r\\t\\u0000\\u0001\\u001b\\u001f\",\"count\":1,\"percentage\":0.00},"
      "{\"protocol\":\"utf8-\xC3\xA9\",\"count\":1,\"percentage\":0.00},"
      "{\"protocol\":\"socks5\",\"count\":1,\"percentage\":0.00}]}";
  Require(prismd::ProxyProtocolSummaryToJson(proxy_custom) == expected_proxy_json,
          "ProxyProtocolSummaryToJson escaping and non-finite clamping mismatch");

  // 2. SnapshotAgeReportToJson escaping + non-finite clamping.
  prismd::SnapshotAgeReport snap_custom{};
  snap_custom.total_profiles = 1;
  snap_custom.profiles_with_snapshots = 1;
  snap_custom.profiles_without_snapshots = 0;
  snap_custom.total_snapshots = 1;
  snap_custom.coverage_pct = std::numeric_limits<double>::infinity();

  prismd::ProfileSnapshotAgeEntry entry{};
  entry.profile_id = "id\"\\";
  entry.profile_id.push_back('\x1f');
  entry.name = "n\b\f\n\r\t";
  entry.name.push_back('\0');
  entry.name.push_back('\x02');
  entry.snapshot_count = 1;
  entry.latest_snapshot_id = "snap\"\\id";
  entry.status = "fresh\n\t\"";
  snap_custom.profiles.push_back(entry);

  const std::string expected_snap_json =
      "{\"total_profiles\":1,\"profiles_with_snapshots\":1,\"profiles_without_snapshots\":0,"
      "\"total_snapshots\":1,\"coverage_pct\":0.00,\"profiles\":[{"
      "\"profile_id\":\"id\\\"\\\\\\u001f\","
      "\"name\":\"n\\b\\f\\n\\r\\t\\u0000\\u0002\","
      "\"snapshot_count\":1,"
      "\"latest_snapshot_id\":\"snap\\\"\\\\id\","
      "\"status\":\"fresh\\n\\t\\\"\"}]}";
  Require(prismd::SnapshotAgeReportToJson(snap_custom) == expected_snap_json,
          "SnapshotAgeReportToJson escaping and non-finite clamping mismatch");

  // 3. End-to-end escaping through ProfileStore -> BuildSnapshotAgeReport -> JSON.
  ScopedTempDir temp_dir("e2e_escaping");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const std::string tricky_name = "Ops \"Quote\" \\ Slash\tTab\nNewline";
  const auto p = store.CreateProfile(
      tricky_name, "real-windows11-rtx4070-us", "chromium");
  Require(!p.id.empty(), "profile with special chars in name should create");

  const auto report = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(report);
  const std::string json = prismd::SnapshotAgeReportToJson(report);
  Require(json.find(R"("name":"Ops \"Quote\" \\ Slash\tTab\nNewline")") !=
              std::string::npos,
          "end-to-end SnapshotAgeReportToJson must escape profile name");
  Require(json.find('\n') == std::string::npos &&
              json.find('\t') == std::string::npos,
          "serialized JSON must not contain raw unescaped newline or tab");
}

void TestDeterminismAcrossRepeatedBuilds() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  // Create profiles in reverse alphabetical name order.
  const auto p_z =
      store.CreateProfile("Zulu", "real-windows11-rtx4070-us", "chromium");
  const auto p_m =
      store.CreateProfile("Mike", "real-macos15-m3pro-us", "chromium");
  const auto p_a =
      store.CreateProfile("Alpha", "real-linux-rtx4080-de", "gecko");
  const auto p_b =
      store.CreateProfile("Bravo", "real-windows11-rtx4070-us", "chromium");
  Require(!p_z.id.empty() && !p_m.id.empty() && !p_a.id.empty() &&
              !p_b.id.empty(),
          "all determinism test profiles must have non-empty ids");

  // Start tied relays: 1 http, 1 socks5, 2 direct.
  prismd::ProxyRelayConfig cfg_z{};
  cfg_z.profile_id = p_z.id;
  cfg_z.upstream_scheme = "socks5";
  cfg_z.upstream_host = "127.0.0.1";
  cfg_z.upstream_port = 1080;
  Require(relays.StartRelay(cfg_z).has_value(), "z relay should start");

  prismd::ProxyRelayConfig cfg_a{};
  cfg_a.profile_id = p_a.id;
  cfg_a.upstream_scheme = "http";
  cfg_a.upstream_host = "127.0.0.1";
  cfg_a.upstream_port = 8080;
  Require(relays.StartRelay(cfg_a).has_value(), "a relay should start");

  // Create snapshots on a subset of profiles.
  Require(snapshots.CreateSnapshot(p_z, "z-1").has_value(), "z-1 snap");
  Require(snapshots.CreateSnapshot(p_z, "z-2").has_value(), "z-2 snap");
  Require(snapshots.CreateSnapshot(p_a, "a-1").has_value(), "a-1 snap");

  const auto baseline_proxy = prismd::BuildProxyProtocolSummary(store, relays);
  AssertProxySummaryInvariants(baseline_proxy);
  const std::string baseline_proxy_json =
      prismd::ProxyProtocolSummaryToJson(baseline_proxy);

  const auto baseline_snap = prismd::BuildSnapshotAgeReport(store, snapshots);
  AssertSnapshotReportInvariants(baseline_snap);
  const std::string baseline_snap_json =
      prismd::SnapshotAgeReportToJson(baseline_snap);

  for (int iter = 0; iter < 10; ++iter) {
    const auto p_cur = prismd::BuildProxyProtocolSummary(store, relays);
    AssertProxySummaryInvariants(p_cur);
    Require(prismd::ProxyProtocolSummaryToJson(p_cur) == baseline_proxy_json,
            "ProxyProtocolSummaryToJson must be byte-for-byte deterministic");
    Require(p_cur.by_protocol.size() == baseline_proxy.by_protocol.size(),
            "by_protocol size must be deterministic");
    for (std::size_t i = 0; i < p_cur.by_protocol.size(); ++i) {
      Require(p_cur.by_protocol[i].protocol ==
                      baseline_proxy.by_protocol[i].protocol &&
                  p_cur.by_protocol[i].count ==
                      baseline_proxy.by_protocol[i].count,
              "by_protocol bucket order and counts must be deterministic");
    }

    const auto s_cur = prismd::BuildSnapshotAgeReport(store, snapshots);
    AssertSnapshotReportInvariants(s_cur);
    Require(prismd::SnapshotAgeReportToJson(s_cur) == baseline_snap_json,
            "SnapshotAgeReportToJson must be byte-for-byte deterministic");
    Require(s_cur.profiles.size() == baseline_snap.profiles.size(),
            "snapshot report profiles size must be deterministic");
    for (std::size_t i = 0; i < s_cur.profiles.size(); ++i) {
      Require(s_cur.profiles[i].profile_id ==
                      baseline_snap.profiles[i].profile_id &&
                  s_cur.profiles[i].snapshot_count ==
                      baseline_snap.profiles[i].snapshot_count &&
                  s_cur.profiles[i].latest_snapshot_id ==
                      baseline_snap.profiles[i].latest_snapshot_id &&
                  s_cur.profiles[i].status == baseline_snap.profiles[i].status,
              "snapshot report entries must be deterministic");
    }
  }

  relays.StopAll();
}

}  // namespace

int main() {
  TestEmptyStoresAndAllDeletedExclusion();
  TestPopulatedRelaysLifecycleAndBuckets();
  TestPopulatedSnapshotsAndAgeBounds();
  TestJsonEscapingAndNonFiniteBounds();
  TestDeterminismAcrossRepeatedBuilds();

  std::cout
      << R"({"suite":"prismd_proxy_protocol_and_snapshot_age_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
