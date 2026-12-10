// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile SVCB/ECH & HTTP/3 GREASE Guard,
// BroadcastChannel & Clipboard Guard, HTTP/2 Window & TLS ALPN Coherence,
// and Pointer Lock & Visual Viewport Guard Inspectors

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "broadcast_clipboard_guard.h"
#include "http2_alpn_coherence.h"
#include "pointer_viewport_guard.h"
#include "profile_store.h"
#include "svcb_grease_guard.h"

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
           ("prismd_svcb_http2_guards_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void WriteProfilesWal(const std::filesystem::path& data_dir,
                      const std::string& content) {
  std::filesystem::create_directories(data_dir);
  std::ofstream out(data_dir / "profiles.wal.tsv", std::ios::trunc);
  Require(out.is_open(), "failed to open profiles.wal.tsv for writing");
  out << content;
  out.close();
  Require(out.good(), "failed to write profiles.wal.tsv");
}

void CheckSvcbGreaseGuardInvariants(const prismd::SvcbGreaseGuard& report) {
  Require(report.svcb_ech_retry_partitioned,
          "invariant: svcb_ech_retry_partitioned must be true");
  Require(report.http3_grease_seeded,
          "invariant: http3_grease_seeded must be true");
  Require(report.periodic_bg_sync_gated,
          "invariant: periodic_bg_sync_gated must be true");
  Require(report.protected_profiles <= report.total_profiles,
          "invariant: protected_profiles must not exceed total_profiles");
  Require(std::isfinite(report.protection_pct),
          "invariant: protection_pct must be finite");
  Require(report.protection_pct >= 0.0 && report.protection_pct <= 100.0,
          "invariant: protection_pct must be in [0.0, 100.0]");
}

void CheckBroadcastClipboardGuardInvariants(
    const prismd::BroadcastClipboardGuard& report) {
  Require(report.broadcast_channel_fpi_isolated,
          "invariant: broadcast_channel_fpi_isolated must be true");
  Require(report.clipboard_custom_format_guarded,
          "invariant: clipboard_custom_format_guarded must be true");
  Require(report.canvas_colorspace_anchored,
          "invariant: canvas_colorspace_anchored must be true");
  Require(report.fullscreen_letterbox_clamped,
          "invariant: fullscreen_letterbox_clamped must be true");
  Require(report.isolated_profiles <= report.total_profiles,
          "invariant: isolated_profiles must not exceed total_profiles");
  Require(std::isfinite(report.isolation_pct),
          "invariant: isolation_pct must be finite");
  Require(report.isolation_pct >= 0.0 && report.isolation_pct <= 100.0,
          "invariant: isolation_pct must be in [0.0, 100.0]");
}

void CheckHttp2AlpnCoherenceInvariants(
    const prismd::Http2AlpnCoherence& report) {
  Require(report.http2_window_anchored,
          "invariant: http2_window_anchored must be true");
  Require(report.tls_alpn_order_valid,
          "invariant: tls_alpn_order_valid must be true");
  Require(report.sw_nav_preload_fpi_gated,
          "invariant: sw_nav_preload_fpi_gated must be true");
  Require(report.coherent_profiles <= report.total_profiles,
          "invariant: coherent_profiles must not exceed total_profiles");
  Require(std::isfinite(report.coherence_pct),
          "invariant: coherence_pct must be finite");
  Require(report.coherence_pct >= 0.0 && report.coherence_pct <= 100.0,
          "invariant: coherence_pct must be in [0.0, 100.0]");
}

