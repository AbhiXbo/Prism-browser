// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Wave 20-21 Privacy Guards:
// Per-Profile TLS Key Share Order, Web Locks & Shared Storage Guard,
// ResizeObserver & Text Metrics Audit Inspector,
// Privacy Sandbox & First-Party Isolation Guard, and
// LoAF & QUIC Datagram Audit Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "loaf_quic_datagram_audit.h"
#include "privacy_sandbox_fpi_guard.h"
#include "profile_store.h"
#include "resize_observer_text_audit.h"
#include "tls_keyshare_weblocks_guard.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

void RequireNoRawControlChars(const std::string& json, const char* context) {
  for (const unsigned char ch : json) {
    Require(ch >= 0x20 && ch != 0x7F, context);
  }
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_wave20_21_privacy_guards_test_" + suffix + "_" +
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

void CheckTlsKeyshareWeblocksGuardInvariants(
    const prismd::TlsKeyshareWeblocksGuard& report) {
  Require(report.tls_key_share_order_anchored,
          "invariant: tls_key_share_order_anchored must be true");
  Require(report.web_locks_fpi_partitioned,
          "invariant: web_locks_fpi_partitioned must be true");
  Require(report.shared_storage_disabled,
          "invariant: shared_storage_disabled must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckResizeObserverTextAuditInvariants(
    const prismd::ResizeObserverTextAudit& report) {
  Require(report.resize_observer_quantized,
          "invariant: resize_observer_quantized must be true");
  Require(report.canvas_text_metrics_quantized,
          "invariant: canvas_text_metrics_quantized must be true");
  Require(report.font_feature_settings_anchored,
          "invariant: font_feature_settings_anchored must be true");
  Require(report.ice_ephemeral_ufrag_isolated,
          "invariant: ice_ephemeral_ufrag_isolated must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckPrivacySandboxFpiGuardInvariants(
    const prismd::PrivacySandboxFpiGuard& report) {
  Require(report.topics_api_disabled,
          "invariant: topics_api_disabled must be true");
  Require(report.fenced_frames_fpi_gated,
          "invariant: fenced_frames_fpi_gated must be true");
  Require(report.trust_tokens_disabled,
          "invariant: trust_tokens_disabled must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckLoafQuicDatagramAuditInvariants(
    const prismd::LoafQuicDatagramAudit& report) {
  Require(report.loaf_timing_coarsened,
          "invariant: loaf_timing_coarsened must be true");
  Require(report.quic_datagram_mtu_clamped,
          "invariant: quic_datagram_mtu_clamped must be true");
  Require(report.tls_sigalgs_order_anchored,
          "invariant: tls_sigalgs_order_anchored must be true");
  Require(report.sampler_anisotropy_anchored,
          "invariant: sampler_anisotropy_anchored must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void TestTlsKeyshareWeblocksGuardEmptyStore() {
  const prismd::TlsKeyshareWeblocksGuard defaults{};
  CheckTlsKeyshareWeblocksGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default TlsKeyshareWeblocksGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default TlsKeyshareWeblocksGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default TlsKeyshareWeblocksGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("tls_keyshare_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::TlsKeyshareWeblocksGuard report =
      prismd::BuildTlsKeyshareWeblocksGuard(store);
  CheckTlsKeyshareWeblocksGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store TlsKeyshareWeblocksGuard total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store TlsKeyshareWeblocksGuard guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store TlsKeyshareWeblocksGuard guard_pct should be 100.0");

  const std::string json = prismd::TlsKeyshareWeblocksGuardToJson(report);
  RequireNoRawControlChars(
      json, "empty TlsKeyshareWeblocksGuardToJson must contain no control chars");
  const std::string expected_json =
      R"({"tls_key_share_order_anchored":true,"web_locks_fpi_partitioned":true,"shared_storage_disabled":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(json == expected_json,
          "empty TlsKeyshareWeblocksGuardToJson should match canonical JSON");
}

void TestTlsKeyshareWeblocksGuardPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("tls_keyshare_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "TlsKeyshareAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "TlsKeyshareBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "TlsKeyshareGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::TlsKeyshareWeblocksGuard populated =
      prismd::BuildTlsKeyshareWeblocksGuard(store);
  CheckTlsKeyshareWeblocksGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated TlsKeyshareWeblocksGuard total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "populated TlsKeyshareWeblocksGuard guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated TlsKeyshareWeblocksGuard guard_pct should be 100.0");

  const std::string populated_json =
      prismd::TlsKeyshareWeblocksGuardToJson(populated);
  RequireNoRawControlChars(
      populated_json,
      "populated TlsKeyshareWeblocksGuardToJson must contain no control chars");
  const std::string expected_populated_json =
      R"({"tls_key_share_order_anchored":true,"web_locks_fpi_partitioned":true,"shared_storage_disabled":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated TlsKeyshareWeblocksGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::TlsKeyshareWeblocksGuard after_delete =
      prismd::BuildTlsKeyshareWeblocksGuard(store);
  CheckTlsKeyshareWeblocksGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete TlsKeyshareWeblocksGuard total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete TlsKeyshareWeblocksGuard guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete TlsKeyshareWeblocksGuard guard_pct should remain 100.0");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-tk000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-tk000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-tk000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-tk000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::TlsKeyshareWeblocksGuard partial =
      prismd::BuildTlsKeyshareWeblocksGuard(partial_store);
  CheckTlsKeyshareWeblocksGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL TlsKeyshareWeblocksGuard total_profiles should be 3");
  Require(partial.guarded_profiles == 2,
          "partial WAL TlsKeyshareWeblocksGuard guarded_profiles should be 2");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL TlsKeyshareWeblocksGuard guard_pct should equal 66.67");

  const std::string partial_json =
      prismd::TlsKeyshareWeblocksGuardToJson(partial);
  RequireNoRawControlChars(
      partial_json,
      "partial TlsKeyshareWeblocksGuardToJson must contain no control chars");
  const std::string expected_partial_json =
      R"({"tls_key_share_order_anchored":true,"web_locks_fpi_partitioned":true,"shared_storage_disabled":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial TlsKeyshareWeblocksGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-tkz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-tkz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::TlsKeyshareWeblocksGuard zero_cov =
      prismd::BuildTlsKeyshareWeblocksGuard(zero_store);
  CheckTlsKeyshareWeblocksGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL TlsKeyshareWeblocksGuard total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero WAL TlsKeyshareWeblocksGuard guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL TlsKeyshareWeblocksGuard guard_pct should be 0.0");

  const std::string zero_json = prismd::TlsKeyshareWeblocksGuardToJson(zero_cov);
  RequireNoRawControlChars(
      zero_json,
      "zero TlsKeyshareWeblocksGuardToJson must contain no control chars");
  const std::string expected_zero_json =
      R"({"tls_key_share_order_anchored":true,"web_locks_fpi_partitioned":true,"shared_storage_disabled":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero TlsKeyshareWeblocksGuardToJson should serialize 0.00");
}

void TestTlsKeyshareWeblocksGuardToJsonCustomAndNonFinite() {
  prismd::TlsKeyshareWeblocksGuard mixed{};
  mixed.tls_key_share_order_anchored = false;
  mixed.web_locks_fpi_partitioned = true;
  mixed.shared_storage_disabled = false;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_json = prismd::TlsKeyshareWeblocksGuardToJson(mixed);
  RequireNoRawControlChars(
      mixed_json,
      "mixed TlsKeyshareWeblocksGuardToJson must contain no control chars");
  const std::string expected_mixed =
      R"({"tls_key_share_order_anchored":false,"web_locks_fpi_partitioned":true,"shared_storage_disabled":false,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_json == expected_mixed,
          "mixed TlsKeyshareWeblocksGuardToJson should serialize all keys");

  prismd::TlsKeyshareWeblocksGuard all_false{};
  all_false.tls_key_share_order_anchored = false;
  all_false.web_locks_fpi_partitioned = false;
  all_false.shared_storage_disabled = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;
  all_false.guard_pct = 20.25;

  const std::string expected_clamped =
      R"({"tls_key_share_order_anchored":false,"web_locks_fpi_partitioned":false,"shared_storage_disabled":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::TlsKeyshareWeblocksGuardToJson(all_false) == expected_clamped,
          "TlsKeyshareWeblocksGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::TlsKeyshareWeblocksGuardToJson(all_false) == expected_clamped,
          "TlsKeyshareWeblocksGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::TlsKeyshareWeblocksGuardToJson(all_false) == expected_clamped,
          "TlsKeyshareWeblocksGuardToJson must clamp -inf guard_pct to 0.00");

  all_false.guard_pct = -0.0;
  Require(prismd::TlsKeyshareWeblocksGuardToJson(all_false) == expected_clamped,
          "TlsKeyshareWeblocksGuardToJson must normalize -0.0 guard_pct to 0.00");
}

void TestResizeObserverTextAuditEmptyStore() {
  const prismd::ResizeObserverTextAudit defaults{};
  CheckResizeObserverTextAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default ResizeObserverTextAudit total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default ResizeObserverTextAudit audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default ResizeObserverTextAudit audit_pct should be 100.0");

  ScopedTempDir temp_dir("resize_observer_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ResizeObserverTextAudit report =
      prismd::BuildResizeObserverTextAudit(store);
  CheckResizeObserverTextAuditInvariants(report);

  Require(report.total_profiles == 0,
          "empty store ResizeObserverTextAudit total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store ResizeObserverTextAudit audited_profiles should be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store ResizeObserverTextAudit audit_pct should be 100.0");

  const std::string json = prismd::ResizeObserverTextAuditToJson(report);
  RequireNoRawControlChars(
      json, "empty ResizeObserverTextAuditToJson must contain no control chars");
  const std::string expected_json =
      R"({"resize_observer_quantized":true,"canvas_text_metrics_quantized":true,"font_feature_settings_anchored":true,"ice_ephemeral_ufrag_isolated":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(json == expected_json,
          "empty ResizeObserverTextAuditToJson should match canonical JSON");
}

void TestResizeObserverTextAuditPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("resize_observer_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "ResizeAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "ResizeBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "ResizeGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::ResizeObserverTextAudit populated =
      prismd::BuildResizeObserverTextAudit(store);
  CheckResizeObserverTextAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated ResizeObserverTextAudit total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "populated ResizeObserverTextAudit audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated ResizeObserverTextAudit audit_pct should be 100.0");

  const std::string populated_json =
      prismd::ResizeObserverTextAuditToJson(populated);
  RequireNoRawControlChars(
      populated_json,
      "populated ResizeObserverTextAuditToJson must contain no control chars");
  const std::string expected_populated_json =
      R"({"resize_observer_quantized":true,"canvas_text_metrics_quantized":true,"font_feature_settings_anchored":true,"ice_ephemeral_ufrag_isolated":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated ResizeObserverTextAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::ResizeObserverTextAudit after_delete =
      prismd::BuildResizeObserverTextAudit(store);
  CheckResizeObserverTextAuditInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete ResizeObserverTextAudit total_profiles should be 2");
  Require(after_delete.audited_profiles == 2,
          "after delete ResizeObserverTextAudit audited_profiles should be 2");
  Require(std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
          "after delete ResizeObserverTextAudit audit_pct should remain 100.0");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-ro000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-ro000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-ro000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-ro000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::ResizeObserverTextAudit partial =
      prismd::BuildResizeObserverTextAudit(partial_store);
  CheckResizeObserverTextAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL ResizeObserverTextAudit total_profiles should be 3");
  Require(partial.audited_profiles == 2,
          "partial WAL ResizeObserverTextAudit audited_profiles should be 2");
  Require(std::fabs(partial.audit_pct - 66.67) < 1e-9,
          "partial WAL ResizeObserverTextAudit audit_pct should equal 66.67");

  const std::string partial_json =
      prismd::ResizeObserverTextAuditToJson(partial);
  RequireNoRawControlChars(
      partial_json,
      "partial ResizeObserverTextAuditToJson must contain no control chars");
  const std::string expected_partial_json =
      R"({"resize_observer_quantized":true,"canvas_text_metrics_quantized":true,"font_feature_settings_anchored":true,"ice_ephemeral_ufrag_isolated":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial ResizeObserverTextAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-roz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-roz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::ResizeObserverTextAudit zero_cov =
      prismd::BuildResizeObserverTextAudit(zero_store);
  CheckResizeObserverTextAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL ResizeObserverTextAudit total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero WAL ResizeObserverTextAudit audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL ResizeObserverTextAudit audit_pct should be 0.0");

  const std::string zero_json = prismd::ResizeObserverTextAuditToJson(zero_cov);
  RequireNoRawControlChars(
      zero_json,
      "zero ResizeObserverTextAuditToJson must contain no control chars");
  const std::string expected_zero_json =
      R"({"resize_observer_quantized":true,"canvas_text_metrics_quantized":true,"font_feature_settings_anchored":true,"ice_ephemeral_ufrag_isolated":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero ResizeObserverTextAuditToJson should serialize 0.00");
}

