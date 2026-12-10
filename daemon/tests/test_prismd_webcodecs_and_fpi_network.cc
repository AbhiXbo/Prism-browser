// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile WebCodecs/Peripheral API Guard
// Inspector and First-Party Isolation Network Summary Auditor

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "fpi_network_summary.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "webcodecs_peripheral_guard.h"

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
           ("prismd_webcodecs_fpi_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestWebCodecsPeripheralGuardEmptyStore() {
  ScopedTempDir temp_dir("webcodecs_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::WebCodecsPeripheralGuard report =
      prismd::BuildWebCodecsPeripheralGuard(store);

  Require(report.webcodecs_concurrency_clamped,
          "empty store webcodecs_concurrency_clamped should be true");
  Require(report.max_concurrent_decoders == 4,
          "empty store max_concurrent_decoders should be 4");
  Require(report.peripheral_apis_blocked_by_default,
          "empty store peripheral_apis_blocked_by_default should be true");
  Require(report.bluetooth_discovery_suppressed,
          "empty store bluetooth_discovery_suppressed should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store guarded_profiles should be 0");
  Require(std::fabs(report.guard_coverage_pct - 100.0) < 1e-9,
          "empty store guard_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"webcodecs_concurrency_clamped":true,"max_concurrent_decoders":4,"peripheral_apis_blocked_by_default":true,"bluetooth_discovery_suppressed":true,"total_profiles":0,"guarded_profiles":0,"guard_coverage_pct":100.00})";
  Require(prismd::WebCodecsPeripheralGuardToJson(report) == expected_json,
          "empty WebCodecsPeripheralGuardToJson should match canonical JSON");
}

void TestWebCodecsPeripheralGuardSingleProfile() {
  ScopedTempDir temp_dir("webcodecs_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebCodecsSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::WebCodecsPeripheralGuard report =
      prismd::BuildWebCodecsPeripheralGuard(store);

  Require(report.webcodecs_concurrency_clamped,
          "single profile webcodecs_concurrency_clamped should be true");
  Require(report.max_concurrent_decoders == 4,
          "single profile max_concurrent_decoders should be 4");
  Require(report.peripheral_apis_blocked_by_default,
          "single profile peripheral_apis_blocked_by_default should be true");
  Require(report.bluetooth_discovery_suppressed,
          "single profile bluetooth_discovery_suppressed should be true");
  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.guarded_profiles == 1,
          "single profile guarded_profiles should be 1");
  Require(std::fabs(report.guard_coverage_pct - 100.0) < 1e-9,
          "single profile guard_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"webcodecs_concurrency_clamped":true,"max_concurrent_decoders":4,"peripheral_apis_blocked_by_default":true,"bluetooth_discovery_suppressed":true,"total_profiles":1,"guarded_profiles":1,"guard_coverage_pct":100.00})";
  Require(prismd::WebCodecsPeripheralGuardToJson(report) == expected_json,
          "single-profile WebCodecsPeripheralGuardToJson should match canonical JSON");
}

void TestWebCodecsPeripheralGuardMultiProfileAndDeletion() {
  ScopedTempDir temp_dir("webcodecs_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebCodecsAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "WebCodecsBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "WebCodecsGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::WebCodecsPeripheralGuard populated =
      prismd::BuildWebCodecsPeripheralGuard(store);
  Require(populated.webcodecs_concurrency_clamped,
          "multi-profile webcodecs_concurrency_clamped should be true");
  Require(populated.max_concurrent_decoders == 4,
          "multi-profile max_concurrent_decoders should be 4");
  Require(populated.peripheral_apis_blocked_by_default,
          "multi-profile peripheral_apis_blocked_by_default should be true");
  Require(populated.bluetooth_discovery_suppressed,
          "multi-profile bluetooth_discovery_suppressed should be true");
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "multi-profile guarded_profiles should be 3");
  Require(std::fabs(populated.guard_coverage_pct - 100.0) < 1e-9,
          "multi-profile guard_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"webcodecs_concurrency_clamped":true,"max_concurrent_decoders":4,"peripheral_apis_blocked_by_default":true,"bluetooth_discovery_suppressed":true,"total_profiles":3,"guarded_profiles":3,"guard_coverage_pct":100.00})";
  Require(prismd::WebCodecsPeripheralGuardToJson(populated) ==
              expected_populated_json,
          "multi-profile WebCodecsPeripheralGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WebCodecsPeripheralGuard after_delete =
      prismd::BuildWebCodecsPeripheralGuard(store);
  Require(after_delete.webcodecs_concurrency_clamped,
          "after delete webcodecs_concurrency_clamped should remain true");
  Require(after_delete.max_concurrent_decoders == 4,
          "after delete max_concurrent_decoders should remain 4");
  Require(after_delete.peripheral_apis_blocked_by_default,
          "after delete peripheral_apis_blocked_by_default should remain true");
  Require(after_delete.bluetooth_discovery_suppressed,
          "after delete bluetooth_discovery_suppressed should remain true");
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_coverage_pct - 100.0) < 1e-9,
          "after delete guard_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"webcodecs_concurrency_clamped":true,"max_concurrent_decoders":4,"peripheral_apis_blocked_by_default":true,"bluetooth_discovery_suppressed":true,"total_profiles":2,"guarded_profiles":2,"guard_coverage_pct":100.00})";
  Require(prismd::WebCodecsPeripheralGuardToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete WebCodecsPeripheralGuardToJson should match canonical JSON");
}

void TestWebCodecsPeripheralGuardToJsonCustomAndNonFinite() {
  prismd::WebCodecsPeripheralGuard mixed{};
  mixed.webcodecs_concurrency_clamped = false;
  mixed.max_concurrent_decoders = 2;
  mixed.peripheral_apis_blocked_by_default = true;
  mixed.bluetooth_discovery_suppressed = false;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_coverage_pct = 75.5;

  const std::string expected_mixed =
      R"({"webcodecs_concurrency_clamped":false,"max_concurrent_decoders":2,"peripheral_apis_blocked_by_default":true,"bluetooth_discovery_suppressed":false,"total_profiles":8,"guarded_profiles":6,"guard_coverage_pct":75.50})";
  Require(prismd::WebCodecsPeripheralGuardToJson(mixed) == expected_mixed,
          "mixed WebCodecsPeripheralGuardToJson should serialize all keys accurately");

  prismd::WebCodecsPeripheralGuard all_false{};
  all_false.webcodecs_concurrency_clamped = false;
  all_false.max_concurrent_decoders = 0;
  all_false.peripheral_apis_blocked_by_default = false;
  all_false.bluetooth_discovery_suppressed = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;
  all_false.guard_coverage_pct = 20.25;

  const std::string expected_all_false =
      R"({"webcodecs_concurrency_clamped":false,"max_concurrent_decoders":0,"peripheral_apis_blocked_by_default":false,"bluetooth_discovery_suppressed":false,"total_profiles":5,"guarded_profiles":1,"guard_coverage_pct":20.25})";
  Require(prismd::WebCodecsPeripheralGuardToJson(all_false) ==
              expected_all_false,
          "all-false WebCodecsPeripheralGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"webcodecs_concurrency_clamped":false,"max_concurrent_decoders":0,"peripheral_apis_blocked_by_default":false,"bluetooth_discovery_suppressed":false,"total_profiles":5,"guarded_profiles":1,"guard_coverage_pct":0.00})";

  all_false.guard_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::WebCodecsPeripheralGuardToJson(all_false) == expected_clamped,
          "WebCodecsPeripheralGuardToJson must clamp NaN guard_coverage_pct to 0.00");

  all_false.guard_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::WebCodecsPeripheralGuardToJson(all_false) == expected_clamped,
          "WebCodecsPeripheralGuardToJson must clamp +inf guard_coverage_pct to 0.00");

  all_false.guard_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::WebCodecsPeripheralGuardToJson(all_false) == expected_clamped,
          "WebCodecsPeripheralGuardToJson must clamp -inf guard_coverage_pct to 0.00");
}

void TestFpiNetworkSummaryEmptyStore() {
  ScopedTempDir temp_dir("fpi_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::FpiNetworkSummary summary =
      prismd::BuildFpiNetworkSummary(store, relays);

  Require(summary.dns_prefetch_isolated,
          "empty store dns_prefetch_isolated should be true");
  Require(summary.http3_grease_coherent,
          "empty store http3_grease_coherent should be true");
  Require(summary.csp_reporting_partitioned,
          "empty store csp_reporting_partitioned should be true");
  Require(summary.ad_topics_suppressed,
          "empty store ad_topics_suppressed should be true");
  Require(summary.storage_access_strict,
          "empty store storage_access_strict should be true");
  Require(summary.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(summary.active_relays == 0,
          "empty store active_relays should be 0");
  Require(std::fabs(summary.fpi_compliance_pct - 100.0) < 1e-9,
          "empty store fpi_compliance_pct should be 100.0");

  const std::string expected_json =
      R"({"dns_prefetch_isolated":true,"http3_grease_coherent":true,"csp_reporting_partitioned":true,"ad_topics_suppressed":true,"storage_access_strict":true,"total_profiles":0,"active_relays":0,"fpi_compliance_pct":100.00})";
  Require(prismd::FpiNetworkSummaryToJson(summary) == expected_json,
          "empty FpiNetworkSummaryToJson should match canonical JSON");
}

void TestFpiNetworkSummarySingleProfile() {
  ScopedTempDir temp_dir("fpi_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "FpiSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");

  const prismd::FpiNetworkSummary no_relay =
      prismd::BuildFpiNetworkSummary(store, relays);
  Require(no_relay.dns_prefetch_isolated,
          "single profile dns_prefetch_isolated should be true");
  Require(no_relay.http3_grease_coherent,
          "single profile http3_grease_coherent should be true");
  Require(no_relay.csp_reporting_partitioned,
          "single profile csp_reporting_partitioned should be true");
  Require(no_relay.ad_topics_suppressed,
          "single profile ad_topics_suppressed should be true");
  Require(no_relay.storage_access_strict,
          "single profile storage_access_strict should be true");
  Require(no_relay.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(no_relay.active_relays == 0,
          "single profile without relay active_relays should be 0");
  Require(std::fabs(no_relay.fpi_compliance_pct - 100.0) < 1e-9,
          "single profile fpi_compliance_pct should be 100.0");

  const std::string expected_no_relay_json =
      R"({"dns_prefetch_isolated":true,"http3_grease_coherent":true,"csp_reporting_partitioned":true,"ad_topics_suppressed":true,"storage_access_strict":true,"total_profiles":1,"active_relays":0,"fpi_compliance_pct":100.00})";
  Require(prismd::FpiNetworkSummaryToJson(no_relay) == expected_no_relay_json,
          "single-profile no-relay FpiNetworkSummaryToJson should match canonical JSON");

  prismd::ProxyRelayConfig cfg{};
  cfg.profile_id = p1.id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "proxy-solo.example.com";
  cfg.upstream_port = 8080;

  const std::optional<prismd::ProxyRelayInfo> started = relays.StartRelay(cfg);
  Require(started.has_value(),
          "StartRelay should succeed for single profile loopback relay");

  const prismd::FpiNetworkSummary with_relay =
      prismd::BuildFpiNetworkSummary(store, relays);
  Require(with_relay.dns_prefetch_isolated,
          "single profile loopback relay should keep dns_prefetch_isolated true");
  Require(with_relay.http3_grease_coherent,
          "single profile with relay http3_grease_coherent should be true");
  Require(with_relay.csp_reporting_partitioned,
          "single profile with relay csp_reporting_partitioned should be true");
  Require(with_relay.ad_topics_suppressed,
          "single profile with relay ad_topics_suppressed should be true");
  Require(with_relay.storage_access_strict,
          "single profile with relay storage_access_strict should be true");
  Require(with_relay.total_profiles == 1,
          "single profile with relay total_profiles should be 1");
  Require(with_relay.active_relays == 1,
          "single profile with relay active_relays should be 1");
  Require(std::fabs(with_relay.fpi_compliance_pct - 100.0) < 1e-9,
          "single profile with relay fpi_compliance_pct should be 100.0");

  const std::string expected_with_relay_json =
      R"({"dns_prefetch_isolated":true,"http3_grease_coherent":true,"csp_reporting_partitioned":true,"ad_topics_suppressed":true,"storage_access_strict":true,"total_profiles":1,"active_relays":1,"fpi_compliance_pct":100.00})";
  Require(prismd::FpiNetworkSummaryToJson(with_relay) ==
              expected_with_relay_json,
          "single-profile with-relay FpiNetworkSummaryToJson should match canonical JSON");

  relays.StopAll();
}

void TestFpiNetworkSummaryMultiProfileRelaysAndDeletion() {
  ScopedTempDir temp_dir("fpi_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "FpiAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "FpiBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "FpiGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::FpiNetworkSummary no_relays =
      prismd::BuildFpiNetworkSummary(store, relays);
  Require(no_relays.dns_prefetch_isolated,
          "multi-profile no relays dns_prefetch_isolated should be true");
  Require(no_relays.http3_grease_coherent,
          "multi-profile no relays http3_grease_coherent should be true");
  Require(no_relays.csp_reporting_partitioned,
          "multi-profile no relays csp_reporting_partitioned should be true");
  Require(no_relays.ad_topics_suppressed,
          "multi-profile no relays ad_topics_suppressed should be true");
  Require(no_relays.storage_access_strict,
          "multi-profile no relays storage_access_strict should be true");
  Require(no_relays.total_profiles == 3,
          "multi-profile no relays total_profiles should be 3");
  Require(no_relays.active_relays == 0,
          "multi-profile no relays active_relays should be 0");
  Require(std::fabs(no_relays.fpi_compliance_pct - 100.0) < 1e-9,
          "multi-profile no relays fpi_compliance_pct should be 100.0");

  const std::string expected_no_relays_json =
      R"({"dns_prefetch_isolated":true,"http3_grease_coherent":true,"csp_reporting_partitioned":true,"ad_topics_suppressed":true,"storage_access_strict":true,"total_profiles":3,"active_relays":0,"fpi_compliance_pct":100.00})";
  Require(prismd::FpiNetworkSummaryToJson(no_relays) == expected_no_relays_json,
          "multi-profile no-relays FpiNetworkSummaryToJson should match canonical JSON");

  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "http";
  cfg1.upstream_host = "proxy-alpha.example.com";
  cfg1.upstream_port = 8080;

  prismd::ProxyRelayConfig cfg2{};
  cfg2.profile_id = p2.id;
  cfg2.upstream_scheme = "socks5";
  cfg2.upstream_host = "proxy-beta.example.com";
  cfg2.upstream_port = 1080;

  prismd::ProxyRelayConfig cfg_orphan{};
  cfg_orphan.profile_id = "orphan-profile-id";
  cfg_orphan.upstream_scheme = "http";
  cfg_orphan.upstream_host = "proxy-orphan.example.com";
  cfg_orphan.upstream_port = 3128;

  const std::optional<prismd::ProxyRelayInfo> r1 = relays.StartRelay(cfg1);
  const std::optional<prismd::ProxyRelayInfo> r2 = relays.StartRelay(cfg2);
  const std::optional<prismd::ProxyRelayInfo> r_orphan =
      relays.StartRelay(cfg_orphan);
  Require(r1.has_value() && r2.has_value() && r_orphan.has_value(),
          "StartRelay should succeed for loopback relays");

  const prismd::FpiNetworkSummary with_relays =
      prismd::BuildFpiNetworkSummary(store, relays);
  Require(with_relays.dns_prefetch_isolated,
          "loopback relays should keep dns_prefetch_isolated true");
  Require(with_relays.http3_grease_coherent,
          "with relays http3_grease_coherent should be true");
  Require(with_relays.csp_reporting_partitioned,
          "with relays csp_reporting_partitioned should be true");
  Require(with_relays.ad_topics_suppressed,
          "with relays ad_topics_suppressed should be true");
  Require(with_relays.storage_access_strict,
          "with relays storage_access_strict should be true");
  Require(with_relays.total_profiles == 3,
          "with relays total_profiles should be 3");
  Require(with_relays.active_relays == 3,
          "with relays active_relays should be 3");
  Require(std::fabs(with_relays.fpi_compliance_pct - 100.0) < 1e-9,
          "with relays fpi_compliance_pct should be 100.0");

  const std::string expected_with_relays_json =
      R"({"dns_prefetch_isolated":true,"http3_grease_coherent":true,"csp_reporting_partitioned":true,"ad_topics_suppressed":true,"storage_access_strict":true,"total_profiles":3,"active_relays":3,"fpi_compliance_pct":100.00})";
  Require(prismd::FpiNetworkSummaryToJson(with_relays) ==
              expected_with_relays_json,
          "with-relays FpiNetworkSummaryToJson should match canonical JSON");

  Require(relays.StopRelay(p1.id), "StopRelay should succeed for p1");
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");

  const prismd::FpiNetworkSummary after_update =
      prismd::BuildFpiNetworkSummary(store, relays);
  Require(after_update.dns_prefetch_isolated,
          "after update dns_prefetch_isolated should remain true");
  Require(after_update.http3_grease_coherent,
          "after update http3_grease_coherent should remain true");
  Require(after_update.csp_reporting_partitioned,
          "after update csp_reporting_partitioned should remain true");
  Require(after_update.ad_topics_suppressed,
          "after update ad_topics_suppressed should remain true");
  Require(after_update.storage_access_strict,
          "after update storage_access_strict should remain true");
  Require(after_update.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_update.active_relays == 2,
          "after stopping p1 relay active_relays should be 2");
  Require(std::fabs(after_update.fpi_compliance_pct - 100.0) < 1e-9,
          "after update fpi_compliance_pct should remain 100.0");

  const std::string expected_after_update_json =
      R"({"dns_prefetch_isolated":true,"http3_grease_coherent":true,"csp_reporting_partitioned":true,"ad_topics_suppressed":true,"storage_access_strict":true,"total_profiles":2,"active_relays":2,"fpi_compliance_pct":100.00})";
  Require(prismd::FpiNetworkSummaryToJson(after_update) ==
              expected_after_update_json,
          "after-update FpiNetworkSummaryToJson should match canonical JSON");

  relays.StopAll();
}

void TestFpiNetworkSummaryToJsonCustomAndNonFinite() {
  prismd::FpiNetworkSummary mixed{};
  mixed.dns_prefetch_isolated = false;
  mixed.http3_grease_coherent = true;
  mixed.csp_reporting_partitioned = false;
  mixed.ad_topics_suppressed = true;
  mixed.storage_access_strict = false;
  mixed.total_profiles = 12;
  mixed.active_relays = 4;
  mixed.fpi_compliance_pct = 87.5;

  const std::string expected_mixed =
      R"({"dns_prefetch_isolated":false,"http3_grease_coherent":true,"csp_reporting_partitioned":false,"ad_topics_suppressed":true,"storage_access_strict":false,"total_profiles":12,"active_relays":4,"fpi_compliance_pct":87.50})";
  Require(prismd::FpiNetworkSummaryToJson(mixed) == expected_mixed,
          "mixed FpiNetworkSummaryToJson should serialize all keys accurately");

  prismd::FpiNetworkSummary all_false{};
  all_false.dns_prefetch_isolated = false;
  all_false.http3_grease_coherent = false;
  all_false.csp_reporting_partitioned = false;
  all_false.ad_topics_suppressed = false;
  all_false.storage_access_strict = false;
  all_false.total_profiles = 7;
  all_false.active_relays = 2;
  all_false.fpi_compliance_pct = 33.25;

  const std::string expected_all_false =
      R"({"dns_prefetch_isolated":false,"http3_grease_coherent":false,"csp_reporting_partitioned":false,"ad_topics_suppressed":false,"storage_access_strict":false,"total_profiles":7,"active_relays":2,"fpi_compliance_pct":33.25})";
  Require(prismd::FpiNetworkSummaryToJson(all_false) == expected_all_false,
          "all-false FpiNetworkSummaryToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"dns_prefetch_isolated":false,"http3_grease_coherent":false,"csp_reporting_partitioned":false,"ad_topics_suppressed":false,"storage_access_strict":false,"total_profiles":7,"active_relays":2,"fpi_compliance_pct":0.00})";

  all_false.fpi_compliance_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::FpiNetworkSummaryToJson(all_false) == expected_clamped,
          "FpiNetworkSummaryToJson must clamp NaN fpi_compliance_pct to 0.00");

  all_false.fpi_compliance_pct = std::numeric_limits<double>::infinity();
  Require(prismd::FpiNetworkSummaryToJson(all_false) == expected_clamped,
          "FpiNetworkSummaryToJson must clamp +inf fpi_compliance_pct to 0.00");

  all_false.fpi_compliance_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::FpiNetworkSummaryToJson(all_false) == expected_clamped,
          "FpiNetworkSummaryToJson must clamp -inf fpi_compliance_pct to 0.00");
}

void TestDeterminismAcrossRepeatedCalls() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DetBeta", "real-macos15-m3pro-us", "gecko");
  Require(!p1.id.empty() && !p2.id.empty(),
          "determinism test profile ids should be non-empty");

  prismd::ProxyRelayConfig cfg{};
  cfg.profile_id = p1.id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "proxy-det.example.com";
  cfg.upstream_port = 8080;
  Require(relays.StartRelay(cfg).has_value(),
          "determinism test StartRelay should succeed");

  const prismd::WebCodecsPeripheralGuard wc_baseline =
      prismd::BuildWebCodecsPeripheralGuard(store);
  const std::string wc_json_baseline =
      prismd::WebCodecsPeripheralGuardToJson(wc_baseline);

  const prismd::FpiNetworkSummary fpi_baseline =
      prismd::BuildFpiNetworkSummary(store, relays);
  const std::string fpi_json_baseline =
      prismd::FpiNetworkSummaryToJson(fpi_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::WebCodecsPeripheralGuard wc_repeat =
        prismd::BuildWebCodecsPeripheralGuard(store);
    Require(wc_repeat.webcodecs_concurrency_clamped ==
                wc_baseline.webcodecs_concurrency_clamped,
            "repeated WebCodecs webcodecs_concurrency_clamped must be deterministic");
    Require(wc_repeat.max_concurrent_decoders ==
                wc_baseline.max_concurrent_decoders,
            "repeated WebCodecs max_concurrent_decoders must be deterministic");
    Require(wc_repeat.peripheral_apis_blocked_by_default ==
                wc_baseline.peripheral_apis_blocked_by_default,
            "repeated WebCodecs peripheral_apis_blocked_by_default must be deterministic");
    Require(wc_repeat.bluetooth_discovery_suppressed ==
                wc_baseline.bluetooth_discovery_suppressed,
            "repeated WebCodecs bluetooth_discovery_suppressed must be deterministic");
    Require(wc_repeat.total_profiles == wc_baseline.total_profiles,
            "repeated WebCodecs total_profiles must be deterministic");
    Require(wc_repeat.guarded_profiles == wc_baseline.guarded_profiles,
            "repeated WebCodecs guarded_profiles must be deterministic");
    Require(std::fabs(wc_repeat.guard_coverage_pct -
                      wc_baseline.guard_coverage_pct) < 1e-9,
            "repeated WebCodecs guard_coverage_pct must be deterministic");
    Require(prismd::WebCodecsPeripheralGuardToJson(wc_repeat) ==
                wc_json_baseline,
            "repeated WebCodecsPeripheralGuardToJson must be byte-for-byte deterministic");

    const prismd::FpiNetworkSummary fpi_repeat =
        prismd::BuildFpiNetworkSummary(store, relays);
    Require(fpi_repeat.dns_prefetch_isolated ==
                fpi_baseline.dns_prefetch_isolated,
            "repeated FPI dns_prefetch_isolated must be deterministic");
    Require(fpi_repeat.http3_grease_coherent ==
                fpi_baseline.http3_grease_coherent,
            "repeated FPI http3_grease_coherent must be deterministic");
    Require(fpi_repeat.csp_reporting_partitioned ==
                fpi_baseline.csp_reporting_partitioned,
            "repeated FPI csp_reporting_partitioned must be deterministic");
    Require(fpi_repeat.ad_topics_suppressed ==
                fpi_baseline.ad_topics_suppressed,
            "repeated FPI ad_topics_suppressed must be deterministic");
    Require(fpi_repeat.storage_access_strict ==
                fpi_baseline.storage_access_strict,
            "repeated FPI storage_access_strict must be deterministic");
    Require(fpi_repeat.total_profiles == fpi_baseline.total_profiles,
            "repeated FPI total_profiles must be deterministic");
    Require(fpi_repeat.active_relays == fpi_baseline.active_relays,
            "repeated FPI active_relays must be deterministic");
    Require(std::fabs(fpi_repeat.fpi_compliance_pct -
                      fpi_baseline.fpi_compliance_pct) < 1e-9,
            "repeated FPI fpi_compliance_pct must be deterministic");
    Require(prismd::FpiNetworkSummaryToJson(fpi_repeat) == fpi_json_baseline,
            "repeated FpiNetworkSummaryToJson must be byte-for-byte deterministic");
  }

  relays.StopAll();
}

}  // namespace

int main() {
  TestWebCodecsPeripheralGuardEmptyStore();
  TestWebCodecsPeripheralGuardSingleProfile();
  TestWebCodecsPeripheralGuardMultiProfileAndDeletion();
  TestWebCodecsPeripheralGuardToJsonCustomAndNonFinite();

  TestFpiNetworkSummaryEmptyStore();
  TestFpiNetworkSummarySingleProfile();
  TestFpiNetworkSummaryMultiProfileRelaysAndDeletion();
  TestFpiNetworkSummaryToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_webcodecs_and_fpi_network","status":"PASS"})"
            << "\n";
  return 0;
}