void CheckPointerViewportGuardInvariants(
    const prismd::PointerViewportGuard& report) {
  Require(report.pointer_lock_coarsened,
          "invariant: pointer_lock_coarsened must be true");
  Require(report.visual_viewport_letterboxed,
          "invariant: visual_viewport_letterboxed must be true");
  Require(report.hdr_dynamic_range_anchored,
          "invariant: hdr_dynamic_range_anchored must be true");
  Require(report.indexeddb_fpi_bucketed,
          "invariant: indexeddb_fpi_bucketed must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void TestSvcbGreaseGuardEmptyStore() {
  const prismd::SvcbGreaseGuard defaults{};
  CheckSvcbGreaseGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default SvcbGreaseGuard total_profiles should be 0");
  Require(defaults.protected_profiles == 0,
          "default SvcbGreaseGuard protected_profiles should be 0");
  Require(std::fabs(defaults.protection_pct - 100.0) < 1e-9,
          "default SvcbGreaseGuard protection_pct should be 100.0");

  ScopedTempDir temp_dir("svcb_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::SvcbGreaseGuard report = prismd::BuildSvcbGreaseGuard(store);
  CheckSvcbGreaseGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store SvcbGreaseGuard total_profiles should be 0");
  Require(report.protected_profiles == 0,
          "empty store SvcbGreaseGuard protected_profiles should be 0");
  Require(std::fabs(report.protection_pct - 100.0) < 1e-9,
          "empty store SvcbGreaseGuard protection_pct should be 100.0");

  const std::string expected_json =
      R"({"svcb_ech_retry_partitioned":true,"http3_grease_seeded":true,"periodic_bg_sync_gated":true,"total_profiles":0,"protected_profiles":0,"protection_pct":100.00})";
  Require(prismd::SvcbGreaseGuardToJson(report) == expected_json,
          "empty SvcbGreaseGuardToJson should match canonical JSON");
}

void TestSvcbGreaseGuardSingleProfile() {
  ScopedTempDir temp_dir("svcb_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "SvcbSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::SvcbGreaseGuard report = prismd::BuildSvcbGreaseGuard(store);
  CheckSvcbGreaseGuardInvariants(report);

  Require(report.total_profiles == 1,
          "single profile SvcbGreaseGuard total_profiles should be 1");
  Require(report.protected_profiles == 1,
          "single profile SvcbGreaseGuard protected_profiles should be 1");
  Require(std::fabs(report.protection_pct - 100.0) < 1e-9,
          "single profile SvcbGreaseGuard protection_pct should be 100.0");

  const std::string expected_json =
      R"({"svcb_ech_retry_partitioned":true,"http3_grease_seeded":true,"periodic_bg_sync_gated":true,"total_profiles":1,"protected_profiles":1,"protection_pct":100.00})";
  Require(prismd::SvcbGreaseGuardToJson(report) == expected_json,
          "single-profile SvcbGreaseGuardToJson should match canonical JSON");
}

void TestSvcbGreaseGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("svcb_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "SvcbAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "SvcbBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "SvcbGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::SvcbGreaseGuard populated = prismd::BuildSvcbGreaseGuard(store);
  CheckSvcbGreaseGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile SvcbGreaseGuard total_profiles should be 3");
  Require(populated.protected_profiles == 3,
          "multi-profile SvcbGreaseGuard protected_profiles should be 3");
  Require(std::fabs(populated.protection_pct - 100.0) < 1e-9,
          "multi-profile SvcbGreaseGuard protection_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"svcb_ech_retry_partitioned":true,"http3_grease_seeded":true,"periodic_bg_sync_gated":true,"total_profiles":3,"protected_profiles":3,"protection_pct":100.00})";
  Require(prismd::SvcbGreaseGuardToJson(populated) == expected_populated_json,
          "multi-profile SvcbGreaseGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::SvcbGreaseGuard after_delete =
      prismd::BuildSvcbGreaseGuard(store);
  CheckSvcbGreaseGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete SvcbGreaseGuard total_profiles should be 2");
  Require(after_delete.protected_profiles == 2,
          "after delete SvcbGreaseGuard protected_profiles should be 2");
  Require(std::fabs(after_delete.protection_pct - 100.0) < 1e-9,
          "after delete SvcbGreaseGuard protection_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"svcb_ech_retry_partitioned":true,"http3_grease_seeded":true,"periodic_bg_sync_gated":true,"total_profiles":2,"protected_profiles":2,"protection_pct":100.00})";
  Require(prismd::SvcbGreaseGuardToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete SvcbGreaseGuardToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-s0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-s0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-s0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-s0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::SvcbGreaseGuard partial =
      prismd::BuildSvcbGreaseGuard(partial_store);
  CheckSvcbGreaseGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL SvcbGreaseGuard total_profiles should count active profiles");
  Require(partial.protected_profiles == 2,
          "partial WAL SvcbGreaseGuard protected_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.protection_pct - 66.67) < 1e-9,
          "partial WAL SvcbGreaseGuard protection_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"svcb_ech_retry_partitioned":true,"http3_grease_seeded":true,"periodic_bg_sync_gated":true,"total_profiles":3,"protected_profiles":2,"protection_pct":66.67})";
  Require(prismd::SvcbGreaseGuardToJson(partial) == expected_partial_json,
          "partial SvcbGreaseGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-sz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-sz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::SvcbGreaseGuard zero_cov =
      prismd::BuildSvcbGreaseGuard(zero_store);
  CheckSvcbGreaseGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL SvcbGreaseGuard total_profiles should be 2");
  Require(zero_cov.protected_profiles == 0,
          "zero-coverage WAL SvcbGreaseGuard protected_profiles should be 0");
  Require(std::fabs(zero_cov.protection_pct - 0.0) < 1e-9,
          "zero-coverage WAL SvcbGreaseGuard protection_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"svcb_ech_retry_partitioned":true,"http3_grease_seeded":true,"periodic_bg_sync_gated":true,"total_profiles":2,"protected_profiles":0,"protection_pct":0.00})";
  Require(prismd::SvcbGreaseGuardToJson(zero_cov) == expected_zero_json,
          "zero-coverage SvcbGreaseGuardToJson should serialize 0.00");
}

void TestSvcbGreaseGuardToJsonCustomAndNonFinite() {
  prismd::SvcbGreaseGuard mixed{};
  mixed.svcb_ech_retry_partitioned = false;
  mixed.http3_grease_seeded = true;
  mixed.periodic_bg_sync_gated = false;
  mixed.total_profiles = 8;
  mixed.protected_profiles = 6;
  mixed.protection_pct = 75.5;

  const std::string expected_mixed =
      R"({"svcb_ech_retry_partitioned":false,"http3_grease_seeded":true,"periodic_bg_sync_gated":false,"total_profiles":8,"protected_profiles":6,"protection_pct":75.50})";
  Require(prismd::SvcbGreaseGuardToJson(mixed) == expected_mixed,
          "mixed SvcbGreaseGuardToJson should serialize all keys accurately");

  prismd::SvcbGreaseGuard all_false{};
  all_false.svcb_ech_retry_partitioned = false;
  all_false.http3_grease_seeded = false;
  all_false.periodic_bg_sync_gated = false;
  all_false.total_profiles = 5;
  all_false.protected_profiles = 1;
  all_false.protection_pct = 20.25;

  const std::string expected_all_false =
      R"({"svcb_ech_retry_partitioned":false,"http3_grease_seeded":false,"periodic_bg_sync_gated":false,"total_profiles":5,"protected_profiles":1,"protection_pct":20.25})";
  Require(prismd::SvcbGreaseGuardToJson(all_false) == expected_all_false,
          "all-false SvcbGreaseGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"svcb_ech_retry_partitioned":false,"http3_grease_seeded":false,"periodic_bg_sync_gated":false,"total_profiles":5,"protected_profiles":1,"protection_pct":0.00})";

  all_false.protection_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::SvcbGreaseGuardToJson(all_false) == expected_clamped,
          "SvcbGreaseGuardToJson must clamp NaN protection_pct to 0.00");

  all_false.protection_pct = std::numeric_limits<double>::infinity();
  Require(prismd::SvcbGreaseGuardToJson(all_false) == expected_clamped,
          "SvcbGreaseGuardToJson must clamp +inf protection_pct to 0.00");

  all_false.protection_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::SvcbGreaseGuardToJson(all_false) == expected_clamped,
          "SvcbGreaseGuardToJson must clamp -inf protection_pct to 0.00");

  all_false.protection_pct = -0.0;
  Require(prismd::SvcbGreaseGuardToJson(all_false) == expected_clamped,
          "SvcbGreaseGuardToJson must normalize -0.0 protection_pct to 0.00");
}

void TestBroadcastClipboardGuardEmptyStore() {
  const prismd::BroadcastClipboardGuard defaults{};
  CheckBroadcastClipboardGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default BroadcastClipboardGuard total_profiles should be 0");
  Require(defaults.isolated_profiles == 0,
          "default BroadcastClipboardGuard isolated_profiles should be 0");
  Require(std::fabs(defaults.isolation_pct - 100.0) < 1e-9,
          "default BroadcastClipboardGuard isolation_pct should be 100.0");

  ScopedTempDir temp_dir("broadcast_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::BroadcastClipboardGuard report =
      prismd::BuildBroadcastClipboardGuard(store);
  CheckBroadcastClipboardGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store BroadcastClipboardGuard total_profiles should be 0");
  Require(report.isolated_profiles == 0,
          "empty store BroadcastClipboardGuard isolated_profiles should be 0");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "empty store BroadcastClipboardGuard isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"broadcast_channel_fpi_isolated":true,"clipboard_custom_format_guarded":true,"canvas_colorspace_anchored":true,"fullscreen_letterbox_clamped":true,"total_profiles":0,"isolated_profiles":0,"isolation_pct":100.00})";
  Require(prismd::BroadcastClipboardGuardToJson(report) == expected_json,
          "empty BroadcastClipboardGuardToJson should match canonical JSON");
}

void TestBroadcastClipboardGuardSingleProfile() {
  ScopedTempDir temp_dir("broadcast_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "BroadcastSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::BroadcastClipboardGuard report =
      prismd::BuildBroadcastClipboardGuard(store);
  CheckBroadcastClipboardGuardInvariants(report);

  Require(report.total_profiles == 1,
          "single profile BroadcastClipboardGuard total_profiles should be 1");
  Require(report.isolated_profiles == 1,
          "single profile BroadcastClipboardGuard isolated_profiles should be 1");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "single profile BroadcastClipboardGuard isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"broadcast_channel_fpi_isolated":true,"clipboard_custom_format_guarded":true,"canvas_colorspace_anchored":true,"fullscreen_letterbox_clamped":true,"total_profiles":1,"isolated_profiles":1,"isolation_pct":100.00})";
  Require(prismd::BroadcastClipboardGuardToJson(report) == expected_json,
          "single-profile BroadcastClipboardGuardToJson should match canonical JSON");
}

void TestBroadcastClipboardGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("broadcast_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "BroadcastAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "BroadcastBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "BroadcastGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::BroadcastClipboardGuard populated =
      prismd::BuildBroadcastClipboardGuard(store);
  CheckBroadcastClipboardGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile BroadcastClipboardGuard total_profiles should be 3");
  Require(populated.isolated_profiles == 3,
          "multi-profile BroadcastClipboardGuard isolated_profiles should be 3");
  Require(std::fabs(populated.isolation_pct - 100.0) < 1e-9,
          "multi-profile BroadcastClipboardGuard isolation_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"broadcast_channel_fpi_isolated":true,"clipboard_custom_format_guarded":true,"canvas_colorspace_anchored":true,"fullscreen_letterbox_clamped":true,"total_profiles":3,"isolated_profiles":3,"isolation_pct":100.00})";
  Require(prismd::BroadcastClipboardGuardToJson(populated) ==
              expected_populated_json,
          "multi-profile BroadcastClipboardGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::BroadcastClipboardGuard after_delete =
      prismd::BuildBroadcastClipboardGuard(store);
  CheckBroadcastClipboardGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete BroadcastClipboardGuard total_profiles should be 2");
  Require(after_delete.isolated_profiles == 2,
          "after delete BroadcastClipboardGuard isolated_profiles should be 2");
  Require(std::fabs(after_delete.isolation_pct - 100.0) < 1e-9,
          "after delete BroadcastClipboardGuard isolation_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"broadcast_channel_fpi_isolated":true,"clipboard_custom_format_guarded":true,"canvas_colorspace_anchored":true,"fullscreen_letterbox_clamped":true,"total_profiles":2,"isolated_profiles":2,"isolation_pct":100.00})";
  Require(prismd::BroadcastClipboardGuardToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete BroadcastClipboardGuardToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-c0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-c0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-c0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-c0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::BroadcastClipboardGuard partial =
      prismd::BuildBroadcastClipboardGuard(partial_store);
  CheckBroadcastClipboardGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL BroadcastClipboardGuard total_profiles should count active profiles");
  Require(partial.isolated_profiles == 2,
          "partial WAL BroadcastClipboardGuard isolated_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.isolation_pct - 66.67) < 1e-9,
          "partial WAL BroadcastClipboardGuard isolation_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"broadcast_channel_fpi_isolated":true,"clipboard_custom_format_guarded":true,"canvas_colorspace_anchored":true,"fullscreen_letterbox_clamped":true,"total_profiles":3,"isolated_profiles":2,"isolation_pct":66.67})";
  Require(prismd::BroadcastClipboardGuardToJson(partial) ==
              expected_partial_json,
          "partial BroadcastClipboardGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-cz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-cz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::BroadcastClipboardGuard zero_cov =
      prismd::BuildBroadcastClipboardGuard(zero_store);
  CheckBroadcastClipboardGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL BroadcastClipboardGuard total_profiles should be 2");
  Require(zero_cov.isolated_profiles == 0,
          "zero-coverage WAL BroadcastClipboardGuard isolated_profiles should be 0");
  Require(std::fabs(zero_cov.isolation_pct - 0.0) < 1e-9,
          "zero-coverage WAL BroadcastClipboardGuard isolation_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"broadcast_channel_fpi_isolated":true,"clipboard_custom_format_guarded":true,"canvas_colorspace_anchored":true,"fullscreen_letterbox_clamped":true,"total_profiles":2,"isolated_profiles":0,"isolation_pct":0.00})";
  Require(prismd::BroadcastClipboardGuardToJson(zero_cov) == expected_zero_json,
          "zero-coverage BroadcastClipboardGuardToJson should serialize 0.00");
}

void TestBroadcastClipboardGuardToJsonCustomAndNonFinite() {
  prismd::BroadcastClipboardGuard mixed{};
  mixed.broadcast_channel_fpi_isolated = false;
  mixed.clipboard_custom_format_guarded = true;
  mixed.canvas_colorspace_anchored = false;
  mixed.fullscreen_letterbox_clamped = true;
  mixed.total_profiles = 8;
  mixed.isolated_profiles = 6;
  mixed.isolation_pct = 75.5;

  const std::string expected_mixed =
      R"({"broadcast_channel_fpi_isolated":false,"clipboard_custom_format_guarded":true,"canvas_colorspace_anchored":false,"fullscreen_letterbox_clamped":true,"total_profiles":8,"isolated_profiles":6,"isolation_pct":75.50})";
  Require(prismd::BroadcastClipboardGuardToJson(mixed) == expected_mixed,
          "mixed BroadcastClipboardGuardToJson should serialize all keys accurately");

  prismd::BroadcastClipboardGuard all_false{};
  all_false.broadcast_channel_fpi_isolated = false;
  all_false.clipboard_custom_format_guarded = false;
  all_false.canvas_colorspace_anchored = false;
  all_false.fullscreen_letterbox_clamped = false;
  all_false.total_profiles = 4;
  all_false.isolated_profiles = 1;
  all_false.isolation_pct = 25.25;

  const std::string expected_all_false =
      R"({"broadcast_channel_fpi_isolated":false,"clipboard_custom_format_guarded":false,"canvas_colorspace_anchored":false,"fullscreen_letterbox_clamped":false,"total_profiles":4,"isolated_profiles":1,"isolation_pct":25.25})";
  Require(prismd::BroadcastClipboardGuardToJson(all_false) ==
              expected_all_false,
          "all-false BroadcastClipboardGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"broadcast_channel_fpi_isolated":false,"clipboard_custom_format_guarded":false,"canvas_colorspace_anchored":false,"fullscreen_letterbox_clamped":false,"total_profiles":4,"isolated_profiles":1,"isolation_pct":0.00})";

  all_false.isolation_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::BroadcastClipboardGuardToJson(all_false) == expected_clamped,
          "BroadcastClipboardGuardToJson must clamp NaN isolation_pct to 0.00");

  all_false.isolation_pct = std::numeric_limits<double>::infinity();
  Require(prismd::BroadcastClipboardGuardToJson(all_false) == expected_clamped,
          "BroadcastClipboardGuardToJson must clamp +inf isolation_pct to 0.00");

  all_false.isolation_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::BroadcastClipboardGuardToJson(all_false) == expected_clamped,
          "BroadcastClipboardGuardToJson must clamp -inf isolation_pct to 0.00");
}

void TestHttp2AlpnCoherenceEmptyStore() {
  const prismd::Http2AlpnCoherence defaults{};
  CheckHttp2AlpnCoherenceInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default Http2AlpnCoherence total_profiles should be 0");
  Require(defaults.coherent_profiles == 0,
          "default Http2AlpnCoherence coherent_profiles should be 0");
  Require(std::fabs(defaults.coherence_pct - 100.0) < 1e-9,
          "default Http2AlpnCoherence coherence_pct should be 100.0");

  ScopedTempDir temp_dir("http2_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::Http2AlpnCoherence report =
      prismd::BuildHttp2AlpnCoherence(store);
  CheckHttp2AlpnCoherenceInvariants(report);

  Require(report.total_profiles == 0,
          "empty store Http2AlpnCoherence total_profiles should be 0");
  Require(report.coherent_profiles == 0,
          "empty store Http2AlpnCoherence coherent_profiles should be 0");
  Require(std::fabs(report.coherence_pct - 100.0) < 1e-9,
          "empty store Http2AlpnCoherence coherence_pct should be 100.0");

  const std::string expected_json =
      R"({"http2_window_anchored":true,"tls_alpn_order_valid":true,"sw_nav_preload_fpi_gated":true,"total_profiles":0,"coherent_profiles":0,"coherence_pct":100.00})";
  Require(prismd::Http2AlpnCoherenceToJson(report) == expected_json,
          "empty Http2AlpnCoherenceToJson should match canonical JSON");
}

void TestHttp2AlpnCoherenceSingleProfile() {
  ScopedTempDir temp_dir("http2_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "Http2Solo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::Http2AlpnCoherence report =
      prismd::BuildHttp2AlpnCoherence(store);
  CheckHttp2AlpnCoherenceInvariants(report);

  Require(report.total_profiles == 1,
          "single profile Http2AlpnCoherence total_profiles should be 1");
  Require(report.coherent_profiles == 1,
          "single profile Http2AlpnCoherence coherent_profiles should be 1");
  Require(std::fabs(report.coherence_pct - 100.0) < 1e-9,
          "single profile Http2AlpnCoherence coherence_pct should be 100.0");

  const std::string expected_json =
      R"({"http2_window_anchored":true,"tls_alpn_order_valid":true,"sw_nav_preload_fpi_gated":true,"total_profiles":1,"coherent_profiles":1,"coherence_pct":100.00})";
  Require(prismd::Http2AlpnCoherenceToJson(report) == expected_json,
          "single-profile Http2AlpnCoherenceToJson should match canonical JSON");
}

void TestHttp2AlpnCoherenceMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("http2_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "Http2Alpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "Http2Beta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "Http2Gamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::Http2AlpnCoherence populated =
      prismd::BuildHttp2AlpnCoherence(store);
  CheckHttp2AlpnCoherenceInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile Http2AlpnCoherence total_profiles should be 3");
  Require(populated.coherent_profiles == 3,
          "multi-profile Http2AlpnCoherence coherent_profiles should be 3");
  Require(std::fabs(populated.coherence_pct - 100.0) < 1e-9,
          "multi-profile Http2AlpnCoherence coherence_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"http2_window_anchored":true,"tls_alpn_order_valid":true,"sw_nav_preload_fpi_gated":true,"total_profiles":3,"coherent_profiles":3,"coherence_pct":100.00})";
  Require(prismd::Http2AlpnCoherenceToJson(populated) ==
              expected_populated_json,
          "multi-profile Http2AlpnCoherenceToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::Http2AlpnCoherence after_delete =
      prismd::BuildHttp2AlpnCoherence(store);
  CheckHttp2AlpnCoherenceInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete Http2AlpnCoherence total_profiles should be 2");
  Require(after_delete.coherent_profiles == 2,
          "after delete Http2AlpnCoherence coherent_profiles should be 2");
  Require(std::fabs(after_delete.coherence_pct - 100.0) < 1e-9,
          "after delete Http2AlpnCoherence coherence_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"http2_window_anchored":true,"tls_alpn_order_valid":true,"sw_nav_preload_fpi_gated":true,"total_profiles":2,"coherent_profiles":2,"coherence_pct":100.00})";
  Require(prismd::Http2AlpnCoherenceToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete Http2AlpnCoherenceToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-h0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-h0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-h0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-h0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::Http2AlpnCoherence partial =
      prismd::BuildHttp2AlpnCoherence(partial_store);
  CheckHttp2AlpnCoherenceInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL Http2AlpnCoherence total_profiles should count active profiles");
  Require(partial.coherent_profiles == 2,
          "partial WAL Http2AlpnCoherence coherent_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.coherence_pct - 66.67) < 1e-9,
          "partial WAL Http2AlpnCoherence coherence_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"http2_window_anchored":true,"tls_alpn_order_valid":true,"sw_nav_preload_fpi_gated":true,"total_profiles":3,"coherent_profiles":2,"coherence_pct":66.67})";
  Require(prismd::Http2AlpnCoherenceToJson(partial) == expected_partial_json,
          "partial Http2AlpnCoherenceToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-hz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-hz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::Http2AlpnCoherence zero_cov =
      prismd::BuildHttp2AlpnCoherence(zero_store);
  CheckHttp2AlpnCoherenceInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL Http2AlpnCoherence total_profiles should be 2");
  Require(zero_cov.coherent_profiles == 0,
          "zero-coverage WAL Http2AlpnCoherence coherent_profiles should be 0");
  Require(std::fabs(zero_cov.coherence_pct - 0.0) < 1e-9,
          "zero-coverage WAL Http2AlpnCoherence coherence_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"http2_window_anchored":true,"tls_alpn_order_valid":true,"sw_nav_preload_fpi_gated":true,"total_profiles":2,"coherent_profiles":0,"coherence_pct":0.00})";
  Require(prismd::Http2AlpnCoherenceToJson(zero_cov) == expected_zero_json,
          "zero-coverage Http2AlpnCoherenceToJson should serialize 0.00");
}

void TestHttp2AlpnCoherenceToJsonCustomAndNonFinite() {
  prismd::Http2AlpnCoherence mixed{};
  mixed.http2_window_anchored = false;
  mixed.tls_alpn_order_valid = true;
  mixed.sw_nav_preload_fpi_gated = false;
  mixed.total_profiles = 8;
  mixed.coherent_profiles = 6;
  mixed.coherence_pct = 75.5;

  const std::string expected_mixed =
      R"({"http2_window_anchored":false,"tls_alpn_order_valid":true,"sw_nav_preload_fpi_gated":false,"total_profiles":8,"coherent_profiles":6,"coherence_pct":75.50})";
  Require(prismd::Http2AlpnCoherenceToJson(mixed) == expected_mixed,
          "mixed Http2AlpnCoherenceToJson should serialize all keys accurately");

  prismd::Http2AlpnCoherence all_false{};
  all_false.http2_window_anchored = false;
  all_false.tls_alpn_order_valid = false;
  all_false.sw_nav_preload_fpi_gated = false;
  all_false.total_profiles = 5;
  all_false.coherent_profiles = 1;
  all_false.coherence_pct = 20.25;

  const std::string expected_all_false =
      R"({"http2_window_anchored":false,"tls_alpn_order_valid":false,"sw_nav_preload_fpi_gated":false,"total_profiles":5,"coherent_profiles":1,"coherence_pct":20.25})";
  Require(prismd::Http2AlpnCoherenceToJson(all_false) == expected_all_false,
          "all-false Http2AlpnCoherenceToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"http2_window_anchored":false,"tls_alpn_order_valid":false,"sw_nav_preload_fpi_gated":false,"total_profiles":5,"coherent_profiles":1,"coherence_pct":0.00})";

  all_false.coherence_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::Http2AlpnCoherenceToJson(all_false) == expected_clamped,
          "Http2AlpnCoherenceToJson must clamp NaN coherence_pct to 0.00");

  all_false.coherence_pct = std::numeric_limits<double>::infinity();
  Require(prismd::Http2AlpnCoherenceToJson(all_false) == expected_clamped,
          "Http2AlpnCoherenceToJson must clamp +inf coherence_pct to 0.00");

  all_false.coherence_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::Http2AlpnCoherenceToJson(all_false) == expected_clamped,
          "Http2AlpnCoherenceToJson must clamp -inf coherence_pct to 0.00");

  all_false.coherence_pct = -0.0;
  Require(prismd::Http2AlpnCoherenceToJson(all_false) == expected_clamped,
          "Http2AlpnCoherenceToJson must normalize -0.0 coherence_pct to 0.00");
}

void TestPointerViewportGuardEmptyStore() {
  const prismd::PointerViewportGuard defaults{};
  CheckPointerViewportGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default PointerViewportGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default PointerViewportGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default PointerViewportGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("pointer_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::PointerViewportGuard report =
      prismd::BuildPointerViewportGuard(store);
  CheckPointerViewportGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store PointerViewportGuard total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store PointerViewportGuard guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store PointerViewportGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"pointer_lock_coarsened":true,"visual_viewport_letterboxed":true,"hdr_dynamic_range_anchored":true,"indexeddb_fpi_bucketed":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(prismd::PointerViewportGuardToJson(report) == expected_json,
          "empty PointerViewportGuardToJson should match canonical JSON");
}

void TestPointerViewportGuardSingleProfile() {
  ScopedTempDir temp_dir("pointer_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "PointerSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::PointerViewportGuard report =
      prismd::BuildPointerViewportGuard(store);
  CheckPointerViewportGuardInvariants(report);

  Require(report.total_profiles == 1,
          "single profile PointerViewportGuard total_profiles should be 1");
  Require(report.guarded_profiles == 1,
          "single profile PointerViewportGuard guarded_profiles should be 1");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "single profile PointerViewportGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"pointer_lock_coarsened":true,"visual_viewport_letterboxed":true,"hdr_dynamic_range_anchored":true,"indexeddb_fpi_bucketed":true,"total_profiles":1,"guarded_profiles":1,"guard_pct":100.00})";
  Require(prismd::PointerViewportGuardToJson(report) == expected_json,
          "single-profile PointerViewportGuardToJson should match canonical JSON");
}

void TestPointerViewportGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("pointer_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "PointerAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "PointerBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "PointerGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::PointerViewportGuard populated =
      prismd::BuildPointerViewportGuard(store);
  CheckPointerViewportGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile PointerViewportGuard total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "multi-profile PointerViewportGuard guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "multi-profile PointerViewportGuard guard_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"pointer_lock_coarsened":true,"visual_viewport_letterboxed":true,"hdr_dynamic_range_anchored":true,"indexeddb_fpi_bucketed":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(prismd::PointerViewportGuardToJson(populated) ==
              expected_populated_json,
          "multi-profile PointerViewportGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::PointerViewportGuard after_delete =
      prismd::BuildPointerViewportGuard(store);
  CheckPointerViewportGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete PointerViewportGuard total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete PointerViewportGuard guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete PointerViewportGuard guard_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"pointer_lock_coarsened":true,"visual_viewport_letterboxed":true,"hdr_dynamic_range_anchored":true,"indexeddb_fpi_bucketed":true,"total_profiles":2,"guarded_profiles":2,"guard_pct":100.00})";
  Require(prismd::PointerViewportGuardToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete PointerViewportGuardToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-p0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-p0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-p0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-p0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::PointerViewportGuard partial =
      prismd::BuildPointerViewportGuard(partial_store);
  CheckPointerViewportGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL PointerViewportGuard total_profiles should count active profiles");
  Require(partial.guarded_profiles == 2,
          "partial WAL PointerViewportGuard guarded_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL PointerViewportGuard guard_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"pointer_lock_coarsened":true,"visual_viewport_letterboxed":true,"hdr_dynamic_range_anchored":true,"indexeddb_fpi_bucketed":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(prismd::PointerViewportGuardToJson(partial) == expected_partial_json,
          "partial PointerViewportGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-pz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-pz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::PointerViewportGuard zero_cov =
      prismd::BuildPointerViewportGuard(zero_store);
  CheckPointerViewportGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL PointerViewportGuard total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero-coverage WAL PointerViewportGuard guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero-coverage WAL PointerViewportGuard guard_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"pointer_lock_coarsened":true,"visual_viewport_letterboxed":true,"hdr_dynamic_range_anchored":true,"indexeddb_fpi_bucketed":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(prismd::PointerViewportGuardToJson(zero_cov) == expected_zero_json,
          "zero-coverage PointerViewportGuardToJson should serialize 0.00");
}

void TestPointerViewportGuardToJsonCustomAndNonFinite() {
  prismd::PointerViewportGuard mixed{};
  mixed.pointer_lock_coarsened = false;
  mixed.visual_viewport_letterboxed = true;
  mixed.hdr_dynamic_range_anchored = false;
  mixed.indexeddb_fpi_bucketed = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string expected_mixed =
      R"({"pointer_lock_coarsened":false,"visual_viewport_letterboxed":true,"hdr_dynamic_range_anchored":false,"indexeddb_fpi_bucketed":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(prismd::PointerViewportGuardToJson(mixed) == expected_mixed,
          "mixed PointerViewportGuardToJson should serialize all keys accurately");

  prismd::PointerViewportGuard all_false{};
  all_false.pointer_lock_coarsened = false;
  all_false.visual_viewport_letterboxed = false;
  all_false.hdr_dynamic_range_anchored = false;
  all_false.indexeddb_fpi_bucketed = false;
  all_false.total_profiles = 4;
  all_false.guarded_profiles = 1;
  all_false.guard_pct = 25.25;

  const std::string expected_all_false =
      R"({"pointer_lock_coarsened":false,"visual_viewport_letterboxed":false,"hdr_dynamic_range_anchored":false,"indexeddb_fpi_bucketed":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":25.25})";
  Require(prismd::PointerViewportGuardToJson(all_false) == expected_all_false,
          "all-false PointerViewportGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"pointer_lock_coarsened":false,"visual_viewport_letterboxed":false,"hdr_dynamic_range_anchored":false,"indexeddb_fpi_bucketed":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":0.00})";

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::PointerViewportGuardToJson(all_false) == expected_clamped,
          "PointerViewportGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::PointerViewportGuardToJson(all_false) == expected_clamped,
          "PointerViewportGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::PointerViewportGuardToJson(all_false) == expected_clamped,
          "PointerViewportGuardToJson must clamp -inf guard_pct to 0.00");
}

void TestDeterminismAcrossRepeatedCalls() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DetBeta", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DetGamma", "real-ubuntu24-rtx4060-de", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "determinism test profile ids should be non-empty");

  const prismd::SvcbGreaseGuard svcb_baseline =
      prismd::BuildSvcbGreaseGuard(store);
  const std::string svcb_json_baseline =
      prismd::SvcbGreaseGuardToJson(svcb_baseline);
  CheckSvcbGreaseGuardInvariants(svcb_baseline);

  const prismd::BroadcastClipboardGuard broadcast_baseline =
      prismd::BuildBroadcastClipboardGuard(store);
  const std::string broadcast_json_baseline =
      prismd::BroadcastClipboardGuardToJson(broadcast_baseline);
  CheckBroadcastClipboardGuardInvariants(broadcast_baseline);

  const prismd::Http2AlpnCoherence http2_baseline =
      prismd::BuildHttp2AlpnCoherence(store);
  const std::string http2_json_baseline =
      prismd::Http2AlpnCoherenceToJson(http2_baseline);
  CheckHttp2AlpnCoherenceInvariants(http2_baseline);

  const prismd::PointerViewportGuard pointer_baseline =
      prismd::BuildPointerViewportGuard(store);
  const std::string pointer_json_baseline =
      prismd::PointerViewportGuardToJson(pointer_baseline);
  CheckPointerViewportGuardInvariants(pointer_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::SvcbGreaseGuard svcb_repeat =
        prismd::BuildSvcbGreaseGuard(store);
    CheckSvcbGreaseGuardInvariants(svcb_repeat);
    Require(svcb_repeat.svcb_ech_retry_partitioned ==
                svcb_baseline.svcb_ech_retry_partitioned,
            "repeated SvcbGreaseGuard svcb_ech_retry_partitioned must be deterministic");
    Require(svcb_repeat.http3_grease_seeded ==
                svcb_baseline.http3_grease_seeded,
            "repeated SvcbGreaseGuard http3_grease_seeded must be deterministic");
    Require(svcb_repeat.periodic_bg_sync_gated ==
                svcb_baseline.periodic_bg_sync_gated,
            "repeated SvcbGreaseGuard periodic_bg_sync_gated must be deterministic");
    Require(svcb_repeat.total_profiles == svcb_baseline.total_profiles,
            "repeated SvcbGreaseGuard total_profiles must be deterministic");
    Require(svcb_repeat.protected_profiles == svcb_baseline.protected_profiles,
            "repeated SvcbGreaseGuard protected_profiles must be deterministic");
    Require(std::fabs(svcb_repeat.protection_pct -
                      svcb_baseline.protection_pct) < 1e-9,
            "repeated SvcbGreaseGuard protection_pct must be deterministic");
    Require(prismd::SvcbGreaseGuardToJson(svcb_repeat) == svcb_json_baseline,
            "repeated SvcbGreaseGuardToJson must be byte-for-byte deterministic");

    const prismd::BroadcastClipboardGuard broadcast_repeat =
        prismd::BuildBroadcastClipboardGuard(store);
    CheckBroadcastClipboardGuardInvariants(broadcast_repeat);
    Require(broadcast_repeat.broadcast_channel_fpi_isolated ==
                broadcast_baseline.broadcast_channel_fpi_isolated,
            "repeated BroadcastClipboardGuard broadcast_channel_fpi_isolated must be deterministic");
    Require(broadcast_repeat.clipboard_custom_format_guarded ==
                broadcast_baseline.clipboard_custom_format_guarded,
            "repeated BroadcastClipboardGuard clipboard_custom_format_guarded must be deterministic");
    Require(broadcast_repeat.canvas_colorspace_anchored ==
                broadcast_baseline.canvas_colorspace_anchored,
            "repeated BroadcastClipboardGuard canvas_colorspace_anchored must be deterministic");
    Require(broadcast_repeat.fullscreen_letterbox_clamped ==
                broadcast_baseline.fullscreen_letterbox_clamped,
            "repeated BroadcastClipboardGuard fullscreen_letterbox_clamped must be deterministic");
    Require(broadcast_repeat.total_profiles ==
                broadcast_baseline.total_profiles,
            "repeated BroadcastClipboardGuard total_profiles must be deterministic");
    Require(broadcast_repeat.isolated_profiles ==
                broadcast_baseline.isolated_profiles,
            "repeated BroadcastClipboardGuard isolated_profiles must be deterministic");
    Require(std::fabs(broadcast_repeat.isolation_pct -
                      broadcast_baseline.isolation_pct) < 1e-9,
            "repeated BroadcastClipboardGuard isolation_pct must be deterministic");
    Require(prismd::BroadcastClipboardGuardToJson(broadcast_repeat) ==
                broadcast_json_baseline,
            "repeated BroadcastClipboardGuardToJson must be byte-for-byte deterministic");

    const prismd::Http2AlpnCoherence http2_repeat =
        prismd::BuildHttp2AlpnCoherence(store);
    CheckHttp2AlpnCoherenceInvariants(http2_repeat);
    Require(http2_repeat.http2_window_anchored ==
                http2_baseline.http2_window_anchored,
            "repeated Http2AlpnCoherence http2_window_anchored must be deterministic");
    Require(http2_repeat.tls_alpn_order_valid ==
                http2_baseline.tls_alpn_order_valid,
            "repeated Http2AlpnCoherence tls_alpn_order_valid must be deterministic");
    Require(http2_repeat.sw_nav_preload_fpi_gated ==
                http2_baseline.sw_nav_preload_fpi_gated,
            "repeated Http2AlpnCoherence sw_nav_preload_fpi_gated must be deterministic");
    Require(http2_repeat.total_profiles == http2_baseline.total_profiles,
            "repeated Http2AlpnCoherence total_profiles must be deterministic");
    Require(http2_repeat.coherent_profiles == http2_baseline.coherent_profiles,
            "repeated Http2AlpnCoherence coherent_profiles must be deterministic");
    Require(std::fabs(http2_repeat.coherence_pct -
                      http2_baseline.coherence_pct) < 1e-9,
            "repeated Http2AlpnCoherence coherence_pct must be deterministic");
    Require(prismd::Http2AlpnCoherenceToJson(http2_repeat) ==
                http2_json_baseline,
            "repeated Http2AlpnCoherenceToJson must be byte-for-byte deterministic");

    const prismd::PointerViewportGuard pointer_repeat =
        prismd::BuildPointerViewportGuard(store);
    CheckPointerViewportGuardInvariants(pointer_repeat);
    Require(pointer_repeat.pointer_lock_coarsened ==
                pointer_baseline.pointer_lock_coarsened,
            "repeated PointerViewportGuard pointer_lock_coarsened must be deterministic");
    Require(pointer_repeat.visual_viewport_letterboxed ==
                pointer_baseline.visual_viewport_letterboxed,
            "repeated PointerViewportGuard visual_viewport_letterboxed must be deterministic");
    Require(pointer_repeat.hdr_dynamic_range_anchored ==
                pointer_baseline.hdr_dynamic_range_anchored,
            "repeated PointerViewportGuard hdr_dynamic_range_anchored must be deterministic");
    Require(pointer_repeat.indexeddb_fpi_bucketed ==
                pointer_baseline.indexeddb_fpi_bucketed,
            "repeated PointerViewportGuard indexeddb_fpi_bucketed must be deterministic");
    Require(pointer_repeat.total_profiles == pointer_baseline.total_profiles,
            "repeated PointerViewportGuard total_profiles must be deterministic");
    Require(pointer_repeat.guarded_profiles ==
                pointer_baseline.guarded_profiles,
            "repeated PointerViewportGuard guarded_profiles must be deterministic");
    Require(std::fabs(pointer_repeat.guard_pct - pointer_baseline.guard_pct) <
                1e-9,
            "repeated PointerViewportGuard guard_pct must be deterministic");
    Require(prismd::PointerViewportGuardToJson(pointer_repeat) ==
                pointer_json_baseline,
            "repeated PointerViewportGuardToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestSvcbGreaseGuardEmptyStore();
  TestSvcbGreaseGuardSingleProfile();
  TestSvcbGreaseGuardMultiProfileDeletionAndCoverageMath();
  TestSvcbGreaseGuardToJsonCustomAndNonFinite();

  TestBroadcastClipboardGuardEmptyStore();
  TestBroadcastClipboardGuardSingleProfile();
  TestBroadcastClipboardGuardMultiProfileDeletionAndCoverageMath();
  TestBroadcastClipboardGuardToJsonCustomAndNonFinite();

  TestHttp2AlpnCoherenceEmptyStore();
  TestHttp2AlpnCoherenceSingleProfile();
  TestHttp2AlpnCoherenceMultiProfileDeletionAndCoverageMath();
  TestHttp2AlpnCoherenceToJsonCustomAndNonFinite();

  TestPointerViewportGuardEmptyStore();
  TestPointerViewportGuardSingleProfile();
  TestPointerViewportGuardMultiProfileDeletionAndCoverageMath();
  TestPointerViewportGuardToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_svcb_and_http2_guards","status":"PASS"})"
      << "\n";
  return 0;
}