void TestResizeObserverTextAuditToJsonCustomAndNonFinite() {
  prismd::ResizeObserverTextAudit mixed{};
  mixed.resize_observer_quantized = false;
  mixed.canvas_text_metrics_quantized = true;
  mixed.font_feature_settings_anchored = false;
  mixed.ice_ephemeral_ufrag_isolated = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_json = prismd::ResizeObserverTextAuditToJson(mixed);
  RequireNoRawControlChars(
      mixed_json,
      "mixed ResizeObserverTextAuditToJson must contain no control chars");
  const std::string expected_mixed =
      R"({"resize_observer_quantized":false,"canvas_text_metrics_quantized":true,"font_feature_settings_anchored":false,"ice_ephemeral_ufrag_isolated":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_json == expected_mixed,
          "mixed ResizeObserverTextAuditToJson should serialize all keys");

  prismd::ResizeObserverTextAudit all_false{};
  all_false.resize_observer_quantized = false;
  all_false.canvas_text_metrics_quantized = false;
  all_false.font_feature_settings_anchored = false;
  all_false.ice_ephemeral_ufrag_isolated = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;
  all_false.audit_pct = 25.25;

  const std::string expected_clamped =
      R"({"resize_observer_quantized":false,"canvas_text_metrics_quantized":false,"font_feature_settings_anchored":false,"ice_ephemeral_ufrag_isolated":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::ResizeObserverTextAuditToJson(all_false) == expected_clamped,
          "ResizeObserverTextAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(prismd::ResizeObserverTextAuditToJson(all_false) == expected_clamped,
          "ResizeObserverTextAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::ResizeObserverTextAuditToJson(all_false) == expected_clamped,
          "ResizeObserverTextAuditToJson must clamp -inf audit_pct to 0.00");
}

