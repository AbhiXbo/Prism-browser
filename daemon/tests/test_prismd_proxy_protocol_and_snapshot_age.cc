// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Proxy Protocol Summary Aggregator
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
           ("prismd_pp_sa_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestProxyProtocolSummaryEmptyStore() {
  ScopedTempDir temp_dir("proxy_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProxyProtocolSummary summary =
      prismd::BuildProxyProtocolSummary(store, relays);

  Require(summary.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(summary.profiles_with_proxy == 0,
          "empty store profiles_with_proxy should be 0");
  Require(summary.profiles_without_proxy == 0,
          "empty store profiles_without_proxy should be 0");
  Require(summary.active_relays == 0,
          "empty store active_relays should be 0");
  Require(std::fabs(summary.relay_coverage_pct - 0.0) < 1e-9,
          "empty store relay_coverage_pct should be 0.0");
  Require(summary.by_protocol.empty(),
          "empty store by_protocol should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"profiles_with_proxy":0,"profiles_without_proxy":0,"active_relays":0,"relay_coverage_pct":0.00,"by_protocol":[]})";
  Require(prismd::ProxyProtocolSummaryToJson(summary) == expected_json,
          "empty ProxyProtocolSummaryToJson should match canonical JSON");
}

void TestProxyProtocolSummaryDirectOnly() {
  ScopedTempDir temp_dir("proxy_direct");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord profile = store.CreateProfile(
      "DirectOnlyProfile", "real-windows11-rtx4070-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");

  const prismd::ProxyProtocolSummary summary =
      prismd::BuildProxyProtocolSummary(store, relays);

  Require(summary.total_profiles == 1, "direct-only total_profiles should be 1");
  Require(summary.profiles_with_proxy == 0,
          "direct-only profiles_with_proxy should be 0");
  Require(summary.profiles_without_proxy == 1,
          "direct-only profiles_without_proxy should be 1");
  Require(summary.active_relays == 0, "direct-only active_relays should be 0");
  Require(std::fabs(summary.relay_coverage_pct - 0.0) < 1e-9,
          "direct-only relay_coverage_pct should be 0.0");
  Require(summary.by_protocol.size() == 1,
          "direct-only by_protocol should contain 1 bucket");
  Require(summary.by_protocol[0].protocol == "direct" &&
              summary.by_protocol[0].count == 1 &&
              std::fabs(summary.by_protocol[0].percentage - 100.0) < 1e-9,
          "direct-only bucket should be direct with count 1 (100%)");

  const std::string expected_json =
      R"({"total_profiles":1,"profiles_with_proxy":0,"profiles_without_proxy":1,"active_relays":0,"relay_coverage_pct":0.00,"by_protocol":[{"protocol":"direct","count":1,"percentage":100.00}]})";
  Require(prismd::ProxyProtocolSummaryToJson(summary) == expected_json,
          "direct-only ProxyProtocolSummaryToJson should match canonical JSON");
}

void TestProxyProtocolSummaryMixedProfilesAndOrder() {
  ScopedTempDir temp_dir("proxy_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p_socks1 = store.CreateProfile(
      "SocksProfileOne", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_socks2 = store.CreateProfile(
      "SocksProfileTwo", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p_http1 = store.CreateProfile(
      "HttpProfileOne", "real-linux-rtx4080-de", "gecko");
  const prismd::ProfileRecord p_direct = store.CreateProfile(
      "DirectProfile", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedProfile", "real-windows11-rtx4070-us", "chromium");

  Require(!p_socks1.id.empty() && !p_socks2.id.empty() && !p_http1.id.empty() &&
              !p_direct.id.empty() && !p_deleted.id.empty(),
          "all created profiles should have non-empty ids");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted should succeed");

  prismd::ProxyRelayConfig socks1_cfg{};
  socks1_cfg.profile_id = p_socks1.id;
  socks1_cfg.upstream_scheme = "socks5";
  socks1_cfg.upstream_host = "127.0.0.1";
  socks1_cfg.upstream_port = 1080;
  Require(relays.StartRelay(socks1_cfg).has_value(),
          "starting socks5 relay 1 should succeed");

  prismd::ProxyRelayConfig socks2_cfg{};
  socks2_cfg.profile_id = p_socks2.id;
  socks2_cfg.upstream_scheme = "socks5";
  socks2_cfg.upstream_host = "127.0.0.1";
  socks2_cfg.upstream_port = 1081;
  Require(relays.StartRelay(socks2_cfg).has_value(),
          "starting socks5 relay 2 should succeed");

  prismd::ProxyRelayConfig http1_cfg{};
  http1_cfg.profile_id = p_http1.id;
  http1_cfg.upstream_scheme = "http";
  http1_cfg.upstream_host = "127.0.0.1";
  http1_cfg.upstream_port = 8080;
  Require(relays.StartRelay(http1_cfg).has_value(),
          "starting http relay 1 should succeed");

  // ProxyRelayManager only accepts "http" or "socks5"; attempting "https"
  // must fail cleanly and leave p_direct in the "direct" bucket.
  prismd::ProxyRelayConfig https_cfg{};
  https_cfg.profile_id = p_direct.id;
  https_cfg.upstream_scheme = "https";
  https_cfg.upstream_host = "127.0.0.1";
  https_cfg.upstream_port = 8443;
  Require(!relays.StartRelay(https_cfg).has_value(),
          "starting unsupported https relay should return nullopt");

  const prismd::ProxyProtocolSummary summary =
      prismd::BuildProxyProtocolSummary(store, relays);

  Require(summary.total_profiles == 4,
          "mixed total_profiles should exclude deleted profile");
  Require(summary.profiles_with_proxy == 3,
          "mixed profiles_with_proxy should be 3");
  Require(summary.profiles_without_proxy == 1,
          "mixed profiles_without_proxy should be 1");
  Require(summary.active_relays == 3, "mixed active_relays should be 3");
  Require(std::fabs(summary.relay_coverage_pct - 75.0) < 1e-9,
          "mixed relay_coverage_pct should be 75.0");

  // Verify deterministic bucket order: count descending, then protocol ascending.
  // socks5 (2) -> direct (1) -> http (1) because "direct" < "http".
  Require(summary.by_protocol.size() == 3,
          "mixed by_protocol should have 3 buckets");
  Require(summary.by_protocol[0].protocol == "socks5" &&
              summary.by_protocol[0].count == 2 &&
              std::fabs(summary.by_protocol[0].percentage - 50.0) < 1e-9,
          "first bucket should be socks5 with count 2 (50%)");
  Require(summary.by_protocol[1].protocol == "direct" &&
              summary.by_protocol[1].count == 1 &&
              std::fabs(summary.by_protocol[1].percentage - 25.0) < 1e-9,
          "second bucket should be direct with count 1 (25%)");
  Require(summary.by_protocol[2].protocol == "http" &&
              summary.by_protocol[2].count == 1 &&
              std::fabs(summary.by_protocol[2].percentage - 25.0) < 1e-9,
          "third bucket should be http with count 1 (25%)");

  const std::string expected_json =
      R"({"total_profiles":4,"profiles_with_proxy":3,"profiles_without_proxy":1,"active_relays":3,"relay_coverage_pct":75.00,"by_protocol":[{"protocol":"socks5","count":2,"percentage":50.00},{"protocol":"direct","count":1,"percentage":25.00},{"protocol":"http","count":1,"percentage":25.00}]})";
  Require(prismd::ProxyProtocolSummaryToJson(summary) == expected_json,
          "mixed ProxyProtocolSummaryToJson should match canonical JSON");

  // Add a second http relay to test tie-breaking between http (2) and socks5 (2).
  prismd::ProxyRelayConfig http2_cfg{};
  http2_cfg.profile_id = p_direct.id;
  http2_cfg.upstream_scheme = "http";
  http2_cfg.upstream_host = "127.0.0.1";
  http2_cfg.upstream_port = 8081;
  Require(relays.StartRelay(http2_cfg).has_value(),
          "starting second http relay should succeed");

  const prismd::ProxyProtocolSummary tied_summary =
      prismd::BuildProxyProtocolSummary(store, relays);

  Require(tied_summary.total_profiles == 4, "tied total_profiles should be 4");
  Require(tied_summary.profiles_with_proxy == 4,
          "tied profiles_with_proxy should be 4");
  Require(tied_summary.profiles_without_proxy == 0,
          "tied profiles_without_proxy should be 0");
  Require(tied_summary.active_relays == 4, "tied active_relays should be 4");
  Require(std::fabs(tied_summary.relay_coverage_pct - 100.0) < 1e-9,
          "tied relay_coverage_pct should be 100.0");
  Require(tied_summary.by_protocol.size() == 2,
          "tied by_protocol should have 2 buckets");
  Require(tied_summary.by_protocol[0].protocol == "http" &&
              tied_summary.by_protocol[0].count == 2 &&
              std::fabs(tied_summary.by_protocol[0].percentage - 50.0) < 1e-9,
          "tied first bucket should be http (alphabetically before socks5)");
  Require(tied_summary.by_protocol[1].protocol == "socks5" &&
              tied_summary.by_protocol[1].count == 2 &&
              std::fabs(tied_summary.by_protocol[1].percentage - 50.0) < 1e-9,
          "tied second bucket should be socks5");

  const std::string expected_tied_json =
      R"({"total_profiles":4,"profiles_with_proxy":4,"profiles_without_proxy":0,"active_relays":4,"relay_coverage_pct":100.00,"by_protocol":[{"protocol":"http","count":2,"percentage":50.00},{"protocol":"socks5","count":2,"percentage":50.00}]})";
  Require(prismd::ProxyProtocolSummaryToJson(tied_summary) == expected_tied_json,
          "tied ProxyProtocolSummaryToJson should match canonical JSON");

  relays.StopAll();
}

void TestProxyProtocolSummaryToJsonHttpsAndEscaping() {
  prismd::ProxyProtocolSummary mixed{};
  mixed.total_profiles = 5;
  mixed.profiles_with_proxy = 4;
  mixed.profiles_without_proxy = 1;
  mixed.active_relays = 4;
  mixed.relay_coverage_pct = 80.0;
  mixed.by_protocol = {
      {"http", 2, 40.0},
      {"direct", 1, 20.0},
      {"https", 1, 20.0},
      {"socks5", 1, 20.0},
  };

  const std::string expected_mixed_json =
      R"({"total_profiles":5,"profiles_with_proxy":4,"profiles_without_proxy":1,"active_relays":4,"relay_coverage_pct":80.00,"by_protocol":[{"protocol":"http","count":2,"percentage":40.00},{"protocol":"direct","count":1,"percentage":20.00},{"protocol":"https","count":1,"percentage":20.00},{"protocol":"socks5","count":1,"percentage":20.00}]})";
  Require(prismd::ProxyProtocolSummaryToJson(mixed) == expected_mixed_json,
          "ProxyProtocolSummaryToJson should serialize mixed http/https/socks5/direct buckets");

  prismd::ProxyProtocolSummary custom{};
  custom.total_profiles = 1;
  custom.profiles_with_proxy = 1;
  custom.profiles_without_proxy = 0;
  custom.active_relays = 1;
  custom.relay_coverage_pct = std::numeric_limits<double>::quiet_NaN();

  prismd::ProxyProtocolBucket bucket{};
  bucket.protocol = "proto\"\\\b\f\n\r\t";
  bucket.protocol.push_back('\x07');
  bucket.count = 1;
  bucket.percentage = std::numeric_limits<double>::infinity();
  custom.by_protocol.push_back(bucket);

  const std::string expected_escaped_json =
      R"({"total_profiles":1,"profiles_with_proxy":1,"profiles_without_proxy":0,"active_relays":1,"relay_coverage_pct":0.00,"by_protocol":[{"protocol":"proto\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00}]})";
  Require(prismd::ProxyProtocolSummaryToJson(custom) == expected_escaped_json,
          "ProxyProtocolSummaryToJson must escape special chars and clamp non-finite doubles to 0.00");
}

void TestSnapshotAgeReportEmptyStore() {
  ScopedTempDir temp_dir("snap_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::SnapshotAgeReport report =
      prismd::BuildSnapshotAgeReport(store, snapshots);

  Require(report.total_profiles == 0,
          "empty snapshot report total_profiles should be 0");
  Require(report.profiles_with_snapshots == 0,
          "empty snapshot report profiles_with_snapshots should be 0");
  Require(report.profiles_without_snapshots == 0,
          "empty snapshot report profiles_without_snapshots should be 0");
  Require(report.total_snapshots == 0,
          "empty snapshot report total_snapshots should be 0");
  Require(std::fabs(report.coverage_pct - 0.0) < 1e-9,
          "empty snapshot report coverage_pct should be 0.0");
  Require(report.profiles.empty(),
          "empty snapshot report profiles should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"profiles_with_snapshots":0,"profiles_without_snapshots":0,"total_snapshots":0,"coverage_pct":0.00,"profiles":[]})";
  Require(prismd::SnapshotAgeReportToJson(report) == expected_json,
          "empty SnapshotAgeReportToJson should match canonical JSON");
}

void TestSnapshotAgeReportProfileWithoutSnapshots() {
  ScopedTempDir temp_dir("snap_missing");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord profile = store.CreateProfile(
      "MissingSnapProfile", "real-windows11-rtx4070-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");

  const prismd::SnapshotAgeReport report =
      prismd::BuildSnapshotAgeReport(store, snapshots);

  Require(report.total_profiles == 1, "total_profiles should be 1");
  Require(report.profiles_with_snapshots == 0,
          "profiles_with_snapshots should be 0");
  Require(report.profiles_without_snapshots == 1,
          "profiles_without_snapshots should be 1");
  Require(report.total_snapshots == 0, "total_snapshots should be 0");
  Require(std::fabs(report.coverage_pct - 0.0) < 1e-9,
          "coverage_pct should be 0.0");
  Require(report.profiles.size() == 1, "profiles should contain 1 entry");

  const prismd::ProfileSnapshotAgeEntry& entry = report.profiles[0];
  Require(entry.profile_id == profile.id, "entry profile_id should match");
  Require(entry.name == "MissingSnapProfile", "entry name should match");
  Require(entry.snapshot_count == 0, "entry snapshot_count should be 0");
  Require(entry.latest_snapshot_id.empty(),
          "entry latest_snapshot_id should be empty when missing");
  Require(entry.status == "missing", "entry status should be missing");

  const std::string expected_json =
      R"({"total_profiles":1,"profiles_with_snapshots":0,"profiles_without_snapshots":1,"total_snapshots":0,"coverage_pct":0.00,"profiles":[{"profile_id":")" +
      profile.id +
      R"(","name":"MissingSnapProfile","snapshot_count":0,"latest_snapshot_id":"","status":"missing"}]})";
  Require(prismd::SnapshotAgeReportToJson(report) == expected_json,
          "missing-snapshot SnapshotAgeReportToJson should match canonical JSON");
}

