// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 RFP & First-Party Isolation Status Inspector and
// Proxy Relay Pool Diagnostics Evaluator

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "profile_store.h"
#include "proxy_relay.h"
#include "relay_pool_diagnostics.h"
#include "rfp_isolation_status.h"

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
           ("prismd_rfp_relay_diag_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestRfpIsolationStatusEmptyStore() {
  ScopedTempDir temp_dir("rfp_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::RfpIsolationStatus status =
      prismd::BuildRfpIsolationStatus(store);

  Require(status.first_party_isolation_enforced,
          "empty store first_party_isolation_enforced should be true");
  Require(status.letterboxing_enabled,
          "empty store letterboxing_enabled should be true");
  Require(status.letterbox_step_x == 200,
          "empty store letterbox_step_x should be 200");
  Require(status.letterbox_step_y == 100,
          "empty store letterbox_step_y should be 100");
  Require(status.raf_timing_coarsened,
          "empty store raf_timing_coarsened should be true");
  Require(status.cross_os_font_isolation,
          "empty store cross_os_font_isolation should be true");
  Require(status.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(status.isolated_profiles == 0,
          "empty store isolated_profiles should be 0");
  Require(std::fabs(status.isolation_coverage_pct - 100.0) < 1e-9,
          "empty store isolation_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"first_party_isolation_enforced":true,"letterboxing_enabled":true,"letterbox_step_x":200,"letterbox_step_y":100,"raf_timing_coarsened":true,"cross_os_font_isolation":true,"total_profiles":0,"isolated_profiles":0,"isolation_coverage_pct":100.00})";
  Require(prismd::RfpIsolationStatusToJson(status) == expected_json,
          "empty RfpIsolationStatusToJson should match canonical JSON");
}

void TestRfpIsolationStatusPopulatedStore() {
  ScopedTempDir temp_dir("rfp_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "RfpAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "RfpBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "RfpGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::RfpIsolationStatus full_status =
      prismd::BuildRfpIsolationStatus(store);

  Require(full_status.first_party_isolation_enforced,
          "populated store first_party_isolation_enforced should be true");
  Require(full_status.letterboxing_enabled,
          "populated store letterboxing_enabled should be true");
  Require(full_status.letterbox_step_x == 200,
          "populated store letterbox_step_x should be 200");
  Require(full_status.letterbox_step_y == 100,
          "populated store letterbox_step_y should be 100");
  Require(full_status.raf_timing_coarsened,
          "populated store raf_timing_coarsened should be true");
  Require(full_status.cross_os_font_isolation,
          "populated store cross_os_font_isolation should be true");
  Require(full_status.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(full_status.isolated_profiles == 3,
          "populated store isolated_profiles should be 3");
  Require(std::fabs(full_status.isolation_coverage_pct - 100.0) < 1e-9,
          "populated store isolation_coverage_pct should be 100.0");

  const std::string expected_full_json =
      R"({"first_party_isolation_enforced":true,"letterboxing_enabled":true,"letterbox_step_x":200,"letterbox_step_y":100,"raf_timing_coarsened":true,"cross_os_font_isolation":true,"total_profiles":3,"isolated_profiles":3,"isolation_coverage_pct":100.00})";
  Require(prismd::RfpIsolationStatusToJson(full_status) == expected_full_json,
          "populated RfpIsolationStatusToJson should match canonical JSON");

  // Delete one profile and verify counts remain consistent.
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::RfpIsolationStatus after_delete =
      prismd::BuildRfpIsolationStatus(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.isolated_profiles == 2,
          "after delete isolated_profiles should be 2");
  Require(std::fabs(after_delete.isolation_coverage_pct - 100.0) < 1e-9,
          "after delete isolation_coverage_pct should be 100.0");
}

void TestRfpIsolationStatusToJsonCustomAndNonFinite() {
  prismd::RfpIsolationStatus custom{};
  custom.first_party_isolation_enforced = false;
  custom.letterboxing_enabled = false;
  custom.letterbox_step_x = 160;
  custom.letterbox_step_y = 80;
  custom.raf_timing_coarsened = false;
  custom.cross_os_font_isolation = false;
  custom.total_profiles = 4;
  custom.isolated_profiles = 3;
  custom.isolation_coverage_pct = 75.0;

  const std::string expected_custom =
      R"({"first_party_isolation_enforced":false,"letterboxing_enabled":false,"letterbox_step_x":160,"letterbox_step_y":80,"raf_timing_coarsened":false,"cross_os_font_isolation":false,"total_profiles":4,"isolated_profiles":3,"isolation_coverage_pct":75.00})";
  Require(prismd::RfpIsolationStatusToJson(custom) == expected_custom,
          "custom RfpIsolationStatusToJson should serialize all fields accurately");

  const std::string expected_clamped =
      R"({"first_party_isolation_enforced":false,"letterboxing_enabled":false,"letterbox_step_x":160,"letterbox_step_y":80,"raf_timing_coarsened":false,"cross_os_font_isolation":false,"total_profiles":4,"isolated_profiles":3,"isolation_coverage_pct":0.00})";

  custom.isolation_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::RfpIsolationStatusToJson(custom) == expected_clamped,
          "RfpIsolationStatusToJson must clamp NaN coverage_pct to 0.00");

  custom.isolation_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::RfpIsolationStatusToJson(custom) == expected_clamped,
          "RfpIsolationStatusToJson must clamp infinity coverage_pct to 0.00");
}

void TestRelayPoolDiagnosticsEmptyStore() {
  ScopedTempDir temp_dir("relay_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::RelayPoolDiagnostics diag =
      prismd::BuildRelayPoolDiagnostics(store, relays);

  Require(diag.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(diag.proxy_bound_profiles == 0,
          "empty store proxy_bound_profiles should be 0");
  Require(diag.direct_profiles == 0,
          "empty store direct_profiles should be 0");
  Require(diag.active_relays == 0,
          "empty store active_relays should be 0");
  Require(diag.loopback_only_bind,
          "empty store loopback_only_bind should be true");
  Require(diag.dns_leak_guard_enforced,
          "empty store dns_leak_guard_enforced should be true");
  Require(std::fabs(diag.proxy_coverage_pct - 0.0) < 1e-9,
          "empty store proxy_coverage_pct should be 0.0");

  const std::string expected_json =
      R"({"total_profiles":0,"proxy_bound_profiles":0,"direct_profiles":0,"active_relays":0,"loopback_only_bind":true,"dns_leak_guard_enforced":true,"proxy_coverage_pct":0.00})";
  Require(prismd::RelayPoolDiagnosticsToJson(diag) == expected_json,
          "empty RelayPoolDiagnosticsToJson should match canonical JSON");
}

void TestRelayPoolDiagnosticsPopulatedWithAndWithoutProxies() {
  ScopedTempDir temp_dir("relay_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "RelayAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "RelayBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "RelayGamma", "real-ubuntu24-rtx4060-de", "gecko");
  const prismd::ProfileRecord p4 = store.CreateProfile(
      "RelayDelta", "real-android15-pixel9-us", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() && !p4.id.empty(),
          "created profile ids should be non-empty");

  // 0/4 profiles bound to relays -> all direct, 0.00% proxy coverage.
  const prismd::RelayPoolDiagnostics none_bound =
      prismd::BuildRelayPoolDiagnostics(store, relays);
  Require(none_bound.total_profiles == 4,
          "all-direct total_profiles should be 4");
  Require(none_bound.proxy_bound_profiles == 0,
          "all-direct proxy_bound_profiles should be 0");
  Require(none_bound.direct_profiles == 4,
          "all-direct direct_profiles should be 4");
  Require(none_bound.active_relays == 0,
          "all-direct active_relays should be 0");
  Require(none_bound.loopback_only_bind,
          "all-direct loopback_only_bind should be true");
  Require(none_bound.dns_leak_guard_enforced,
          "all-direct dns_leak_guard_enforced should be true");
  Require(std::fabs(none_bound.proxy_coverage_pct - 0.0) < 1e-9,
          "all-direct proxy_coverage_pct should be 0.0");

  const std::string expected_none_json =
      R"({"total_profiles":4,"proxy_bound_profiles":0,"direct_profiles":4,"active_relays":0,"loopback_only_bind":true,"dns_leak_guard_enforced":true,"proxy_coverage_pct":0.00})";
  Require(prismd::RelayPoolDiagnosticsToJson(none_bound) == expected_none_json,
          "all-direct RelayPoolDiagnosticsToJson should match canonical JSON");

  // Bind HTTP relay to p1 and SOCKS5 relay to p2 -> 2/4 = 50.00% proxy coverage.
  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "http";
  cfg1.upstream_host = "127.0.0.1";
  cfg1.upstream_port = 18080;
  cfg1.username = "user1";
  cfg1.password = "pass1";

  prismd::ProxyRelayConfig cfg2{};
  cfg2.profile_id = p2.id;
  cfg2.upstream_scheme = "socks5";
  cfg2.upstream_host = "127.0.0.1";
  cfg2.upstream_port = 11080;

  const std::optional<prismd::ProxyRelayInfo> r1 = relays.StartRelay(cfg1);
  const std::optional<prismd::ProxyRelayInfo> r2 = relays.StartRelay(cfg2);
  Require(r1.has_value() && r2.has_value(),
          "StartRelay should succeed for p1 and p2");
  Require(r1->local_host == "127.0.0.1" && r1->local_port != 0,
          "r1 should bind on loopback 127.0.0.1 with non-zero ephemeral port");
  Require(r2->local_host == "127.0.0.1" && r2->local_port != 0,
          "r2 should bind on loopback 127.0.0.1 with non-zero ephemeral port");

  const prismd::RelayPoolDiagnostics half_bound =
      prismd::BuildRelayPoolDiagnostics(store, relays);
  Require(half_bound.total_profiles == 4,
          "half-bound total_profiles should be 4");
  Require(half_bound.proxy_bound_profiles == 2,
          "half-bound proxy_bound_profiles should be 2");
  Require(half_bound.direct_profiles == 2,
          "half-bound direct_profiles should be 2");
  Require(half_bound.active_relays == 2,
          "half-bound active_relays should be 2");
  Require(half_bound.loopback_only_bind,
          "half-bound loopback_only_bind should be true");
  Require(half_bound.dns_leak_guard_enforced,
          "half-bound dns_leak_guard_enforced should be true");
  Require(std::fabs(half_bound.proxy_coverage_pct - 50.0) < 1e-9,
          "half-bound proxy_coverage_pct should be 50.0");

  const std::string expected_half_json =
      R"({"total_profiles":4,"proxy_bound_profiles":2,"direct_profiles":2,"active_relays":2,"loopback_only_bind":true,"dns_leak_guard_enforced":true,"proxy_coverage_pct":50.00})";
  Require(prismd::RelayPoolDiagnosticsToJson(half_bound) == expected_half_json,
          "half-bound RelayPoolDiagnosticsToJson should match canonical JSON");

  // Stop relay for p1 -> 1/4 = 25.00% proxy coverage.
  Require(relays.StopRelay(p1.id), "StopRelay should succeed for p1");
  const prismd::RelayPoolDiagnostics quarter_bound =
      prismd::BuildRelayPoolDiagnostics(store, relays);
  Require(quarter_bound.total_profiles == 4,
          "quarter-bound total_profiles should be 4");
  Require(quarter_bound.proxy_bound_profiles == 1,
          "quarter-bound proxy_bound_profiles should be 1");
  Require(quarter_bound.direct_profiles == 3,
          "quarter-bound direct_profiles should be 3");
  Require(quarter_bound.active_relays == 1,
          "quarter-bound active_relays should be 1");
  Require(quarter_bound.loopback_only_bind,
          "quarter-bound loopback_only_bind should be true");
  Require(quarter_bound.dns_leak_guard_enforced,
          "quarter-bound dns_leak_guard_enforced should be true");
  Require(std::fabs(quarter_bound.proxy_coverage_pct - 25.0) < 1e-9,
          "quarter-bound proxy_coverage_pct should be 25.0");

  const std::string expected_quarter_json =
      R"({"total_profiles":4,"proxy_bound_profiles":1,"direct_profiles":3,"active_relays":1,"loopback_only_bind":true,"dns_leak_guard_enforced":true,"proxy_coverage_pct":25.00})";
  Require(prismd::RelayPoolDiagnosticsToJson(quarter_bound) ==
              expected_quarter_json,
          "quarter-bound RelayPoolDiagnosticsToJson should match canonical JSON");

  relays.StopAll();
}

void TestRelayPoolDiagnosticsToJsonCustomAndNonFinite() {
  prismd::RelayPoolDiagnostics custom{};
  custom.total_profiles = 5;
  custom.proxy_bound_profiles = 3;
  custom.direct_profiles = 2;
  custom.active_relays = 4;
  custom.loopback_only_bind = false;
  custom.dns_leak_guard_enforced = false;
  custom.proxy_coverage_pct = 60.0;

  const std::string expected_custom =
      R"({"total_profiles":5,"proxy_bound_profiles":3,"direct_profiles":2,"active_relays":4,"loopback_only_bind":false,"dns_leak_guard_enforced":false,"proxy_coverage_pct":60.00})";
  Require(prismd::RelayPoolDiagnosticsToJson(custom) == expected_custom,
          "custom RelayPoolDiagnosticsToJson should emit all expected keys");

  const std::string expected_clamped =
      R"({"total_profiles":5,"proxy_bound_profiles":3,"direct_profiles":2,"active_relays":4,"loopback_only_bind":false,"dns_leak_guard_enforced":false,"proxy_coverage_pct":0.00})";

  custom.proxy_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::RelayPoolDiagnosticsToJson(custom) == expected_clamped,
          "RelayPoolDiagnosticsToJson must clamp NaN proxy_coverage_pct to 0.00");

  custom.proxy_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::RelayPoolDiagnosticsToJson(custom) == expected_clamped,
          "RelayPoolDiagnosticsToJson must clamp infinity proxy_coverage_pct to 0.00");
}

}  // namespace

int main() {
  TestRfpIsolationStatusEmptyStore();
  TestRfpIsolationStatusPopulatedStore();
  TestRfpIsolationStatusToJsonCustomAndNonFinite();

  TestRelayPoolDiagnosticsEmptyStore();
  TestRelayPoolDiagnosticsPopulatedWithAndWithoutProxies();
  TestRelayPoolDiagnosticsToJsonCustomAndNonFinite();

  std::cout << R"({"suite":"prismd_rfp_and_relay_diagnostics","status":"PASS"})"
            << "\n";
  return 0;
}