void TestPrivacySandboxFpiGuardEmptyStore() {
  const prismd::PrivacySandboxFpiGuard defaults{};
  CheckPrivacySandboxFpiGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default PrivacySandboxFpiGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default PrivacySandboxFpiGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default PrivacySandboxFpiGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("privacy_sandbox_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::PrivacySandboxFpiGuard report =
      prismd::BuildPrivacySandboxFpiGuard(store);
  CheckPrivacySandboxFpiGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store PrivacySandboxFpiGuard total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store PrivacySandboxFpiGuard guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store PrivacySandboxFpiGuard guard_pct should be 100.0");

  const std::string json = prismd::PrivacySandboxFpiGuardToJson(report);
  RequireNoRawControlChars(
      json, "empty PrivacySandboxFpiGuardToJson must contain no control chars");
  const std::string expected_json =
      R"({"topics_api_disabled":true,"fenced_frames_fpi_gated":true,"trust_tokens_disabled":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(json == expected_json,
          "empty PrivacySandboxFpiGuardToJson should match canonical JSON");
}

void TestPrivacySandboxFpiGuardPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("privacy_sandbox_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "PrivacySandboxAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "PrivacySandboxBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "PrivacySandboxGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::PrivacySandboxFpiGuard populated =
      prismd::BuildPrivacySandboxFpiGuard(store);
  CheckPrivacySandboxFpiGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated PrivacySandboxFpiGuard total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "populated PrivacySandboxFpiGuard guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated PrivacySandboxFpiGuard guard_pct should be 100.0");

  const std::string populated_json =
      prismd::PrivacySandboxFpiGuardToJson(populated);
  RequireNoRawControlChars(
      populated_json,
      "populated PrivacySandboxFpiGuardToJson must contain no control chars");
  const std::string expected_populated_json =
      R"({"topics_api_disabled":true,"fenced_frames_fpi_gated":true,"trust_tokens_disabled":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated PrivacySandboxFpiGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::PrivacySandboxFpiGuard after_delete =
      prismd::BuildPrivacySandboxFpiGuard(store);
  CheckPrivacySandboxFpiGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete PrivacySandboxFpiGuard total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete PrivacySandboxFpiGuard guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete PrivacySandboxFpiGuard guard_pct should remain 100.0");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-ps000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-ps000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-ps000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-ps000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::PrivacySandboxFpiGuard partial =
      prismd::BuildPrivacySandboxFpiGuard(partial_store);
  CheckPrivacySandboxFpiGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL PrivacySandboxFpiGuard total_profiles should be 3");
  Require(partial.guarded_profiles == 2,
          "partial WAL PrivacySandboxFpiGuard guarded_profiles should be 2");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL PrivacySandboxFpiGuard guard_pct should equal 66.67");

  const std::string partial_json =
      prismd::PrivacySandboxFpiGuardToJson(partial);
  RequireNoRawControlChars(
      partial_json,
      "partial PrivacySandboxFpiGuardToJson must contain no control chars");
  const std::string expected_partial_json =
      R"({"topics_api_disabled":true,"fenced_frames_fpi_gated":true,"trust_tokens_disabled":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial PrivacySandboxFpiGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-psz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-psz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::PrivacySandboxFpiGuard zero_cov =
      prismd::BuildPrivacySandboxFpiGuard(zero_store);
  CheckPrivacySandboxFpiGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL PrivacySandboxFpiGuard total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero WAL PrivacySandboxFpiGuard guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL PrivacySandboxFpiGuard guard_pct should be 0.0");

  const std::string zero_json = prismd::PrivacySandboxFpiGuardToJson(zero_cov);
  RequireNoRawControlChars(
      zero_json,
      "zero PrivacySandboxFpiGuardToJson must contain no control chars");
  const std::string expected_zero_json =
      R"({"topics_api_disabled":true,"fenced_frames_fpi_gated":true,"trust_tokens_disabled":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero PrivacySandboxFpiGuardToJson should serialize 0.00");
}

