// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Network Header Coherence Inspector
// and Per-Profile Media & Device Surface Isolation Auditor

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>

#include "media_surface_isolation.h"
#include "network_header_coherence.h"
#include "profile_store.h"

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
           ("prismd_net_media_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestNetworkHeaderCoherenceEmptyStore() {
  ScopedTempDir temp_dir("net_header_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::NetworkHeaderCoherence report =
      prismd::BuildNetworkHeaderCoherence(store);

  Require(report.accept_language_rfp_normalized,
          "empty store accept_language_rfp_normalized should be true");
  Require(report.referer_strict_trimmed,
          "empty store referer_strict_trimmed should be true");
  Require(report.client_hints_os_coherent,
          "empty store client_hints_os_coherent should be true");
  Require(report.websocket_sse_fpi_isolated,
          "empty store websocket_sse_fpi_isolated should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.coherent_profiles == 0,
          "empty store coherent_profiles should be 0");
  Require(std::fabs(report.coherence_coverage_pct - 100.0) < 1e-9,
          "empty store coherence_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"accept_language_rfp_normalized":true,"referer_strict_trimmed":true,"client_hints_os_coherent":true,"websocket_sse_fpi_isolated":true,"total_profiles":0,"coherent_profiles":0,"coherence_coverage_pct":100.00})";
  Require(prismd::NetworkHeaderCoherenceToJson(report) == expected_json,
          "empty NetworkHeaderCoherenceToJson should match canonical JSON");
}

void TestNetworkHeaderCoherencePopulatedAndDeletion() {
  ScopedTempDir temp_dir("net_header_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "HeaderAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "HeaderBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "HeaderGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::NetworkHeaderCoherence populated =
      prismd::BuildNetworkHeaderCoherence(store);
  Require(populated.accept_language_rfp_normalized,
          "populated store accept_language_rfp_normalized should be true");
  Require(populated.referer_strict_trimmed,
          "populated store referer_strict_trimmed should be true");
  Require(populated.client_hints_os_coherent,
          "populated store client_hints_os_coherent should be true");
  Require(populated.websocket_sse_fpi_isolated,
          "populated store websocket_sse_fpi_isolated should be true");
  Require(populated.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(populated.coherent_profiles == 3,
          "populated store coherent_profiles should be 3");
  Require(std::fabs(populated.coherence_coverage_pct - 100.0) < 1e-9,
          "populated store coherence_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"accept_language_rfp_normalized":true,"referer_strict_trimmed":true,"client_hints_os_coherent":true,"websocket_sse_fpi_isolated":true,"total_profiles":3,"coherent_profiles":3,"coherence_coverage_pct":100.00})";
  Require(prismd::NetworkHeaderCoherenceToJson(populated) ==
              expected_populated_json,
          "populated NetworkHeaderCoherenceToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::NetworkHeaderCoherence after_delete =
      prismd::BuildNetworkHeaderCoherence(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.coherent_profiles == 2,
          "after delete coherent_profiles should be 2");
  Require(std::fabs(after_delete.coherence_coverage_pct - 100.0) < 1e-9,
          "after delete coherence_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"accept_language_rfp_normalized":true,"referer_strict_trimmed":true,"client_hints_os_coherent":true,"websocket_sse_fpi_isolated":true,"total_profiles":2,"coherent_profiles":2,"coherence_coverage_pct":100.00})";
  Require(prismd::NetworkHeaderCoherenceToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete NetworkHeaderCoherenceToJson should match canonical JSON");
}

void TestNetworkHeaderCoherenceToJsonCustomAndNonFinite() {
  prismd::NetworkHeaderCoherence mixed{};
  mixed.accept_language_rfp_normalized = false;
  mixed.referer_strict_trimmed = true;
  mixed.client_hints_os_coherent = false;
  mixed.websocket_sse_fpi_isolated = true;
  mixed.total_profiles = 8;
  mixed.coherent_profiles = 6;
  mixed.coherence_coverage_pct = 75.0;

  const std::string expected_mixed =
      R"({"accept_language_rfp_normalized":false,"referer_strict_trimmed":true,"client_hints_os_coherent":false,"websocket_sse_fpi_isolated":true,"total_profiles":8,"coherent_profiles":6,"coherence_coverage_pct":75.00})";
  Require(prismd::NetworkHeaderCoherenceToJson(mixed) == expected_mixed,
          "mixed NetworkHeaderCoherenceToJson should serialize all keys accurately");

  prismd::NetworkHeaderCoherence all_false{};
  all_false.accept_language_rfp_normalized = false;
  all_false.referer_strict_trimmed = false;
  all_false.client_hints_os_coherent = false;
  all_false.websocket_sse_fpi_isolated = false;
  all_false.total_profiles = 4;
  all_false.coherent_profiles = 1;
  all_false.coherence_coverage_pct = 25.5;

  const std::string expected_all_false =
      R"({"accept_language_rfp_normalized":false,"referer_strict_trimmed":false,"client_hints_os_coherent":false,"websocket_sse_fpi_isolated":false,"total_profiles":4,"coherent_profiles":1,"coherence_coverage_pct":25.50})";
  Require(prismd::NetworkHeaderCoherenceToJson(all_false) == expected_all_false,
          "all-false NetworkHeaderCoherenceToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"accept_language_rfp_normalized":false,"referer_strict_trimmed":false,"client_hints_os_coherent":false,"websocket_sse_fpi_isolated":false,"total_profiles":4,"coherent_profiles":1,"coherence_coverage_pct":0.00})";

  all_false.coherence_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::NetworkHeaderCoherenceToJson(all_false) == expected_clamped,
          "NetworkHeaderCoherenceToJson must clamp NaN coverage_pct to 0.00");

  all_false.coherence_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::NetworkHeaderCoherenceToJson(all_false) == expected_clamped,
          "NetworkHeaderCoherenceToJson must clamp +inf coverage_pct to 0.00");

  all_false.coherence_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::NetworkHeaderCoherenceToJson(all_false) == expected_clamped,
          "NetworkHeaderCoherenceToJson must clamp -inf coverage_pct to 0.00");
}

void TestMediaSurfaceIsolationEmptyStore() {
  ScopedTempDir temp_dir("media_iso_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::MediaSurfaceIsolation report =
      prismd::BuildMediaSurfaceIsolation(store);

  Require(report.audio_sinkid_isolated,
          "empty store audio_sinkid_isolated should be true");
  Require(report.battery_vibration_suppressed,
          "empty store battery_vibration_suppressed should be true");
  Require(report.wake_lock_eyedropper_guarded,
          "empty store wake_lock_eyedropper_guarded should be true");
  Require(report.webrtc_rtp_order_anchored,
          "empty store webrtc_rtp_order_anchored should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.isolated_profiles == 0,
          "empty store isolated_profiles should be 0");
  Require(std::fabs(report.isolation_coverage_pct - 100.0) < 1e-9,
          "empty store isolation_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"audio_sinkid_isolated":true,"battery_vibration_suppressed":true,"wake_lock_eyedropper_guarded":true,"webrtc_rtp_order_anchored":true,"total_profiles":0,"isolated_profiles":0,"isolation_coverage_pct":100.00})";
  Require(prismd::MediaSurfaceIsolationToJson(report) == expected_json,
          "empty MediaSurfaceIsolationToJson should match canonical JSON");
}

void TestMediaSurfaceIsolationPopulatedAndDeletion() {
  ScopedTempDir temp_dir("media_iso_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "MediaAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "MediaBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "MediaGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::MediaSurfaceIsolation populated =
      prismd::BuildMediaSurfaceIsolation(store);
  Require(populated.audio_sinkid_isolated,
          "populated store audio_sinkid_isolated should be true");
  Require(populated.battery_vibration_suppressed,
          "populated store battery_vibration_suppressed should be true");
  Require(populated.wake_lock_eyedropper_guarded,
          "populated store wake_lock_eyedropper_guarded should be true");
  Require(populated.webrtc_rtp_order_anchored,
          "populated store webrtc_rtp_order_anchored should be true");
  Require(populated.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(populated.isolated_profiles == 3,
          "populated store isolated_profiles should be 3");
  Require(std::fabs(populated.isolation_coverage_pct - 100.0) < 1e-9,
          "populated store isolation_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"audio_sinkid_isolated":true,"battery_vibration_suppressed":true,"wake_lock_eyedropper_guarded":true,"webrtc_rtp_order_anchored":true,"total_profiles":3,"isolated_profiles":3,"isolation_coverage_pct":100.00})";
  Require(prismd::MediaSurfaceIsolationToJson(populated) ==
              expected_populated_json,
          "populated MediaSurfaceIsolationToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::MediaSurfaceIsolation after_delete =
      prismd::BuildMediaSurfaceIsolation(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.isolated_profiles == 2,
          "after delete isolated_profiles should be 2");
  Require(std::fabs(after_delete.isolation_coverage_pct - 100.0) < 1e-9,
          "after delete isolation_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"audio_sinkid_isolated":true,"battery_vibration_suppressed":true,"wake_lock_eyedropper_guarded":true,"webrtc_rtp_order_anchored":true,"total_profiles":2,"isolated_profiles":2,"isolation_coverage_pct":100.00})";
  Require(prismd::MediaSurfaceIsolationToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete MediaSurfaceIsolationToJson should match canonical JSON");
}

void TestMediaSurfaceIsolationToJsonCustomAndNonFinite() {
  prismd::MediaSurfaceIsolation mixed{};
  mixed.audio_sinkid_isolated = false;
  mixed.battery_vibration_suppressed = true;
  mixed.wake_lock_eyedropper_guarded = false;
  mixed.webrtc_rtp_order_anchored = true;
  mixed.total_profiles = 5;
  mixed.isolated_profiles = 3;
  mixed.isolation_coverage_pct = 60.25;

  const std::string expected_mixed =
      R"({"audio_sinkid_isolated":false,"battery_vibration_suppressed":true,"wake_lock_eyedropper_guarded":false,"webrtc_rtp_order_anchored":true,"total_profiles":5,"isolated_profiles":3,"isolation_coverage_pct":60.25})";
  Require(prismd::MediaSurfaceIsolationToJson(mixed) == expected_mixed,
          "mixed MediaSurfaceIsolationToJson should serialize all keys accurately");

  prismd::MediaSurfaceIsolation all_false{};
  all_false.audio_sinkid_isolated = false;
  all_false.battery_vibration_suppressed = false;
  all_false.wake_lock_eyedropper_guarded = false;
  all_false.webrtc_rtp_order_anchored = false;
  all_false.total_profiles = 3;
  all_false.isolated_profiles = 1;
  all_false.isolation_coverage_pct = 33.33;

  const std::string expected_all_false =
      R"({"audio_sinkid_isolated":false,"battery_vibration_suppressed":false,"wake_lock_eyedropper_guarded":false,"webrtc_rtp_order_anchored":false,"total_profiles":3,"isolated_profiles":1,"isolation_coverage_pct":33.33})";
  Require(prismd::MediaSurfaceIsolationToJson(all_false) == expected_all_false,
          "all-false MediaSurfaceIsolationToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"audio_sinkid_isolated":false,"battery_vibration_suppressed":false,"wake_lock_eyedropper_guarded":false,"webrtc_rtp_order_anchored":false,"total_profiles":3,"isolated_profiles":1,"isolation_coverage_pct":0.00})";

  all_false.isolation_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::MediaSurfaceIsolationToJson(all_false) == expected_clamped,
          "MediaSurfaceIsolationToJson must clamp NaN coverage_pct to 0.00");

  all_false.isolation_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::MediaSurfaceIsolationToJson(all_false) == expected_clamped,
          "MediaSurfaceIsolationToJson must clamp +inf coverage_pct to 0.00");

  all_false.isolation_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::MediaSurfaceIsolationToJson(all_false) == expected_clamped,
          "MediaSurfaceIsolationToJson must clamp -inf coverage_pct to 0.00");
}

}  // namespace

int main() {
  TestNetworkHeaderCoherenceEmptyStore();
  TestNetworkHeaderCoherencePopulatedAndDeletion();
  TestNetworkHeaderCoherenceToJsonCustomAndNonFinite();

  TestMediaSurfaceIsolationEmptyStore();
  TestMediaSurfaceIsolationPopulatedAndDeletion();
  TestMediaSurfaceIsolationToJsonCustomAndNonFinite();

  std::cout
      << R"({"suite":"prismd_network_header_and_media_isolation","status":"PASS"})"
      << "\n";
  return 0;
}
