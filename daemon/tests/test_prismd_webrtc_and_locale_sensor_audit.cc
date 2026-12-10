// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile WebRTC Leak Protection Auditor
// and Locale/Sensor Coherence Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "locale_sensor_coherence.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "webrtc_leak_audit.h"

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
           ("prismd_webrtc_locale_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestWebRtcLeakAuditEmptyStore() {
  ScopedTempDir temp_dir("webrtc_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::WebRtcLeakAudit audit =
      prismd::BuildWebRtcLeakAudit(store, relays);

  Require(audit.private_lan_ip_blocked,
          "empty store private_lan_ip_blocked should be true");
  Require(audit.mdns_local_host_stripped,
          "empty store mdns_local_host_stripped should be true");
  Require(audit.ephemeral_ice_ufrag_enforced,
          "empty store ephemeral_ice_ufrag_enforced should be true");
  Require(audit.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(audit.proxy_protected_profiles == 0,
          "empty store proxy_protected_profiles should be 0");
  Require(audit.active_relays == 0,
          "empty store active_relays should be 0");
  Require(std::fabs(audit.leak_protection_pct - 100.0) < 1e-9,
          "empty store leak_protection_pct should be 100.0");

  const std::string expected_json =
      R"({"private_lan_ip_blocked":true,"mdns_local_host_stripped":true,"ephemeral_ice_ufrag_enforced":true,"total_profiles":0,"proxy_protected_profiles":0,"active_relays":0,"leak_protection_pct":100.00})";
  Require(prismd::WebRtcLeakAuditToJson(audit) == expected_json,
          "empty WebRtcLeakAuditToJson should match canonical JSON");
}

void TestWebRtcLeakAuditPopulatedRelaysAndDeletion() {
  ScopedTempDir temp_dir("webrtc_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebRtcAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "WebRtcBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "WebRtcGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::WebRtcLeakAudit no_relays =
      prismd::BuildWebRtcLeakAudit(store, relays);
  Require(no_relays.private_lan_ip_blocked,
          "populated store without relays private_lan_ip_blocked should be true");
  Require(no_relays.mdns_local_host_stripped,
          "populated store without relays mdns_local_host_stripped should be true");
  Require(no_relays.ephemeral_ice_ufrag_enforced,
          "populated store without relays ephemeral_ice_ufrag_enforced should be true");
  Require(no_relays.total_profiles == 3,
          "populated store without relays total_profiles should be 3");
  Require(no_relays.proxy_protected_profiles == 0,
          "populated store without relays proxy_protected_profiles should be 0");
  Require(no_relays.active_relays == 0,
          "populated store without relays active_relays should be 0");
  Require(std::fabs(no_relays.leak_protection_pct - 100.0) < 1e-9,
          "populated store without relays leak_protection_pct should be 100.0");

  const std::string expected_no_relays_json =
      R"({"private_lan_ip_blocked":true,"mdns_local_host_stripped":true,"ephemeral_ice_ufrag_enforced":true,"total_profiles":3,"proxy_protected_profiles":0,"active_relays":0,"leak_protection_pct":100.00})";
  Require(prismd::WebRtcLeakAuditToJson(no_relays) == expected_no_relays_json,
          "populated no-relays WebRtcLeakAuditToJson should match canonical JSON");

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

  const prismd::WebRtcLeakAudit with_relays =
      prismd::BuildWebRtcLeakAudit(store, relays);
  Require(with_relays.private_lan_ip_blocked,
          "loopback relays should keep private_lan_ip_blocked true");
  Require(with_relays.mdns_local_host_stripped,
          "with relays mdns_local_host_stripped should be true");
  Require(with_relays.ephemeral_ice_ufrag_enforced,
          "with relays ephemeral_ice_ufrag_enforced should be true");
  Require(with_relays.total_profiles == 3,
          "with relays total_profiles should be 3");
  Require(with_relays.proxy_protected_profiles == 2,
          "with relays proxy_protected_profiles should be 2");
  Require(with_relays.active_relays == 3,
          "with relays active_relays should be 3");
  Require(std::fabs(with_relays.leak_protection_pct - 100.0) < 1e-9,
          "with relays leak_protection_pct should be 100.0");

  const std::string expected_with_relays_json =
      R"({"private_lan_ip_blocked":true,"mdns_local_host_stripped":true,"ephemeral_ice_ufrag_enforced":true,"total_profiles":3,"proxy_protected_profiles":2,"active_relays":3,"leak_protection_pct":100.00})";
  Require(prismd::WebRtcLeakAuditToJson(with_relays) ==
              expected_with_relays_json,
          "with-relays WebRtcLeakAuditToJson should match canonical JSON");

  Require(relays.StopRelay(p1.id), "StopRelay should succeed for p1");
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");

  const prismd::WebRtcLeakAudit after_update =
      prismd::BuildWebRtcLeakAudit(store, relays);
  Require(after_update.private_lan_ip_blocked,
          "after update private_lan_ip_blocked should remain true");
  Require(after_update.mdns_local_host_stripped,
          "after update mdns_local_host_stripped should remain true");
  Require(after_update.ephemeral_ice_ufrag_enforced,
          "after update ephemeral_ice_ufrag_enforced should remain true");
  Require(after_update.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_update.proxy_protected_profiles == 0,
          "after stop+delete proxy_protected_profiles should be 0");
  Require(after_update.active_relays == 2,
          "after stopping p1 relay active_relays should be 2");
  Require(std::fabs(after_update.leak_protection_pct - 100.0) < 1e-9,
          "after update leak_protection_pct should remain 100.0");

  const std::string expected_after_update_json =
      R"({"private_lan_ip_blocked":true,"mdns_local_host_stripped":true,"ephemeral_ice_ufrag_enforced":true,"total_profiles":2,"proxy_protected_profiles":0,"active_relays":2,"leak_protection_pct":100.00})";
  Require(prismd::WebRtcLeakAuditToJson(after_update) ==
              expected_after_update_json,
          "after-update WebRtcLeakAuditToJson should match canonical JSON");

  relays.StopAll();
}

void TestWebRtcLeakAuditToJsonCustomAndNonFinite() {
  prismd::WebRtcLeakAudit mixed{};
  mixed.private_lan_ip_blocked = false;
  mixed.mdns_local_host_stripped = true;
  mixed.ephemeral_ice_ufrag_enforced = false;
  mixed.total_profiles = 10;
  mixed.proxy_protected_profiles = 4;
  mixed.active_relays = 5;
  mixed.leak_protection_pct = 80.25;

  const std::string expected_mixed =
      R"({"private_lan_ip_blocked":false,"mdns_local_host_stripped":true,"ephemeral_ice_ufrag_enforced":false,"total_profiles":10,"proxy_protected_profiles":4,"active_relays":5,"leak_protection_pct":80.25})";
  Require(prismd::WebRtcLeakAuditToJson(mixed) == expected_mixed,
          "mixed WebRtcLeakAuditToJson should serialize all keys accurately");

  prismd::WebRtcLeakAudit all_false{};
  all_false.private_lan_ip_blocked = false;
  all_false.mdns_local_host_stripped = false;
  all_false.ephemeral_ice_ufrag_enforced = false;
  all_false.total_profiles = 6;
  all_false.proxy_protected_profiles = 0;
  all_false.active_relays = 1;
  all_false.leak_protection_pct = 33.5;

  const std::string expected_all_false =
      R"({"private_lan_ip_blocked":false,"mdns_local_host_stripped":false,"ephemeral_ice_ufrag_enforced":false,"total_profiles":6,"proxy_protected_profiles":0,"active_relays":1,"leak_protection_pct":33.50})";
  Require(prismd::WebRtcLeakAuditToJson(all_false) == expected_all_false,
          "all-false WebRtcLeakAuditToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"private_lan_ip_blocked":false,"mdns_local_host_stripped":false,"ephemeral_ice_ufrag_enforced":false,"total_profiles":6,"proxy_protected_profiles":0,"active_relays":1,"leak_protection_pct":0.00})";

  all_false.leak_protection_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::WebRtcLeakAuditToJson(all_false) == expected_clamped,
          "WebRtcLeakAuditToJson must clamp NaN leak_protection_pct to 0.00");

  all_false.leak_protection_pct = std::numeric_limits<double>::infinity();
  Require(prismd::WebRtcLeakAuditToJson(all_false) == expected_clamped,
          "WebRtcLeakAuditToJson must clamp +inf leak_protection_pct to 0.00");

  all_false.leak_protection_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::WebRtcLeakAuditToJson(all_false) == expected_clamped,
          "WebRtcLeakAuditToJson must clamp -inf leak_protection_pct to 0.00");
}

void TestLocaleSensorCoherenceEmptyStore() {
  ScopedTempDir temp_dir("locale_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::LocaleSensorCoherence report =
      prismd::BuildLocaleSensorCoherence(store);

  Require(report.bcp47_timezone_coherent,
          "empty store bcp47_timezone_coherent should be true");
  Require(report.desktop_touch_points_clamped,
          "empty store desktop_touch_points_clamped should be true");
  Require(report.desktop_motion_sensors_blocked,
          "empty store desktop_motion_sensors_blocked should be true");
  Require(report.media_device_labels_masked,
          "empty store media_device_labels_masked should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.coherent_profiles == 0,
          "empty store coherent_profiles should be 0");
  Require(std::fabs(report.coherence_coverage_pct - 100.0) < 1e-9,
          "empty store coherence_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"bcp47_timezone_coherent":true,"desktop_touch_points_clamped":true,"desktop_motion_sensors_blocked":true,"media_device_labels_masked":true,"total_profiles":0,"coherent_profiles":0,"coherence_coverage_pct":100.00})";
  Require(prismd::LocaleSensorCoherenceToJson(report) == expected_json,
          "empty LocaleSensorCoherenceToJson should match canonical JSON");
}

void TestLocaleSensorCoherencePopulatedAndDeletion() {
  ScopedTempDir temp_dir("locale_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "LocaleAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "LocaleBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "LocaleGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::LocaleSensorCoherence populated =
      prismd::BuildLocaleSensorCoherence(store);
  Require(populated.bcp47_timezone_coherent,
          "populated store bcp47_timezone_coherent should be true");
  Require(populated.desktop_touch_points_clamped,
          "populated store desktop_touch_points_clamped should be true");
  Require(populated.desktop_motion_sensors_blocked,
          "populated store desktop_motion_sensors_blocked should be true");
  Require(populated.media_device_labels_masked,
          "populated store media_device_labels_masked should be true");
  Require(populated.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(populated.coherent_profiles == 3,
          "populated store coherent_profiles should be 3");
  Require(std::fabs(populated.coherence_coverage_pct - 100.0) < 1e-9,
          "populated store coherence_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"bcp47_timezone_coherent":true,"desktop_touch_points_clamped":true,"desktop_motion_sensors_blocked":true,"media_device_labels_masked":true,"total_profiles":3,"coherent_profiles":3,"coherence_coverage_pct":100.00})";
  Require(prismd::LocaleSensorCoherenceToJson(populated) ==
              expected_populated_json,
          "populated LocaleSensorCoherenceToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::LocaleSensorCoherence after_delete =
      prismd::BuildLocaleSensorCoherence(store);
  Require(after_delete.bcp47_timezone_coherent,
          "after delete bcp47_timezone_coherent should remain true");
  Require(after_delete.desktop_touch_points_clamped,
          "after delete desktop_touch_points_clamped should remain true");
  Require(after_delete.desktop_motion_sensors_blocked,
          "after delete desktop_motion_sensors_blocked should remain true");
  Require(after_delete.media_device_labels_masked,
          "after delete media_device_labels_masked should remain true");
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.coherent_profiles == 2,
          "after delete coherent_profiles should be 2");
  Require(std::fabs(after_delete.coherence_coverage_pct - 100.0) < 1e-9,
          "after delete coherence_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"bcp47_timezone_coherent":true,"desktop_touch_points_clamped":true,"desktop_motion_sensors_blocked":true,"media_device_labels_masked":true,"total_profiles":2,"coherent_profiles":2,"coherence_coverage_pct":100.00})";
  Require(prismd::LocaleSensorCoherenceToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete LocaleSensorCoherenceToJson should match canonical JSON");
}

void TestLocaleSensorCoherenceToJsonCustomAndNonFinite() {
  prismd::LocaleSensorCoherence mixed{};
  mixed.bcp47_timezone_coherent = false;
  mixed.desktop_touch_points_clamped = true;
  mixed.desktop_motion_sensors_blocked = false;
  mixed.media_device_labels_masked = true;
  mixed.total_profiles = 8;
  mixed.coherent_profiles = 6;
  mixed.coherence_coverage_pct = 75.0;

  const std::string expected_mixed =
      R"({"bcp47_timezone_coherent":false,"desktop_touch_points_clamped":true,"desktop_motion_sensors_blocked":false,"media_device_labels_masked":true,"total_profiles":8,"coherent_profiles":6,"coherence_coverage_pct":75.00})";
  Require(prismd::LocaleSensorCoherenceToJson(mixed) == expected_mixed,
          "mixed LocaleSensorCoherenceToJson should serialize all keys accurately");

  prismd::LocaleSensorCoherence all_false{};
  all_false.bcp47_timezone_coherent = false;
  all_false.desktop_touch_points_clamped = false;
  all_false.desktop_motion_sensors_blocked = false;
  all_false.media_device_labels_masked = false;
  all_false.total_profiles = 4;
  all_false.coherent_profiles = 1;
  all_false.coherence_coverage_pct = 25.5;

  const std::string expected_all_false =
      R"({"bcp47_timezone_coherent":false,"desktop_touch_points_clamped":false,"desktop_motion_sensors_blocked":false,"media_device_labels_masked":false,"total_profiles":4,"coherent_profiles":1,"coherence_coverage_pct":25.50})";
  Require(prismd::LocaleSensorCoherenceToJson(all_false) == expected_all_false,
          "all-false LocaleSensorCoherenceToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"bcp47_timezone_coherent":false,"desktop_touch_points_clamped":false,"desktop_motion_sensors_blocked":false,"media_device_labels_masked":false,"total_profiles":4,"coherent_profiles":1,"coherence_coverage_pct":0.00})";

  all_false.coherence_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::LocaleSensorCoherenceToJson(all_false) == expected_clamped,
          "LocaleSensorCoherenceToJson must clamp NaN coverage_pct to 0.00");

  all_false.coherence_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::LocaleSensorCoherenceToJson(all_false) == expected_clamped,
          "LocaleSensorCoherenceToJson must clamp +inf coverage_pct to 0.00");

  all_false.coherence_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::LocaleSensorCoherenceToJson(all_false) == expected_clamped,
          "LocaleSensorCoherenceToJson must clamp -inf coverage_pct to 0.00");
}

}  // namespace

int main() {
  TestWebRtcLeakAuditEmptyStore();
  TestWebRtcLeakAuditPopulatedRelaysAndDeletion();
  TestWebRtcLeakAuditToJsonCustomAndNonFinite();

  TestLocaleSensorCoherenceEmptyStore();
  TestLocaleSensorCoherencePopulatedAndDeletion();
  TestLocaleSensorCoherenceToJsonCustomAndNonFinite();

  std::cout
      << R"({"suite":"prismd_webrtc_and_locale_sensor_audit","status":"PASS"})"
      << "\n";
  return 0;
}