void TestPrivacySandboxFpiGuardToJsonCustomAndNonFinite() {
  prismd::PrivacySandboxFpiGuard mixed{};
  mixed.topics_api_disabled = false;
  mixed.fenced_frames_fpi_gated = true;
  mixed.trust_tokens_disabled = false;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_json = prismd::PrivacySandboxFpiGuardToJson(mixed);
  RequireNoRawControlChars(
      mixed_json,
      "mixed PrivacySandboxFpiGuardToJson must contain no control chars");
  const std::string expected_mixed =
      R"({"topics_api_disabled":false,"fenced_frames_fpi_gated":true,"trust_tokens_disabled":false,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_json == expected_mixed,
          "mixed PrivacySandboxFpiGuardToJson should serialize all keys");

  prismd::PrivacySandboxFpiGuard all_false{};
  all_false.topics_api_disabled = false;
  all_false.fenced_frames_fpi_gated = false;
  all_false.trust_tokens_disabled = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;
  all_false.guard_pct = 20.25;

  const std::string expected_clamped =
      R"({"topics_api_disabled":false,"fenced_frames_fpi_gated":false,"trust_tokens_disabled":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::PrivacySandboxFpiGuardToJson(all_false) == expected_clamped,
          "PrivacySandboxFpiGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::PrivacySandboxFpiGuardToJson(all_false) == expected_clamped,
          "PrivacySandboxFpiGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::PrivacySandboxFpiGuardToJson(all_false) == expected_clamped,
          "PrivacySandboxFpiGuardToJson must clamp -inf guard_pct to 0.00");

  all_false.guard_pct = -0.0;
  Require(prismd::PrivacySandboxFpiGuardToJson(all_false) == expected_clamped,
          "PrivacySandboxFpiGuardToJson must normalize -0.0 guard_pct to 0.00");
}