void TestSnapshotAgeReportProfileWithSnapshots() {
  ScopedTempDir temp_dir("snap_fresh");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord profile = store.CreateProfile(
      "FreshSnapProfile", "real-macos15-m3pro-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");

  const auto snap1 = snapshots.CreateSnapshot(profile, "initial");
  const auto snap2 = snapshots.CreateSnapshot(profile, "post-login");
  Require(snap1.has_value() && snap2.has_value(),
          "creating two snapshots should succeed");
  Require(!snap1->snapshot_id.empty() && !snap2->snapshot_id.empty(),
          "created snapshot ids should be non-empty");

  const std::vector<prismd::SnapshotRecord> listed =
      snapshots.ListSnapshots(profile.id);
  Require(listed.size() == 2, "ListSnapshots should return 2 snapshots");
  const std::string expected_latest_id = listed.back().snapshot_id;

  const prismd::SnapshotAgeReport report =
      prismd::BuildSnapshotAgeReport(store, snapshots);

  Require(report.total_profiles == 1, "total_profiles should be 1");
  Require(report.profiles_with_snapshots == 1,
          "profiles_with_snapshots should be 1");
  Require(report.profiles_without_snapshots == 0,
          "profiles_without_snapshots should be 0");
  Require(report.total_snapshots == 2, "total_snapshots should be 2");
  Require(std::fabs(report.coverage_pct - 100.0) < 1e-9,
          "coverage_pct should be 100.0");
  Require(report.profiles.size() == 1, "profiles should contain 1 entry");

  const prismd::ProfileSnapshotAgeEntry& entry = report.profiles[0];
  Require(entry.profile_id == profile.id, "entry profile_id should match");
  Require(entry.name == "FreshSnapProfile", "entry name should match");
  Require(entry.snapshot_count == 2, "entry snapshot_count should be 2");
  Require(!entry.latest_snapshot_id.empty(),
          "entry latest_snapshot_id should be non-empty");
  Require(entry.latest_snapshot_id == expected_latest_id,
          "entry latest_snapshot_id should match last sorted snapshot");
  Require(entry.status == "fresh", "entry status should be fresh");

  const std::string expected_json =
      R"({"total_profiles":1,"profiles_with_snapshots":1,"profiles_without_snapshots":0,"total_snapshots":2,"coverage_pct":100.00,"profiles":[{"profile_id":")" +
      profile.id + R"(","name":"FreshSnapProfile","snapshot_count":2,"latest_snapshot_id":")" +
      expected_latest_id + R"(","status":"fresh"}]})";
  Require(prismd::SnapshotAgeReportToJson(report) == expected_json,
          "fresh-snapshot SnapshotAgeReportToJson should match canonical JSON");
}

