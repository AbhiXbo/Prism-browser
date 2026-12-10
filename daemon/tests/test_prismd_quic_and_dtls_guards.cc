// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile QUIC Initial Padding & HTTP/3 GREASE
// Coherence, Wasm Memory Pages & Bundled Font Visibility Guard, QUIC Spin Bit &
// HTTP/2 SETTINGS Order Guard, and DTLS Ephemeral & Wasm Relaxed SIMD Audit
// Inspectors

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "dtls_relaxed_simd_audit.h"
#include "profile_store.h"
#include "quic_grease_coherence.h"
#include "quic_spinbit_settings_guard.h"
#include "wasm_font_visibility_guard.h"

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
           ("prismd_quic_dtls_guards_test_" + suffix + "_" +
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

void CheckQuicGreaseCoherenceInvariants(
    const prismd::QuicGreaseCoherence& report) {
  Require(report.quic_initial_padded,
          "invariant: quic_initial_padded must be true");
  Require(report.http3_grease_anchored,
          "invariant: http3_grease_anchored must be true");
  Require(report.fetch_keepalive_fpi_partitioned,
          "invariant: fetch_keepalive_fpi_partitioned must be true");
  Require(report.coherent_profiles <= report.total_profiles,
          "invariant: coherent_profiles must not exceed total_profiles");
  Require(std::isfinite(report.coherence_pct),
          "invariant: coherence_pct must be finite");
  Require(report.coherence_pct >= 0.0 && report.coherence_pct <= 100.0,
          "invariant: coherence_pct must be in [0.0, 100.0]");
}

void CheckWasmFontVisibilityGuardInvariants(
    const prismd::WasmFontVisibilityGuard& report) {
  Require(report.wasm_memory_pages_clamped,
          "invariant: wasm_memory_pages_clamped must be true");
  Require(report.bundled_font_visibility_enforced,
          "invariant: bundled_font_visibility_enforced must be true");
  Require(report.storage_texture_format_anchored,
          "invariant: storage_texture_format_anchored must be true");
  Require(report.scrollend_timing_coarsened,
          "invariant: scrollend_timing_coarsened must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckQuicSpinbitSettingsGuardInvariants(
    const prismd::QuicSpinbitSettingsGuard& report) {
  Require(report.quic_spin_bit_zeroed,
          "invariant: quic_spin_bit_zeroed must be true");
  Require(report.http2_settings_order_valid,
          "invariant: http2_settings_order_valid must be true");
  Require(report.early_hints_fpi_partitioned,
          "invariant: early_hints_fpi_partitioned must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckDtlsRelaxedSimdAuditInvariants(
    const prismd::DtlsRelaxedSimdAudit& report) {
  Require(report.dtls_ephemeral_per_fpi,
          "invariant: dtls_ephemeral_per_fpi must be true");
  Require(report.wasm_relaxed_simd_gated,
          "invariant: wasm_relaxed_simd_gated must be true");
  Require(report.intersection_timing_coarsened,
          "invariant: intersection_timing_coarsened must be true");
  Require(report.speculation_rules_fpi_gated,
          "invariant: speculation_rules_fpi_gated must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void TestQuicGreaseCoherenceEmptyStore() {
  const prismd::QuicGreaseCoherence defaults{};
  CheckQuicGreaseCoherenceInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default QuicGreaseCoherence total_profiles should be 0");
  Require(defaults.coherent_profiles == 0,
          "default QuicGreaseCoherence coherent_profiles should be 0");
  Require(std::fabs(defaults.coherence_pct - 100.0) < 1e-9,
          "default QuicGreaseCoherence coherence_pct should be 100.0");

  ScopedTempDir temp_dir("quic_grease_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::QuicGreaseCoherence report =
      prismd::BuildQuicGreaseCoherence(store);
  CheckQuicGreaseCoherenceInvariants(report);

  Require(report.total_profiles == 0,
          "empty store QuicGreaseCoherence total_profiles should be 0");
  Require(report.coherent_profiles == 0,
          "empty store QuicGreaseCoherence coherent_profiles should be 0");
  Require(std::fabs(report.coherence_pct - 100.0) < 1e-9,
          "empty store QuicGreaseCoherence coherence_pct should be 100.0");

  const std::string expected_json =
      R"({"quic_initial_padded":true,"http3_grease_anchored":true,"fetch_keepalive_fpi_partitioned":true,"total_profiles":0,"coherent_profiles":0,"coherence_pct":100.00})";
  Require(prismd::QuicGreaseCoherenceToJson(report) == expected_json,
          "empty QuicGreaseCoherenceToJson should match canonical JSON");
}

void TestQuicGreaseCoherenceSingleProfile() {
  ScopedTempDir temp_dir("quic_grease_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "QuicGreaseSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::QuicGreaseCoherence report =
      prismd::BuildQuicGreaseCoherence(store);
  CheckQuicGreaseCoherenceInvariants(report);

  Require(report.total_profiles == 1,
          "single profile QuicGreaseCoherence total_profiles should be 1");
  Require(report.coherent_profiles == 1,
          "single profile QuicGreaseCoherence coherent_profiles should be 1");
  Require(std::fabs(report.coherence_pct - 100.0) < 1e-9,
          "single profile QuicGreaseCoherence coherence_pct should be 100.0");

  const std::string expected_json =
      R"({"quic_initial_padded":true,"http3_grease_anchored":true,"fetch_keepalive_fpi_partitioned":true,"total_profiles":1,"coherent_profiles":1,"coherence_pct":100.00})";
  Require(prismd::QuicGreaseCoherenceToJson(report) == expected_json,
          "single-profile QuicGreaseCoherenceToJson should match canonical JSON");
}

void TestQuicGreaseCoherenceMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("quic_grease_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "QuicGreaseAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "QuicGreaseBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "QuicGreaseGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::QuicGreaseCoherence populated =
      prismd::BuildQuicGreaseCoherence(store);
  CheckQuicGreaseCoherenceInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile QuicGreaseCoherence total_profiles should be 3");
  Require(populated.coherent_profiles == 3,
          "multi-profile QuicGreaseCoherence coherent_profiles should be 3");
  Require(std::fabs(populated.coherence_pct - 100.0) < 1e-9,
          "multi-profile QuicGreaseCoherence coherence_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"quic_initial_padded":true,"http3_grease_anchored":true,"fetch_keepalive_fpi_partitioned":true,"total_profiles":3,"coherent_profiles":3,"coherence_pct":100.00})";
  Require(prismd::QuicGreaseCoherenceToJson(populated) ==
              expected_populated_json,
          "multi-profile QuicGreaseCoherenceToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::QuicGreaseCoherence after_delete =
      prismd::BuildQuicGreaseCoherence(store);
  CheckQuicGreaseCoherenceInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete QuicGreaseCoherence total_profiles should be 2");
  Require(after_delete.coherent_profiles == 2,
          "after delete QuicGreaseCoherence coherent_profiles should be 2");
  Require(std::fabs(after_delete.coherence_pct - 100.0) < 1e-9,
          "after delete QuicGreaseCoherence coherence_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"quic_initial_padded":true,"http3_grease_anchored":true,"fetch_keepalive_fpi_partitioned":true,"total_profiles":2,"coherent_profiles":2,"coherence_pct":100.00})";
  Require(prismd::QuicGreaseCoherenceToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete QuicGreaseCoherenceToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-q0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-q0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-q0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-q0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::QuicGreaseCoherence partial =
      prismd::BuildQuicGreaseCoherence(partial_store);
  CheckQuicGreaseCoherenceInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL QuicGreaseCoherence total_profiles should count active profiles");
  Require(partial.coherent_profiles == 2,
          "partial WAL QuicGreaseCoherence coherent_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.coherence_pct - 66.67) < 1e-9,
          "partial WAL QuicGreaseCoherence coherence_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"quic_initial_padded":true,"http3_grease_anchored":true,"fetch_keepalive_fpi_partitioned":true,"total_profiles":3,"coherent_profiles":2,"coherence_pct":66.67})";
  Require(prismd::QuicGreaseCoherenceToJson(partial) == expected_partial_json,
          "partial QuicGreaseCoherenceToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-qz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-qz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::QuicGreaseCoherence zero_cov =
      prismd::BuildQuicGreaseCoherence(zero_store);
  CheckQuicGreaseCoherenceInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL QuicGreaseCoherence total_profiles should be 2");
  Require(zero_cov.coherent_profiles == 0,
          "zero-coverage WAL QuicGreaseCoherence coherent_profiles should be 0");
  Require(std::fabs(zero_cov.coherence_pct - 0.0) < 1e-9,
          "zero-coverage WAL QuicGreaseCoherence coherence_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"quic_initial_padded":true,"http3_grease_anchored":true,"fetch_keepalive_fpi_partitioned":true,"total_profiles":2,"coherent_profiles":0,"coherence_pct":0.00})";
  Require(prismd::QuicGreaseCoherenceToJson(zero_cov) == expected_zero_json,
          "zero-coverage QuicGreaseCoherenceToJson should serialize 0.00");
}

void TestQuicGreaseCoherenceToJsonCustomAndNonFinite() {
  prismd::QuicGreaseCoherence mixed{};
  mixed.quic_initial_padded = false;
  mixed.http3_grease_anchored = true;
  mixed.fetch_keepalive_fpi_partitioned = false;
  mixed.total_profiles = 8;
  mixed.coherent_profiles = 6;
  mixed.coherence_pct = 75.5;

  const std::string expected_mixed =
      R"({"quic_initial_padded":false,"http3_grease_anchored":true,"fetch_keepalive_fpi_partitioned":false,"total_profiles":8,"coherent_profiles":6,"coherence_pct":75.50})";
  Require(prismd::QuicGreaseCoherenceToJson(mixed) == expected_mixed,
          "mixed QuicGreaseCoherenceToJson should serialize all keys accurately");

  prismd::QuicGreaseCoherence all_false{};
  all_false.quic_initial_padded = false;
  all_false.http3_grease_anchored = false;
  all_false.fetch_keepalive_fpi_partitioned = false;
  all_false.total_profiles = 5;
  all_false.coherent_profiles = 1;
  all_false.coherence_pct = 20.25;

  const std::string expected_all_false =
      R"({"quic_initial_padded":false,"http3_grease_anchored":false,"fetch_keepalive_fpi_partitioned":false,"total_profiles":5,"coherent_profiles":1,"coherence_pct":20.25})";
  Require(prismd::QuicGreaseCoherenceToJson(all_false) == expected_all_false,
          "all-false QuicGreaseCoherenceToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"quic_initial_padded":false,"http3_grease_anchored":false,"fetch_keepalive_fpi_partitioned":false,"total_profiles":5,"coherent_profiles":1,"coherence_pct":0.00})";

  all_false.coherence_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::QuicGreaseCoherenceToJson(all_false) == expected_clamped,
          "QuicGreaseCoherenceToJson must clamp NaN coherence_pct to 0.00");

  all_false.coherence_pct = std::numeric_limits<double>::infinity();
  Require(prismd::QuicGreaseCoherenceToJson(all_false) == expected_clamped,
          "QuicGreaseCoherenceToJson must clamp +inf coherence_pct to 0.00");

  all_false.coherence_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::QuicGreaseCoherenceToJson(all_false) == expected_clamped,
          "QuicGreaseCoherenceToJson must clamp -inf coherence_pct to 0.00");

  all_false.coherence_pct = -0.0;
  Require(prismd::QuicGreaseCoherenceToJson(all_false) == expected_clamped,
          "QuicGreaseCoherenceToJson must normalize -0.0 coherence_pct to 0.00");
}

void TestWasmFontVisibilityGuardEmptyStore() {
  const prismd::WasmFontVisibilityGuard defaults{};
  CheckWasmFontVisibilityGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default WasmFontVisibilityGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default WasmFontVisibilityGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default WasmFontVisibilityGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("wasm_font_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::WasmFontVisibilityGuard report =
      prismd::BuildWasmFontVisibilityGuard(store);
  CheckWasmFontVisibilityGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store WasmFontVisibilityGuard total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store WasmFontVisibilityGuard guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store WasmFontVisibilityGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"wasm_memory_pages_clamped":true,"bundled_font_visibility_enforced":true,"storage_texture_format_anchored":true,"scrollend_timing_coarsened":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(prismd::WasmFontVisibilityGuardToJson(report) == expected_json,
          "empty WasmFontVisibilityGuardToJson should match canonical JSON");
}

void TestWasmFontVisibilityGuardSingleProfile() {
  ScopedTempDir temp_dir("wasm_font_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WasmFontSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::WasmFontVisibilityGuard report =
      prismd::BuildWasmFontVisibilityGuard(store);
  CheckWasmFontVisibilityGuardInvariants(report);

  Require(report.total_profiles == 1,
          "single profile WasmFontVisibilityGuard total_profiles should be 1");
  Require(report.guarded_profiles == 1,
          "single profile WasmFontVisibilityGuard guarded_profiles should be 1");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "single profile WasmFontVisibilityGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"wasm_memory_pages_clamped":true,"bundled_font_visibility_enforced":true,"storage_texture_format_anchored":true,"scrollend_timing_coarsened":true,"total_profiles":1,"guarded_profiles":1,"guard_pct":100.00})";
  Require(prismd::WasmFontVisibilityGuardToJson(report) == expected_json,
          "single-profile WasmFontVisibilityGuardToJson should match canonical JSON");
}

void TestWasmFontVisibilityGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("wasm_font_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WasmFontAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "WasmFontBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "WasmFontGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::WasmFontVisibilityGuard populated =
      prismd::BuildWasmFontVisibilityGuard(store);
  CheckWasmFontVisibilityGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile WasmFontVisibilityGuard total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "multi-profile WasmFontVisibilityGuard guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "multi-profile WasmFontVisibilityGuard guard_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"wasm_memory_pages_clamped":true,"bundled_font_visibility_enforced":true,"storage_texture_format_anchored":true,"scrollend_timing_coarsened":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(prismd::WasmFontVisibilityGuardToJson(populated) ==
              expected_populated_json,
          "multi-profile WasmFontVisibilityGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WasmFontVisibilityGuard after_delete =
      prismd::BuildWasmFontVisibilityGuard(store);
  CheckWasmFontVisibilityGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete WasmFontVisibilityGuard total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete WasmFontVisibilityGuard guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete WasmFontVisibilityGuard guard_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"wasm_memory_pages_clamped":true,"bundled_font_visibility_enforced":true,"storage_texture_format_anchored":true,"scrollend_timing_coarsened":true,"total_profiles":2,"guarded_profiles":2,"guard_pct":100.00})";
  Require(prismd::WasmFontVisibilityGuardToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete WasmFontVisibilityGuardToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-w0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-w0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-w0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-w0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::WasmFontVisibilityGuard partial =
      prismd::BuildWasmFontVisibilityGuard(partial_store);
  CheckWasmFontVisibilityGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL WasmFontVisibilityGuard total_profiles should count active profiles");
  Require(partial.guarded_profiles == 2,
          "partial WAL WasmFontVisibilityGuard guarded_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL WasmFontVisibilityGuard guard_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"wasm_memory_pages_clamped":true,"bundled_font_visibility_enforced":true,"storage_texture_format_anchored":true,"scrollend_timing_coarsened":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(prismd::WasmFontVisibilityGuardToJson(partial) ==
              expected_partial_json,
          "partial WasmFontVisibilityGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-wz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-wz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::WasmFontVisibilityGuard zero_cov =
      prismd::BuildWasmFontVisibilityGuard(zero_store);
  CheckWasmFontVisibilityGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL WasmFontVisibilityGuard total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero-coverage WAL WasmFontVisibilityGuard guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero-coverage WAL WasmFontVisibilityGuard guard_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"wasm_memory_pages_clamped":true,"bundled_font_visibility_enforced":true,"storage_texture_format_anchored":true,"scrollend_timing_coarsened":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(prismd::WasmFontVisibilityGuardToJson(zero_cov) == expected_zero_json,
          "zero-coverage WasmFontVisibilityGuardToJson should serialize 0.00");
}

void TestWasmFontVisibilityGuardToJsonCustomAndNonFinite() {
  prismd::WasmFontVisibilityGuard mixed{};
  mixed.wasm_memory_pages_clamped = false;
  mixed.bundled_font_visibility_enforced = true;
  mixed.storage_texture_format_anchored = false;
  mixed.scrollend_timing_coarsened = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string expected_mixed =
      R"({"wasm_memory_pages_clamped":false,"bundled_font_visibility_enforced":true,"storage_texture_format_anchored":false,"scrollend_timing_coarsened":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(prismd::WasmFontVisibilityGuardToJson(mixed) == expected_mixed,
          "mixed WasmFontVisibilityGuardToJson should serialize all keys accurately");

  prismd::WasmFontVisibilityGuard all_false{};
  all_false.wasm_memory_pages_clamped = false;
  all_false.bundled_font_visibility_enforced = false;
  all_false.storage_texture_format_anchored = false;
  all_false.scrollend_timing_coarsened = false;
  all_false.total_profiles = 4;
  all_false.guarded_profiles = 1;
  all_false.guard_pct = 25.25;

  const std::string expected_all_false =
      R"({"wasm_memory_pages_clamped":false,"bundled_font_visibility_enforced":false,"storage_texture_format_anchored":false,"scrollend_timing_coarsened":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":25.25})";
  Require(prismd::WasmFontVisibilityGuardToJson(all_false) ==
              expected_all_false,
          "all-false WasmFontVisibilityGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"wasm_memory_pages_clamped":false,"bundled_font_visibility_enforced":false,"storage_texture_format_anchored":false,"scrollend_timing_coarsened":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":0.00})";

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::WasmFontVisibilityGuardToJson(all_false) == expected_clamped,
          "WasmFontVisibilityGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::WasmFontVisibilityGuardToJson(all_false) == expected_clamped,
          "WasmFontVisibilityGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::WasmFontVisibilityGuardToJson(all_false) == expected_clamped,
          "WasmFontVisibilityGuardToJson must clamp -inf guard_pct to 0.00");
}

void TestQuicSpinbitSettingsGuardEmptyStore() {
  const prismd::QuicSpinbitSettingsGuard defaults{};
  CheckQuicSpinbitSettingsGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default QuicSpinbitSettingsGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default QuicSpinbitSettingsGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default QuicSpinbitSettingsGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("quic_spinbit_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::QuicSpinbitSettingsGuard report =
      prismd::BuildQuicSpinbitSettingsGuard(store);
  CheckQuicSpinbitSettingsGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store QuicSpinbitSettingsGuard total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store QuicSpinbitSettingsGuard guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store QuicSpinbitSettingsGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"quic_spin_bit_zeroed":true,"http2_settings_order_valid":true,"early_hints_fpi_partitioned":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(report) == expected_json,
          "empty QuicSpinbitSettingsGuardToJson should match canonical JSON");
}

void TestQuicSpinbitSettingsGuardSingleProfile() {
  ScopedTempDir temp_dir("quic_spinbit_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "QuicSpinbitSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::QuicSpinbitSettingsGuard report =
      prismd::BuildQuicSpinbitSettingsGuard(store);
  CheckQuicSpinbitSettingsGuardInvariants(report);

  Require(report.total_profiles == 1,
          "single profile QuicSpinbitSettingsGuard total_profiles should be 1");
  Require(report.guarded_profiles == 1,
          "single profile QuicSpinbitSettingsGuard guarded_profiles should be 1");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "single profile QuicSpinbitSettingsGuard guard_pct should be 100.0");

  const std::string expected_json =
      R"({"quic_spin_bit_zeroed":true,"http2_settings_order_valid":true,"early_hints_fpi_partitioned":true,"total_profiles":1,"guarded_profiles":1,"guard_pct":100.00})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(report) == expected_json,
          "single-profile QuicSpinbitSettingsGuardToJson should match canonical JSON");
}

void TestQuicSpinbitSettingsGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("quic_spinbit_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "QuicSpinbitAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "QuicSpinbitBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "QuicSpinbitGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::QuicSpinbitSettingsGuard populated =
      prismd::BuildQuicSpinbitSettingsGuard(store);
  CheckQuicSpinbitSettingsGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile QuicSpinbitSettingsGuard total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "multi-profile QuicSpinbitSettingsGuard guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "multi-profile QuicSpinbitSettingsGuard guard_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"quic_spin_bit_zeroed":true,"http2_settings_order_valid":true,"early_hints_fpi_partitioned":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(populated) ==
              expected_populated_json,
          "multi-profile QuicSpinbitSettingsGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::QuicSpinbitSettingsGuard after_delete =
      prismd::BuildQuicSpinbitSettingsGuard(store);
  CheckQuicSpinbitSettingsGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete QuicSpinbitSettingsGuard total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete QuicSpinbitSettingsGuard guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete QuicSpinbitSettingsGuard guard_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"quic_spin_bit_zeroed":true,"http2_settings_order_valid":true,"early_hints_fpi_partitioned":true,"total_profiles":2,"guarded_profiles":2,"guard_pct":100.00})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete QuicSpinbitSettingsGuardToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-b0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-b0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-b0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-b0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::QuicSpinbitSettingsGuard partial =
      prismd::BuildQuicSpinbitSettingsGuard(partial_store);
  CheckQuicSpinbitSettingsGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL QuicSpinbitSettingsGuard total_profiles should count active profiles");
  Require(partial.guarded_profiles == 2,
          "partial WAL QuicSpinbitSettingsGuard guarded_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL QuicSpinbitSettingsGuard guard_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"quic_spin_bit_zeroed":true,"http2_settings_order_valid":true,"early_hints_fpi_partitioned":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(partial) ==
              expected_partial_json,
          "partial QuicSpinbitSettingsGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-bz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-bz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::QuicSpinbitSettingsGuard zero_cov =
      prismd::BuildQuicSpinbitSettingsGuard(zero_store);
  CheckQuicSpinbitSettingsGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL QuicSpinbitSettingsGuard total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero-coverage WAL QuicSpinbitSettingsGuard guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero-coverage WAL QuicSpinbitSettingsGuard guard_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"quic_spin_bit_zeroed":true,"http2_settings_order_valid":true,"early_hints_fpi_partitioned":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(zero_cov) ==
              expected_zero_json,
          "zero-coverage QuicSpinbitSettingsGuardToJson should serialize 0.00");
}

void TestQuicSpinbitSettingsGuardToJsonCustomAndNonFinite() {
  prismd::QuicSpinbitSettingsGuard mixed{};
  mixed.quic_spin_bit_zeroed = false;
  mixed.http2_settings_order_valid = true;
  mixed.early_hints_fpi_partitioned = false;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string expected_mixed =
      R"({"quic_spin_bit_zeroed":false,"http2_settings_order_valid":true,"early_hints_fpi_partitioned":false,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(mixed) == expected_mixed,
          "mixed QuicSpinbitSettingsGuardToJson should serialize all keys accurately");

  prismd::QuicSpinbitSettingsGuard all_false{};
  all_false.quic_spin_bit_zeroed = false;
  all_false.http2_settings_order_valid = false;
  all_false.early_hints_fpi_partitioned = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;
  all_false.guard_pct = 20.25;

  const std::string expected_all_false =
      R"({"quic_spin_bit_zeroed":false,"http2_settings_order_valid":false,"early_hints_fpi_partitioned":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":20.25})";
  Require(prismd::QuicSpinbitSettingsGuardToJson(all_false) ==
              expected_all_false,
          "all-false QuicSpinbitSettingsGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"quic_spin_bit_zeroed":false,"http2_settings_order_valid":false,"early_hints_fpi_partitioned":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::QuicSpinbitSettingsGuardToJson(all_false) == expected_clamped,
          "QuicSpinbitSettingsGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::QuicSpinbitSettingsGuardToJson(all_false) == expected_clamped,
          "QuicSpinbitSettingsGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::QuicSpinbitSettingsGuardToJson(all_false) == expected_clamped,
          "QuicSpinbitSettingsGuardToJson must clamp -inf guard_pct to 0.00");

  all_false.guard_pct = -0.0;
  Require(prismd::QuicSpinbitSettingsGuardToJson(all_false) == expected_clamped,
          "QuicSpinbitSettingsGuardToJson must normalize -0.0 guard_pct to 0.00");
}

void TestDtlsRelaxedSimdAuditEmptyStore() {
  const prismd::DtlsRelaxedSimdAudit defaults{};
  CheckDtlsRelaxedSimdAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default DtlsRelaxedSimdAudit total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default DtlsRelaxedSimdAudit audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default DtlsRelaxedSimdAudit audit_pct should be 100.0");

  ScopedTempDir temp_dir("dtls_simd_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::DtlsRelaxedSimdAudit report =
      prismd::BuildDtlsRelaxedSimdAudit(store);
  CheckDtlsRelaxedSimdAuditInvariants(report);

  Require(report.total_profiles == 0,
          "empty store DtlsRelaxedSimdAudit total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store DtlsRelaxedSimdAudit audited_profiles should be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store DtlsRelaxedSimdAudit audit_pct should be 100.0");

  const std::string expected_json =
      R"({"dtls_ephemeral_per_fpi":true,"wasm_relaxed_simd_gated":true,"intersection_timing_coarsened":true,"speculation_rules_fpi_gated":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(report) == expected_json,
          "empty DtlsRelaxedSimdAuditToJson should match canonical JSON");
}

void TestDtlsRelaxedSimdAuditSingleProfile() {
  ScopedTempDir temp_dir("dtls_simd_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DtlsSimdSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::DtlsRelaxedSimdAudit report =
      prismd::BuildDtlsRelaxedSimdAudit(store);
  CheckDtlsRelaxedSimdAuditInvariants(report);

  Require(report.total_profiles == 1,
          "single profile DtlsRelaxedSimdAudit total_profiles should be 1");
  Require(report.audited_profiles == 1,
          "single profile DtlsRelaxedSimdAudit audited_profiles should be 1");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "single profile DtlsRelaxedSimdAudit audit_pct should be 100.0");

  const std::string expected_json =
      R"({"dtls_ephemeral_per_fpi":true,"wasm_relaxed_simd_gated":true,"intersection_timing_coarsened":true,"speculation_rules_fpi_gated":true,"total_profiles":1,"audited_profiles":1,"audit_pct":100.00})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(report) == expected_json,
          "single-profile DtlsRelaxedSimdAuditToJson should match canonical JSON");
}

void TestDtlsRelaxedSimdAuditMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("dtls_simd_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DtlsSimdAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DtlsSimdBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DtlsSimdGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::DtlsRelaxedSimdAudit populated =
      prismd::BuildDtlsRelaxedSimdAudit(store);
  CheckDtlsRelaxedSimdAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile DtlsRelaxedSimdAudit total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "multi-profile DtlsRelaxedSimdAudit audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "multi-profile DtlsRelaxedSimdAudit audit_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"dtls_ephemeral_per_fpi":true,"wasm_relaxed_simd_gated":true,"intersection_timing_coarsened":true,"speculation_rules_fpi_gated":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(populated) ==
              expected_populated_json,
          "multi-profile DtlsRelaxedSimdAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::DtlsRelaxedSimdAudit after_delete =
      prismd::BuildDtlsRelaxedSimdAudit(store);
  CheckDtlsRelaxedSimdAuditInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete DtlsRelaxedSimdAudit total_profiles should be 2");
  Require(after_delete.audited_profiles == 2,
          "after delete DtlsRelaxedSimdAudit audited_profiles should be 2");
  Require(std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
          "after delete DtlsRelaxedSimdAudit audit_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"dtls_ephemeral_per_fpi":true,"wasm_relaxed_simd_gated":true,"intersection_timing_coarsened":true,"speculation_rules_fpi_gated":true,"total_profiles":2,"audited_profiles":2,"audit_pct":100.00})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete DtlsRelaxedSimdAuditToJson should match canonical JSON");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-d0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-d0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-d0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-d0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::DtlsRelaxedSimdAudit partial =
      prismd::BuildDtlsRelaxedSimdAudit(partial_store);
  CheckDtlsRelaxedSimdAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL DtlsRelaxedSimdAudit total_profiles should count active profiles");
  Require(partial.audited_profiles == 2,
          "partial WAL DtlsRelaxedSimdAudit audited_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.audit_pct - 66.67) < 1e-9,
          "partial WAL DtlsRelaxedSimdAudit audit_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"dtls_ephemeral_per_fpi":true,"wasm_relaxed_simd_gated":true,"intersection_timing_coarsened":true,"speculation_rules_fpi_gated":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(partial) == expected_partial_json,
          "partial DtlsRelaxedSimdAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-dz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-dz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::DtlsRelaxedSimdAudit zero_cov =
      prismd::BuildDtlsRelaxedSimdAudit(zero_store);
  CheckDtlsRelaxedSimdAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL DtlsRelaxedSimdAudit total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero-coverage WAL DtlsRelaxedSimdAudit audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero-coverage WAL DtlsRelaxedSimdAudit audit_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"dtls_ephemeral_per_fpi":true,"wasm_relaxed_simd_gated":true,"intersection_timing_coarsened":true,"speculation_rules_fpi_gated":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(zero_cov) == expected_zero_json,
          "zero-coverage DtlsRelaxedSimdAuditToJson should serialize 0.00");
}

void TestDtlsRelaxedSimdAuditToJsonCustomAndNonFinite() {
  prismd::DtlsRelaxedSimdAudit mixed{};
  mixed.dtls_ephemeral_per_fpi = false;
  mixed.wasm_relaxed_simd_gated = true;
  mixed.intersection_timing_coarsened = false;
  mixed.speculation_rules_fpi_gated = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string expected_mixed =
      R"({"dtls_ephemeral_per_fpi":false,"wasm_relaxed_simd_gated":true,"intersection_timing_coarsened":false,"speculation_rules_fpi_gated":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(mixed) == expected_mixed,
          "mixed DtlsRelaxedSimdAuditToJson should serialize all keys accurately");

  prismd::DtlsRelaxedSimdAudit all_false{};
  all_false.dtls_ephemeral_per_fpi = false;
  all_false.wasm_relaxed_simd_gated = false;
  all_false.intersection_timing_coarsened = false;
  all_false.speculation_rules_fpi_gated = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;
  all_false.audit_pct = 25.25;

  const std::string expected_all_false =
      R"({"dtls_ephemeral_per_fpi":false,"wasm_relaxed_simd_gated":false,"intersection_timing_coarsened":false,"speculation_rules_fpi_gated":false,"total_profiles":4,"audited_profiles":1,"audit_pct":25.25})";
  Require(prismd::DtlsRelaxedSimdAuditToJson(all_false) == expected_all_false,
          "all-false DtlsRelaxedSimdAuditToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"dtls_ephemeral_per_fpi":false,"wasm_relaxed_simd_gated":false,"intersection_timing_coarsened":false,"speculation_rules_fpi_gated":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::DtlsRelaxedSimdAuditToJson(all_false) == expected_clamped,
          "DtlsRelaxedSimdAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(prismd::DtlsRelaxedSimdAuditToJson(all_false) == expected_clamped,
          "DtlsRelaxedSimdAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::DtlsRelaxedSimdAuditToJson(all_false) == expected_clamped,
          "DtlsRelaxedSimdAuditToJson must clamp -inf audit_pct to 0.00");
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

  const prismd::QuicGreaseCoherence grease_baseline =
      prismd::BuildQuicGreaseCoherence(store);
  const std::string grease_json_baseline =
      prismd::QuicGreaseCoherenceToJson(grease_baseline);
  CheckQuicGreaseCoherenceInvariants(grease_baseline);

  const prismd::WasmFontVisibilityGuard wasm_baseline =
      prismd::BuildWasmFontVisibilityGuard(store);
  const std::string wasm_json_baseline =
      prismd::WasmFontVisibilityGuardToJson(wasm_baseline);
  CheckWasmFontVisibilityGuardInvariants(wasm_baseline);

  const prismd::QuicSpinbitSettingsGuard spinbit_baseline =
      prismd::BuildQuicSpinbitSettingsGuard(store);
  const std::string spinbit_json_baseline =
      prismd::QuicSpinbitSettingsGuardToJson(spinbit_baseline);
  CheckQuicSpinbitSettingsGuardInvariants(spinbit_baseline);

  const prismd::DtlsRelaxedSimdAudit dtls_baseline =
      prismd::BuildDtlsRelaxedSimdAudit(store);
  const std::string dtls_json_baseline =
      prismd::DtlsRelaxedSimdAuditToJson(dtls_baseline);
  CheckDtlsRelaxedSimdAuditInvariants(dtls_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::QuicGreaseCoherence grease_repeat =
        prismd::BuildQuicGreaseCoherence(store);
    CheckQuicGreaseCoherenceInvariants(grease_repeat);
    Require(grease_repeat.quic_initial_padded ==
                grease_baseline.quic_initial_padded,
            "repeated QuicGreaseCoherence quic_initial_padded must be deterministic");
    Require(grease_repeat.http3_grease_anchored ==
                grease_baseline.http3_grease_anchored,
            "repeated QuicGreaseCoherence http3_grease_anchored must be deterministic");
    Require(grease_repeat.fetch_keepalive_fpi_partitioned ==
                grease_baseline.fetch_keepalive_fpi_partitioned,
            "repeated QuicGreaseCoherence fetch_keepalive_fpi_partitioned must be deterministic");
    Require(grease_repeat.total_profiles == grease_baseline.total_profiles,
            "repeated QuicGreaseCoherence total_profiles must be deterministic");
    Require(grease_repeat.coherent_profiles ==
                grease_baseline.coherent_profiles,
            "repeated QuicGreaseCoherence coherent_profiles must be deterministic");
    Require(std::fabs(grease_repeat.coherence_pct -
                      grease_baseline.coherence_pct) < 1e-9,
            "repeated QuicGreaseCoherence coherence_pct must be deterministic");
    Require(prismd::QuicGreaseCoherenceToJson(grease_repeat) ==
                grease_json_baseline,
            "repeated QuicGreaseCoherenceToJson must be byte-for-byte deterministic");

    const prismd::WasmFontVisibilityGuard wasm_repeat =
        prismd::BuildWasmFontVisibilityGuard(store);
    CheckWasmFontVisibilityGuardInvariants(wasm_repeat);
    Require(wasm_repeat.wasm_memory_pages_clamped ==
                wasm_baseline.wasm_memory_pages_clamped,
            "repeated WasmFontVisibilityGuard wasm_memory_pages_clamped must be deterministic");
    Require(wasm_repeat.bundled_font_visibility_enforced ==
                wasm_baseline.bundled_font_visibility_enforced,
            "repeated WasmFontVisibilityGuard bundled_font_visibility_enforced must be deterministic");
    Require(wasm_repeat.storage_texture_format_anchored ==
                wasm_baseline.storage_texture_format_anchored,
            "repeated WasmFontVisibilityGuard storage_texture_format_anchored must be deterministic");
    Require(wasm_repeat.scrollend_timing_coarsened ==
                wasm_baseline.scrollend_timing_coarsened,
            "repeated WasmFontVisibilityGuard scrollend_timing_coarsened must be deterministic");
    Require(wasm_repeat.total_profiles == wasm_baseline.total_profiles,
            "repeated WasmFontVisibilityGuard total_profiles must be deterministic");
    Require(wasm_repeat.guarded_profiles == wasm_baseline.guarded_profiles,
            "repeated WasmFontVisibilityGuard guarded_profiles must be deterministic");
    Require(std::fabs(wasm_repeat.guard_pct - wasm_baseline.guard_pct) < 1e-9,
            "repeated WasmFontVisibilityGuard guard_pct must be deterministic");
    Require(prismd::WasmFontVisibilityGuardToJson(wasm_repeat) ==
                wasm_json_baseline,
            "repeated WasmFontVisibilityGuardToJson must be byte-for-byte deterministic");

    const prismd::QuicSpinbitSettingsGuard spinbit_repeat =
        prismd::BuildQuicSpinbitSettingsGuard(store);
    CheckQuicSpinbitSettingsGuardInvariants(spinbit_repeat);
    Require(spinbit_repeat.quic_spin_bit_zeroed ==
                spinbit_baseline.quic_spin_bit_zeroed,
            "repeated QuicSpinbitSettingsGuard quic_spin_bit_zeroed must be deterministic");
    Require(spinbit_repeat.http2_settings_order_valid ==
                spinbit_baseline.http2_settings_order_valid,
            "repeated QuicSpinbitSettingsGuard http2_settings_order_valid must be deterministic");
    Require(spinbit_repeat.early_hints_fpi_partitioned ==
                spinbit_baseline.early_hints_fpi_partitioned,
            "repeated QuicSpinbitSettingsGuard early_hints_fpi_partitioned must be deterministic");
    Require(spinbit_repeat.total_profiles == spinbit_baseline.total_profiles,
            "repeated QuicSpinbitSettingsGuard total_profiles must be deterministic");
    Require(spinbit_repeat.guarded_profiles ==
                spinbit_baseline.guarded_profiles,
            "repeated QuicSpinbitSettingsGuard guarded_profiles must be deterministic");
    Require(std::fabs(spinbit_repeat.guard_pct - spinbit_baseline.guard_pct) <
                1e-9,
            "repeated QuicSpinbitSettingsGuard guard_pct must be deterministic");
    Require(prismd::QuicSpinbitSettingsGuardToJson(spinbit_repeat) ==
                spinbit_json_baseline,
            "repeated QuicSpinbitSettingsGuardToJson must be byte-for-byte deterministic");

    const prismd::DtlsRelaxedSimdAudit dtls_repeat =
        prismd::BuildDtlsRelaxedSimdAudit(store);
    CheckDtlsRelaxedSimdAuditInvariants(dtls_repeat);
    Require(dtls_repeat.dtls_ephemeral_per_fpi ==
                dtls_baseline.dtls_ephemeral_per_fpi,
            "repeated DtlsRelaxedSimdAudit dtls_ephemeral_per_fpi must be deterministic");
    Require(dtls_repeat.wasm_relaxed_simd_gated ==
                dtls_baseline.wasm_relaxed_simd_gated,
            "repeated DtlsRelaxedSimdAudit wasm_relaxed_simd_gated must be deterministic");
    Require(dtls_repeat.intersection_timing_coarsened ==
                dtls_baseline.intersection_timing_coarsened,
            "repeated DtlsRelaxedSimdAudit intersection_timing_coarsened must be deterministic");
    Require(dtls_repeat.speculation_rules_fpi_gated ==
                dtls_baseline.speculation_rules_fpi_gated,
            "repeated DtlsRelaxedSimdAudit speculation_rules_fpi_gated must be deterministic");
    Require(dtls_repeat.total_profiles == dtls_baseline.total_profiles,
            "repeated DtlsRelaxedSimdAudit total_profiles must be deterministic");
    Require(dtls_repeat.audited_profiles == dtls_baseline.audited_profiles,
            "repeated DtlsRelaxedSimdAudit audited_profiles must be deterministic");
    Require(std::fabs(dtls_repeat.audit_pct - dtls_baseline.audit_pct) < 1e-9,
            "repeated DtlsRelaxedSimdAudit audit_pct must be deterministic");
    Require(prismd::DtlsRelaxedSimdAuditToJson(dtls_repeat) ==
                dtls_json_baseline,
            "repeated DtlsRelaxedSimdAuditToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestQuicGreaseCoherenceEmptyStore();
  TestQuicGreaseCoherenceSingleProfile();
  TestQuicGreaseCoherenceMultiProfileDeletionAndCoverageMath();
  TestQuicGreaseCoherenceToJsonCustomAndNonFinite();

  TestWasmFontVisibilityGuardEmptyStore();
  TestWasmFontVisibilityGuardSingleProfile();
  TestWasmFontVisibilityGuardMultiProfileDeletionAndCoverageMath();
  TestWasmFontVisibilityGuardToJsonCustomAndNonFinite();

  TestQuicSpinbitSettingsGuardEmptyStore();
  TestQuicSpinbitSettingsGuardSingleProfile();
  TestQuicSpinbitSettingsGuardMultiProfileDeletionAndCoverageMath();
  TestQuicSpinbitSettingsGuardToJsonCustomAndNonFinite();

  TestDtlsRelaxedSimdAuditEmptyStore();
  TestDtlsRelaxedSimdAuditSingleProfile();
  TestDtlsRelaxedSimdAuditMultiProfileDeletionAndCoverageMath();
  TestDtlsRelaxedSimdAuditToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_quic_and_dtls_guards","status":"PASS"})"
      << "\n";
  return 0;
}