void TestLoafQuicDatagramAuditEmptyStore() {
  const prismd::LoafQuicDatagramAudit defaults{};
  CheckLoafQuicDatagramAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default LoafQuicDatagramAudit total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default LoafQuicDatagramAudit audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default LoafQuicDatagramAudit audit_pct should be 100.0");

  ScopedTempDir temp_dir("loaf_quic_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::LoafQuicDatagramAudit report =
      prismd::BuildLoafQuicDatagramAudit(store);
  CheckLoafQuicDatagramAuditInvariants(report);

  Require(report.total_profiles == 0,
          "empty store LoafQuicDatagramAudit total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store LoafQuicDatagramAudit audited_profiles should be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store LoafQuicDatagramAudit audit_pct should be 100.0");

  const std::string json = prismd::LoafQuicDatagramAuditToJson(report);
  RequireNoRawControlChars(
      json, "empty LoafQuicDatagramAuditToJson must contain no control chars");
  const std::string expected_json =
      R"({"loaf_timing_coarsened":true,"quic_datagram_mtu_clamped":true,"tls_sigalgs_order_anchored":true,"sampler_anisotropy_anchored":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(json == expected_json,
          "empty LoafQuicDatagramAuditToJson should match canonical JSON");
}

void TestLoafQuicDatagramAuditPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("loaf_quic_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "LoafQuicAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "LoafQuicBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "LoafQuicGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::LoafQuicDatagramAudit populated =
      prismd::BuildLoafQuicDatagramAudit(store);
  CheckLoafQuicDatagramAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated LoafQuicDatagramAudit total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "populated LoafQuicDatagramAudit audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated LoafQuicDatagramAudit audit_pct should be 100.0");

  const std::string populated_json =
      prismd::LoafQuicDatagramAuditToJson(populated);
  RequireNoRawControlChars(
      populated_json,
      "populated LoafQuicDatagramAuditToJson must contain no control chars");
  const std::string expected_populated_json =
      R"({"loaf_timing_coarsened":true,"quic_datagram_mtu_clamped":true,"tls_sigalgs_order_anchored":true,"sampler_anisotropy_anchored":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated LoafQuicDatagramAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::LoafQuicDatagramAudit after_delete =
      prismd::BuildLoafQuicDatagramAudit(store);
  CheckLoafQuicDatagramAuditInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete LoafQuicDatagramAudit total_profiles should be 2");
  Require(after_delete.audited_profiles == 2,
          "after delete LoafQuicDatagramAudit audited_profiles should be 2");
  Require(std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
          "after delete LoafQuicDatagramAudit audit_pct should remain 100.0");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-lq000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-lq000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-lq000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-lq000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::LoafQuicDatagramAudit partial =
      prismd::BuildLoafQuicDatagramAudit(partial_store);
  CheckLoafQuicDatagramAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL LoafQuicDatagramAudit total_profiles should be 3");
  Require(partial.audited_profiles == 2,
          "partial WAL LoafQuicDatagramAudit audited_profiles should be 2");
  Require(std::fabs(partial.audit_pct - 66.67) < 1e-9,
          "partial WAL LoafQuicDatagramAudit audit_pct should equal 66.67");

  const std::string partial_json = prismd::LoafQuicDatagramAuditToJson(partial);
  RequireNoRawControlChars(
      partial_json,
      "partial LoafQuicDatagramAuditToJson must contain no control chars");
  const std::string expected_partial_json =
      R"({"loaf_timing_coarsened":true,"quic_datagram_mtu_clamped":true,"tls_sigalgs_order_anchored":true,"sampler_anisotropy_anchored":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial LoafQuicDatagramAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-lqz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-lqz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::LoafQuicDatagramAudit zero_cov =
      prismd::BuildLoafQuicDatagramAudit(zero_store);
  CheckLoafQuicDatagramAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL LoafQuicDatagramAudit total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero WAL LoafQuicDatagramAudit audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL LoafQuicDatagramAudit audit_pct should be 0.0");

  const std::string zero_json = prismd::LoafQuicDatagramAuditToJson(zero_cov);
  RequireNoRawControlChars(
      zero_json,
      "zero LoafQuicDatagramAuditToJson must contain no control chars");
  const std::string expected_zero_json =
      R"({"loaf_timing_coarsened":true,"quic_datagram_mtu_clamped":true,"tls_sigalgs_order_anchored":true,"sampler_anisotropy_anchored":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero LoafQuicDatagramAuditToJson should serialize 0.00");
}