void TestSnapshotAgeReportMixedFleetAndDeletedExclusion() {
  ScopedTempDir temp_dir("snap_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p_fresh_multi = store.CreateProfile(
      "AlphaFreshMulti", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_missing = store.CreateProfile(
      "BetaMissing", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p_fresh_single = store.CreateProfile(
      "GammaFreshSingle", "real-linux-rtx4080-de", "gecko");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeltaDeleted", "real-windows11-rtx4070-us", "chromium");

  Require(!p_fresh_multi.id.empty() && !p_missing.id.empty() &&
              !p_fresh_single.id.empty() && !p_deleted.id.empty(),
          "all created profiles should have non-empty ids");

  const auto fm1 = snapshots.CreateSnapshot(p_fresh_multi, "snap-1");
  const auto fm2 = snapshots.CreateSnapshot(p_fresh_multi, "snap-2");
  const auto fs1 = snapshots.CreateSnapshot(p_fresh_single, "snap-only");
  const auto del_snap = snapshots.CreateSnapshot(p_deleted, "snap-deleted");
  Require(fm1.has_value() && fm2.has_value() && fs1.has_value() &&
              del_snap.has_value(),
          "creating snapshots should succeed");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted should succeed");

  const std::vector<prismd::SnapshotRecord> multi_listed =
      snapshots.ListSnapshots(p_fresh_multi.id);
  Require(multi_listed.size() == 2,
          "p_fresh_multi should have 2 listed snapshots");
  const std::string expected_multi_latest = multi_listed.back().snapshot_id;

  const prismd::SnapshotAgeReport report =
      prismd::BuildSnapshotAgeReport(store, snapshots);

  Require(report.total_profiles == 3,
          "mixed total_profiles should exclude deleted profile");
  Require(report.profiles_with_snapshots == 2,
          "mixed profiles_with_snapshots should be 2");
  Require(report.profiles_without_snapshots == 1,
          "mixed profiles_without_snapshots should be 1");
  Require(report.total_snapshots == 3,
          "mixed total_snapshots should sum active snapshots (2 + 0 + 1)");
  Require(std::fabs(report.coverage_pct - (200.0 / 3.0)) < 1e-6,
          "mixed coverage_pct should be 66.6666...");
  Require(report.profiles.size() == 3, "mixed profiles should have 3 entries");

  // Verify lexicographical sorting by profile_id.
  for (std::size_t i = 1; i < report.profiles.size(); ++i) {
    Require(report.profiles[i - 1].profile_id < report.profiles[i].profile_id,
            "profiles must be sorted lexicographically by profile_id");
  }

  bool saw_multi = false;
  bool saw_single = false;
  bool saw_missing = false;
  for (const auto& entry : report.profiles) {
    Require(entry.profile_id != p_deleted.id,
            "deleted profile must not appear in SnapshotAgeReport");
    if (entry.profile_id == p_fresh_multi.id) {
      saw_multi = true;
      Require(entry.snapshot_count == 2 &&
                  entry.latest_snapshot_id == expected_multi_latest &&
                  entry.status == "fresh",
              "p_fresh_multi entry should be fresh with 2 snapshots");
    } else if (entry.profile_id == p_fresh_single.id) {
      saw_single = true;
      Require(entry.snapshot_count == 1 &&
                  entry.latest_snapshot_id == fs1->snapshot_id &&
                  entry.status == "fresh",
              "p_fresh_single entry should be fresh with 1 snapshot");
    } else if (entry.profile_id == p_missing.id) {
      saw_missing = true;
      Require(entry.snapshot_count == 0 && entry.latest_snapshot_id.empty() &&
                  entry.status == "missing",
              "p_missing entry should be missing with 0 snapshots");
    }
  }
  Require(saw_multi && saw_single && saw_missing,
          "all three active profiles must be accounted for");

  const std::string json = prismd::SnapshotAgeReportToJson(report);
  Require(json.find(R"({"total_profiles":3,"profiles_with_snapshots":2,"profiles_without_snapshots":1,"total_snapshots":3,"coverage_pct":66.67,"profiles":[)") == 0,
          "mixed SnapshotAgeReportToJson should include expected header counts and 66.67 coverage_pct");
  Require(json.find(R"("status":"fresh")") != std::string::npos &&
              json.find(R"("status":"missing")") != std::string::npos,
          "mixed SnapshotAgeReportToJson should contain both fresh and missing statuses");
  Require(json.find(p_deleted.id) == std::string::npos,
          "mixed SnapshotAgeReportToJson must not include deleted profile id");
}

void TestSnapshotAgeReportJsonEscapingAndNonFinite() {
  prismd::SnapshotAgeReport custom{};
  custom.total_profiles = 1;
  custom.profiles_with_snapshots = 1;
  custom.profiles_without_snapshots = 0;
  custom.total_snapshots = 1;
  custom.coverage_pct = std::numeric_limits<double>::quiet_NaN();

  prismd::ProfileSnapshotAgeEntry entry{};
  entry.profile_id = "prof\"\\1";
  entry.name = "Name\b\f\n\r\t";
  entry.name.push_back('\x07');
  entry.snapshot_count = 1;
  entry.latest_snapshot_id = "snap\"\\9";
  entry.status = "fresh\"ok";
  custom.profiles.push_back(entry);

  const std::string expected_json =
      R"({"total_profiles":1,"profiles_with_snapshots":1,"profiles_without_snapshots":0,"total_snapshots":1,"coverage_pct":0.00,"profiles":[{"profile_id":"prof\"\\1","name":"Name\b\f\n\r\t\u0007","snapshot_count":1,"latest_snapshot_id":"snap\"\\9","status":"fresh\"ok"}]})";
  Require(prismd::SnapshotAgeReportToJson(custom) == expected_json,
          "SnapshotAgeReportToJson must escape special chars and clamp non-finite coverage_pct to 0.00");
}

}  // namespace

int main() {
  TestProxyProtocolSummaryEmptyStore();
  TestProxyProtocolSummaryDirectOnly();
  TestProxyProtocolSummaryMixedProfilesAndOrder();
  TestProxyProtocolSummaryToJsonHttpsAndEscaping();

  TestSnapshotAgeReportEmptyStore();
  TestSnapshotAgeReportProfileWithoutSnapshots();
  TestSnapshotAgeReportProfileWithSnapshots();
  TestSnapshotAgeReportMixedFleetAndDeletedExclusion();
  TestSnapshotAgeReportJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_proxy_protocol_and_snapshot_age","status":"PASS"})"
            << "\n";
  return 0;
}