void TestLoafQuicDatagramAuditToJsonCustomAndNonFinite() {
  prismd::LoafQuicDatagramAudit mixed{};
  mixed.loaf_timing_coarsened = false;
  mixed.quic_datagram_mtu_clamped = true;
  mixed.tls_sigalgs_order_anchored = false;
  mixed.sampler_anisotropy_anchored = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_json = prismd::LoafQuicDatagramAuditToJson(mixed);
  RequireNoRawControlChars(
      mixed_json,
      "mixed LoafQuicDatagramAuditToJson must contain no control chars");
  const std::string expected_mixed =
      R"({"loaf_timing_coarsened":false,"quic_datagram_mtu_clamped":true,"tls_sigalgs_order_anchored":false,"sampler_anisotropy_anchored":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_json == expected_mixed,
          "mixed LoafQuicDatagramAuditToJson should serialize all keys");

  prismd::LoafQuicDatagramAudit all_false{};
  all_false.loaf_timing_coarsened = false;
  all_false.quic_datagram_mtu_clamped = false;
  all_false.tls_sigalgs_order_anchored = false;
  all_false.sampler_anisotropy_anchored = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;
  all_false.audit_pct = 25.25;

  const std::string expected_clamped =
      R"({"loaf_timing_coarsened":false,"quic_datagram_mtu_clamped":false,"tls_sigalgs_order_anchored":false,"sampler_anisotropy_anchored":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::LoafQuicDatagramAuditToJson(all_false) == expected_clamped,
          "LoafQuicDatagramAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(prismd::LoafQuicDatagramAuditToJson(all_false) == expected_clamped,
          "LoafQuicDatagramAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::LoafQuicDatagramAuditToJson(all_false) == expected_clamped,
          "LoafQuicDatagramAuditToJson must clamp -inf audit_pct to 0.00");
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

  const prismd::TlsKeyshareWeblocksGuard tls_base =
      prismd::BuildTlsKeyshareWeblocksGuard(store);
  const std::string tls_json_base =
      prismd::TlsKeyshareWeblocksGuardToJson(tls_base);
  CheckTlsKeyshareWeblocksGuardInvariants(tls_base);
  RequireNoRawControlChars(
      tls_json_base,
      "determinism TlsKeyshareWeblocksGuardToJson must contain no control chars");

  const prismd::ResizeObserverTextAudit ro_base =
      prismd::BuildResizeObserverTextAudit(store);
  const std::string ro_json_base =
      prismd::ResizeObserverTextAuditToJson(ro_base);
  CheckResizeObserverTextAuditInvariants(ro_base);
  RequireNoRawControlChars(
      ro_json_base,
      "determinism ResizeObserverTextAuditToJson must contain no control chars");

  const prismd::PrivacySandboxFpiGuard ps_base =
      prismd::BuildPrivacySandboxFpiGuard(store);
  const std::string ps_json_base =
      prismd::PrivacySandboxFpiGuardToJson(ps_base);
  CheckPrivacySandboxFpiGuardInvariants(ps_base);
  RequireNoRawControlChars(
      ps_json_base,
      "determinism PrivacySandboxFpiGuardToJson must contain no control chars");

  const prismd::LoafQuicDatagramAudit lq_base =
      prismd::BuildLoafQuicDatagramAudit(store);
  const std::string lq_json_base =
      prismd::LoafQuicDatagramAuditToJson(lq_base);
  CheckLoafQuicDatagramAuditInvariants(lq_base);
  RequireNoRawControlChars(
      lq_json_base,
      "determinism LoafQuicDatagramAuditToJson must contain no control chars");

  for (int i = 0; i < 5; ++i) {
    const prismd::TlsKeyshareWeblocksGuard tls_rep =
        prismd::BuildTlsKeyshareWeblocksGuard(store);
    CheckTlsKeyshareWeblocksGuardInvariants(tls_rep);
    Require(tls_rep.tls_key_share_order_anchored ==
                tls_base.tls_key_share_order_anchored,
            "repeated TlsKeyshareWeblocksGuard tls_key_share_order_anchored must be deterministic");
    Require(tls_rep.web_locks_fpi_partitioned ==
                tls_base.web_locks_fpi_partitioned,
            "repeated TlsKeyshareWeblocksGuard web_locks_fpi_partitioned must be deterministic");
    Require(tls_rep.shared_storage_disabled == tls_base.shared_storage_disabled,
            "repeated TlsKeyshareWeblocksGuard shared_storage_disabled must be deterministic");
    Require(tls_rep.total_profiles == tls_base.total_profiles,
            "repeated TlsKeyshareWeblocksGuard total_profiles must be deterministic");
    Require(tls_rep.guarded_profiles == tls_base.guarded_profiles,
            "repeated TlsKeyshareWeblocksGuard guarded_profiles must be deterministic");
    Require(std::fabs(tls_rep.guard_pct - tls_base.guard_pct) < 1e-9,
            "repeated TlsKeyshareWeblocksGuard guard_pct must be deterministic");
    Require(prismd::TlsKeyshareWeblocksGuardToJson(tls_rep) == tls_json_base,
            "repeated TlsKeyshareWeblocksGuardToJson must be byte-for-byte deterministic");

    const prismd::ResizeObserverTextAudit ro_rep =
        prismd::BuildResizeObserverTextAudit(store);
    CheckResizeObserverTextAuditInvariants(ro_rep);
    Require(ro_rep.resize_observer_quantized ==
                ro_base.resize_observer_quantized,
            "repeated ResizeObserverTextAudit resize_observer_quantized must be deterministic");
    Require(ro_rep.canvas_text_metrics_quantized ==
                ro_base.canvas_text_metrics_quantized,
            "repeated ResizeObserverTextAudit canvas_text_metrics_quantized must be deterministic");
    Require(ro_rep.font_feature_settings_anchored ==
                ro_base.font_feature_settings_anchored,
            "repeated ResizeObserverTextAudit font_feature_settings_anchored must be deterministic");
    Require(ro_rep.ice_ephemeral_ufrag_isolated ==
                ro_base.ice_ephemeral_ufrag_isolated,
            "repeated ResizeObserverTextAudit ice_ephemeral_ufrag_isolated must be deterministic");
    Require(ro_rep.total_profiles == ro_base.total_profiles,
            "repeated ResizeObserverTextAudit total_profiles must be deterministic");
    Require(ro_rep.audited_profiles == ro_base.audited_profiles,
            "repeated ResizeObserverTextAudit audited_profiles must be deterministic");
    Require(std::fabs(ro_rep.audit_pct - ro_base.audit_pct) < 1e-9,
            "repeated ResizeObserverTextAudit audit_pct must be deterministic");
    Require(prismd::ResizeObserverTextAuditToJson(ro_rep) == ro_json_base,
            "repeated ResizeObserverTextAuditToJson must be byte-for-byte deterministic");

    const prismd::PrivacySandboxFpiGuard ps_rep =
        prismd::BuildPrivacySandboxFpiGuard(store);
    CheckPrivacySandboxFpiGuardInvariants(ps_rep);
    Require(ps_rep.topics_api_disabled == ps_base.topics_api_disabled,
            "repeated PrivacySandboxFpiGuard topics_api_disabled must be deterministic");
    Require(ps_rep.fenced_frames_fpi_gated == ps_base.fenced_frames_fpi_gated,
            "repeated PrivacySandboxFpiGuard fenced_frames_fpi_gated must be deterministic");
    Require(ps_rep.trust_tokens_disabled == ps_base.trust_tokens_disabled,
            "repeated PrivacySandboxFpiGuard trust_tokens_disabled must be deterministic");
    Require(ps_rep.total_profiles == ps_base.total_profiles,
            "repeated PrivacySandboxFpiGuard total_profiles must be deterministic");
    Require(ps_rep.guarded_profiles == ps_base.guarded_profiles,
            "repeated PrivacySandboxFpiGuard guarded_profiles must be deterministic");
    Require(std::fabs(ps_rep.guard_pct - ps_base.guard_pct) < 1e-9,
            "repeated PrivacySandboxFpiGuard guard_pct must be deterministic");
    Require(prismd::PrivacySandboxFpiGuardToJson(ps_rep) == ps_json_base,
            "repeated PrivacySandboxFpiGuardToJson must be byte-for-byte deterministic");

    const prismd::LoafQuicDatagramAudit lq_rep =
        prismd::BuildLoafQuicDatagramAudit(store);
    CheckLoafQuicDatagramAuditInvariants(lq_rep);
    Require(lq_rep.loaf_timing_coarsened == lq_base.loaf_timing_coarsened,
            "repeated LoafQuicDatagramAudit loaf_timing_coarsened must be deterministic");
    Require(lq_rep.quic_datagram_mtu_clamped ==
                lq_base.quic_datagram_mtu_clamped,
            "repeated LoafQuicDatagramAudit quic_datagram_mtu_clamped must be deterministic");
    Require(lq_rep.tls_sigalgs_order_anchored ==
                lq_base.tls_sigalgs_order_anchored,
            "repeated LoafQuicDatagramAudit tls_sigalgs_order_anchored must be deterministic");
    Require(lq_rep.sampler_anisotropy_anchored ==
                lq_base.sampler_anisotropy_anchored,
            "repeated LoafQuicDatagramAudit sampler_anisotropy_anchored must be deterministic");
    Require(lq_rep.total_profiles == lq_base.total_profiles,
            "repeated LoafQuicDatagramAudit total_profiles must be deterministic");
    Require(lq_rep.audited_profiles == lq_base.audited_profiles,
            "repeated LoafQuicDatagramAudit audited_profiles must be deterministic");
    Require(std::fabs(lq_rep.audit_pct - lq_base.audit_pct) < 1e-9,
            "repeated LoafQuicDatagramAudit audit_pct must be deterministic");
    Require(prismd::LoafQuicDatagramAuditToJson(lq_rep) == lq_json_base,
            "repeated LoafQuicDatagramAuditToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestTlsKeyshareWeblocksGuardEmptyStore();
  TestTlsKeyshareWeblocksGuardPopulatedAndCoverageMath();
  TestTlsKeyshareWeblocksGuardToJsonCustomAndNonFinite();

  TestResizeObserverTextAuditEmptyStore();
  TestResizeObserverTextAuditPopulatedAndCoverageMath();
  TestResizeObserverTextAuditToJsonCustomAndNonFinite();

  TestPrivacySandboxFpiGuardEmptyStore();
  TestPrivacySandboxFpiGuardPopulatedAndCoverageMath();
  TestPrivacySandboxFpiGuardToJsonCustomAndNonFinite();

  TestLoafQuicDatagramAuditEmptyStore();
  TestLoafQuicDatagramAuditPopulatedAndCoverageMath();
  TestLoafQuicDatagramAuditToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_wave20_21_privacy_guards","status":"PASS"})"
      << "\n";
  return 0;
}
