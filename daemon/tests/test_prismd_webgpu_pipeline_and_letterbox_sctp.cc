// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile WebGPU Pipeline Isolation Inspector
// and Per-Profile Letterbox 200x100, Container Query, WCO, and SCTP Audit Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "letterbox_sctp_audit.h"
#include "profile_store.h"
#include "webgpu_pipeline_isolation.h"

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
           ("prismd_webgpu_letterbox_sctp_test_" + suffix + "_" +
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

void CheckWebgpuPipelineInvariants(
    const prismd::WebgpuPipelineIsolation& report) {
  Require(report.pipeline_cache_partitioned,
          "invariant: pipeline_cache_partitioned must be true");
  Require(report.wgsl_f32_deterministic,
          "invariant: wgsl_f32_deterministic must be true");
  Require(report.shader_warmup_isolated,
          "invariant: shader_warmup_isolated must be true");
  Require(report.isolated_profiles <= report.total_profiles,
          "invariant: isolated_profiles must not exceed total_profiles");
  Require(std::isfinite(report.isolation_pct),
          "invariant: isolation_pct must be finite");
  Require(report.isolation_pct >= 0.0 && report.isolation_pct <= 100.0,
          "invariant: isolation_pct must be in [0.0, 100.0]");
}

void CheckLetterboxSctpInvariants(const prismd::LetterboxSctpAudit& report) {
  Require(report.letterbox_200x100_enforced,
          "invariant: letterbox_200x100_enforced must be true");
  Require(report.container_query_clamped,
          "invariant: container_query_clamped must be true");
  Require(report.wco_geometry_clamped,
          "invariant: wco_geometry_clamped must be true");
  Require(report.sctp_datachannel_guarded,
          "invariant: sctp_datachannel_guarded must be true");
  Require(report.compliant_profiles <= report.total_profiles,
          "invariant: compliant_profiles must not exceed total_profiles");
  Require(std::isfinite(report.compliance_pct),
          "invariant: compliance_pct must be finite");
  Require(report.compliance_pct >= 0.0 && report.compliance_pct <= 100.0,
          "invariant: compliance_pct must be in [0.0, 100.0]");
}

void TestWebgpuPipelineIsolationEmptyStore() {
  const prismd::WebgpuPipelineIsolation defaults{};
  CheckWebgpuPipelineInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default WebgpuPipelineIsolation total_profiles should be 0");
  Require(defaults.isolated_profiles == 0,
          "default WebgpuPipelineIsolation isolated_profiles should be 0");
  Require(std::fabs(defaults.isolation_pct - 100.0) < 1e-9,
          "default WebgpuPipelineIsolation isolation_pct should be 100.0");

  ScopedTempDir temp_dir("webgpu_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::WebgpuPipelineIsolation report =
      prismd::BuildWebgpuPipelineIsolation(store);
  CheckWebgpuPipelineInvariants(report);

  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.isolated_profiles == 0,
          "empty store isolated_profiles should be 0");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "empty store isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"pipeline_cache_partitioned":true,"wgsl_f32_deterministic":true,"shader_warmup_isolated":true,"total_profiles":0,"isolated_profiles":0,"isolation_pct":100.00})";
  Require(prismd::WebgpuPipelineIsolationToJson(report) == expected_json,
          "empty WebgpuPipelineIsolationToJson should match canonical JSON");
}

void TestWebgpuPipelineIsolationSingleProfile() {
  ScopedTempDir temp_dir("webgpu_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebgpuSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::WebgpuPipelineIsolation report =
      prismd::BuildWebgpuPipelineIsolation(store);
  CheckWebgpuPipelineInvariants(report);

  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.isolated_profiles == 1,
          "single profile isolated_profiles should be 1");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "single profile isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"pipeline_cache_partitioned":true,"wgsl_f32_deterministic":true,"shader_warmup_isolated":true,"total_profiles":1,"isolated_profiles":1,"isolation_pct":100.00})";
  Require(prismd::WebgpuPipelineIsolationToJson(report) == expected_json,
          "single-profile WebgpuPipelineIsolationToJson should match canonical JSON");
}

void TestWebgpuPipelineIsolationMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("webgpu_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebgpuAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "WebgpuBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "WebgpuGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::WebgpuPipelineIsolation populated =
      prismd::BuildWebgpuPipelineIsolation(store);
  CheckWebgpuPipelineInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.isolated_profiles == 3,
          "multi-profile isolated_profiles should be 3");
  Require(std::fabs(populated.isolation_pct - 100.0) < 1e-9,
          "multi-profile isolation_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"pipeline_cache_partitioned":true,"wgsl_f32_deterministic":true,"shader_warmup_isolated":true,"total_profiles":3,"isolated_profiles":3,"isolation_pct":100.00})";
  Require(prismd::WebgpuPipelineIsolationToJson(populated) ==
              expected_populated_json,
          "multi-profile WebgpuPipelineIsolationToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WebgpuPipelineIsolation after_delete =
      prismd::BuildWebgpuPipelineIsolation(store);
  CheckWebgpuPipelineInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.isolated_profiles == 2,
          "after delete isolated_profiles should be 2");
  Require(std::fabs(after_delete.isolation_pct - 100.0) < 1e-9,
          "after delete isolation_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"pipeline_cache_partitioned":true,"wgsl_f32_deterministic":true,"shader_warmup_isolated":true,"total_profiles":2,"isolated_profiles":2,"isolation_pct":100.00})";
  Require(prismd::WebgpuPipelineIsolationToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete WebgpuPipelineIsolationToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-w0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-w0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-w0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-w0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::WebgpuPipelineIsolation partial =
      prismd::BuildWebgpuPipelineIsolation(partial_store);
  CheckWebgpuPipelineInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.isolated_profiles == 2,
          "partial WAL isolated_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.isolation_pct - 66.67) < 1e-9,
          "partial WAL isolation_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"pipeline_cache_partitioned":true,"wgsl_f32_deterministic":true,"shader_warmup_isolated":true,"total_profiles":3,"isolated_profiles":2,"isolation_pct":66.67})";
  Require(prismd::WebgpuPipelineIsolationToJson(partial) ==
              expected_partial_json,
          "partial WebgpuPipelineIsolationToJson should serialize 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-wz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-wz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::WebgpuPipelineIsolation zero_cov =
      prismd::BuildWebgpuPipelineIsolation(zero_store);
  CheckWebgpuPipelineInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.isolated_profiles == 0,
          "zero-coverage WAL isolated_profiles should be 0");
  Require(std::fabs(zero_cov.isolation_pct - 0.0) < 1e-9,
          "zero-coverage WAL isolation_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"pipeline_cache_partitioned":true,"wgsl_f32_deterministic":true,"shader_warmup_isolated":true,"total_profiles":2,"isolated_profiles":0,"isolation_pct":0.00})";
  Require(prismd::WebgpuPipelineIsolationToJson(zero_cov) == expected_zero_json,
          "zero-coverage WebgpuPipelineIsolationToJson should serialize 0.00");
}

void TestWebgpuPipelineIsolationToJsonCustomAndNonFinite() {
  prismd::WebgpuPipelineIsolation mixed{};
  mixed.pipeline_cache_partitioned = false;
  mixed.wgsl_f32_deterministic = true;
  mixed.shader_warmup_isolated = false;
  mixed.total_profiles = 8;
  mixed.isolated_profiles = 6;
  mixed.isolation_pct = 75.5;

  const std::string expected_mixed =
      R"({"pipeline_cache_partitioned":false,"wgsl_f32_deterministic":true,"shader_warmup_isolated":false,"total_profiles":8,"isolated_profiles":6,"isolation_pct":75.50})";
  Require(prismd::WebgpuPipelineIsolationToJson(mixed) == expected_mixed,
          "mixed WebgpuPipelineIsolationToJson should serialize all keys accurately");

  prismd::WebgpuPipelineIsolation all_false{};
  all_false.pipeline_cache_partitioned = false;
  all_false.wgsl_f32_deterministic = false;
  all_false.shader_warmup_isolated = false;
  all_false.total_profiles = 5;
  all_false.isolated_profiles = 1;
  all_false.isolation_pct = 20.25;

  const std::string expected_all_false =
      R"({"pipeline_cache_partitioned":false,"wgsl_f32_deterministic":false,"shader_warmup_isolated":false,"total_profiles":5,"isolated_profiles":1,"isolation_pct":20.25})";
  Require(prismd::WebgpuPipelineIsolationToJson(all_false) ==
              expected_all_false,
          "all-false WebgpuPipelineIsolationToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"pipeline_cache_partitioned":false,"wgsl_f32_deterministic":false,"shader_warmup_isolated":false,"total_profiles":5,"isolated_profiles":1,"isolation_pct":0.00})";

  all_false.isolation_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::WebgpuPipelineIsolationToJson(all_false) == expected_clamped,
          "WebgpuPipelineIsolationToJson must clamp NaN isolation_pct to 0.00");

  all_false.isolation_pct = std::numeric_limits<double>::infinity();
  Require(prismd::WebgpuPipelineIsolationToJson(all_false) == expected_clamped,
          "WebgpuPipelineIsolationToJson must clamp +inf isolation_pct to 0.00");

  all_false.isolation_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::WebgpuPipelineIsolationToJson(all_false) == expected_clamped,
          "WebgpuPipelineIsolationToJson must clamp -inf isolation_pct to 0.00");

  all_false.isolation_pct = -0.0;
  Require(prismd::WebgpuPipelineIsolationToJson(all_false) == expected_clamped,
          "WebgpuPipelineIsolationToJson must normalize -0.0 isolation_pct to 0.00");
}

void TestLetterboxSctpAuditEmptyStore() {
  const prismd::LetterboxSctpAudit defaults{};
  CheckLetterboxSctpInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default LetterboxSctpAudit total_profiles should be 0");
  Require(defaults.compliant_profiles == 0,
          "default LetterboxSctpAudit compliant_profiles should be 0");
  Require(std::fabs(defaults.compliance_pct - 100.0) < 1e-9,
          "default LetterboxSctpAudit compliance_pct should be 100.0");

  ScopedTempDir temp_dir("letterbox_sctp_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::LetterboxSctpAudit report =
      prismd::BuildLetterboxSctpAudit(store);
  CheckLetterboxSctpInvariants(report);

  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.compliant_profiles == 0,
          "empty store compliant_profiles should be 0");
  Require(std::fabs(report.compliance_pct - 100.0) < 1e-9,
          "empty store compliance_pct should be 100.0");

  const std::string expected_json =
      R"({"letterbox_200x100_enforced":true,"container_query_clamped":true,"wco_geometry_clamped":true,"sctp_datachannel_guarded":true,"total_profiles":0,"compliant_profiles":0,"compliance_pct":100.00})";
  Require(prismd::LetterboxSctpAuditToJson(report) == expected_json,
          "empty LetterboxSctpAuditToJson should match canonical JSON");
}

void TestLetterboxSctpAuditSingleProfile() {
  ScopedTempDir temp_dir("letterbox_sctp_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "LetterboxSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::LetterboxSctpAudit report =
      prismd::BuildLetterboxSctpAudit(store);
  CheckLetterboxSctpInvariants(report);

  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.compliant_profiles == 1,
          "single profile compliant_profiles should be 1");
  Require(std::fabs(report.compliance_pct - 100.0) < 1e-9,
          "single profile compliance_pct should be 100.0");

  const std::string expected_json =
      R"({"letterbox_200x100_enforced":true,"container_query_clamped":true,"wco_geometry_clamped":true,"sctp_datachannel_guarded":true,"total_profiles":1,"compliant_profiles":1,"compliance_pct":100.00})";
  Require(prismd::LetterboxSctpAuditToJson(report) == expected_json,
          "single-profile LetterboxSctpAuditToJson should match canonical JSON");
}

void TestLetterboxSctpAuditMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("letterbox_sctp_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "LetterboxAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "LetterboxBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "LetterboxGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::LetterboxSctpAudit populated =
      prismd::BuildLetterboxSctpAudit(store);
  CheckLetterboxSctpInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.compliant_profiles == 3,
          "multi-profile compliant_profiles should be 3");
  Require(std::fabs(populated.compliance_pct - 100.0) < 1e-9,
          "multi-profile compliance_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"letterbox_200x100_enforced":true,"container_query_clamped":true,"wco_geometry_clamped":true,"sctp_datachannel_guarded":true,"total_profiles":3,"compliant_profiles":3,"compliance_pct":100.00})";
  Require(prismd::LetterboxSctpAuditToJson(populated) ==
              expected_populated_json,
          "multi-profile LetterboxSctpAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::LetterboxSctpAudit after_delete =
      prismd::BuildLetterboxSctpAudit(store);
  CheckLetterboxSctpInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.compliant_profiles == 2,
          "after delete compliant_profiles should be 2");
  Require(std::fabs(after_delete.compliance_pct - 100.0) < 1e-9,
          "after delete compliance_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"letterbox_200x100_enforced":true,"container_query_clamped":true,"wco_geometry_clamped":true,"sctp_datachannel_guarded":true,"total_profiles":2,"compliant_profiles":2,"compliance_pct":100.00})";
  Require(prismd::LetterboxSctpAuditToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete LetterboxSctpAuditToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-l0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-l0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-l0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-l0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::LetterboxSctpAudit partial =
      prismd::BuildLetterboxSctpAudit(partial_store);
  CheckLetterboxSctpInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.compliant_profiles == 2,
          "partial WAL compliant_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.compliance_pct - 66.67) < 1e-9,
          "partial WAL compliance_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"letterbox_200x100_enforced":true,"container_query_clamped":true,"wco_geometry_clamped":true,"sctp_datachannel_guarded":true,"total_profiles":3,"compliant_profiles":2,"compliance_pct":66.67})";
  Require(prismd::LetterboxSctpAuditToJson(partial) == expected_partial_json,
          "partial LetterboxSctpAuditToJson should serialize 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-lz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-lz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::LetterboxSctpAudit zero_cov =
      prismd::BuildLetterboxSctpAudit(zero_store);
  CheckLetterboxSctpInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.compliant_profiles == 0,
          "zero-coverage WAL compliant_profiles should be 0");
  Require(std::fabs(zero_cov.compliance_pct - 0.0) < 1e-9,
          "zero-coverage WAL compliance_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"letterbox_200x100_enforced":true,"container_query_clamped":true,"wco_geometry_clamped":true,"sctp_datachannel_guarded":true,"total_profiles":2,"compliant_profiles":0,"compliance_pct":0.00})";
  Require(prismd::LetterboxSctpAuditToJson(zero_cov) == expected_zero_json,
          "zero-coverage LetterboxSctpAuditToJson should serialize 0.00");
}

void TestLetterboxSctpAuditToJsonCustomAndNonFinite() {
  prismd::LetterboxSctpAudit mixed{};
  mixed.letterbox_200x100_enforced = false;
  mixed.container_query_clamped = true;
  mixed.wco_geometry_clamped = false;
  mixed.sctp_datachannel_guarded = true;
  mixed.total_profiles = 8;
  mixed.compliant_profiles = 6;
  mixed.compliance_pct = 75.5;

  const std::string expected_mixed =
      R"({"letterbox_200x100_enforced":false,"container_query_clamped":true,"wco_geometry_clamped":false,"sctp_datachannel_guarded":true,"total_profiles":8,"compliant_profiles":6,"compliance_pct":75.50})";
  Require(prismd::LetterboxSctpAuditToJson(mixed) == expected_mixed,
          "mixed LetterboxSctpAuditToJson should serialize all keys accurately");

  prismd::LetterboxSctpAudit all_false{};
  all_false.letterbox_200x100_enforced = false;
  all_false.container_query_clamped = false;
  all_false.wco_geometry_clamped = false;
  all_false.sctp_datachannel_guarded = false;
  all_false.total_profiles = 4;
  all_false.compliant_profiles = 1;
  all_false.compliance_pct = 25.25;

  const std::string expected_all_false =
      R"({"letterbox_200x100_enforced":false,"container_query_clamped":false,"wco_geometry_clamped":false,"sctp_datachannel_guarded":false,"total_profiles":4,"compliant_profiles":1,"compliance_pct":25.25})";
  Require(prismd::LetterboxSctpAuditToJson(all_false) == expected_all_false,
          "all-false LetterboxSctpAuditToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"letterbox_200x100_enforced":false,"container_query_clamped":false,"wco_geometry_clamped":false,"sctp_datachannel_guarded":false,"total_profiles":4,"compliant_profiles":1,"compliance_pct":0.00})";

  all_false.compliance_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::LetterboxSctpAuditToJson(all_false) == expected_clamped,
          "LetterboxSctpAuditToJson must clamp NaN compliance_pct to 0.00");

  all_false.compliance_pct = std::numeric_limits<double>::infinity();
  Require(prismd::LetterboxSctpAuditToJson(all_false) == expected_clamped,
          "LetterboxSctpAuditToJson must clamp +inf compliance_pct to 0.00");

  all_false.compliance_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::LetterboxSctpAuditToJson(all_false) == expected_clamped,
          "LetterboxSctpAuditToJson must clamp -inf compliance_pct to 0.00");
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

  const prismd::WebgpuPipelineIsolation webgpu_baseline =
      prismd::BuildWebgpuPipelineIsolation(store);
  const std::string webgpu_json_baseline =
      prismd::WebgpuPipelineIsolationToJson(webgpu_baseline);
  CheckWebgpuPipelineInvariants(webgpu_baseline);

  const prismd::LetterboxSctpAudit letterbox_baseline =
      prismd::BuildLetterboxSctpAudit(store);
  const std::string letterbox_json_baseline =
      prismd::LetterboxSctpAuditToJson(letterbox_baseline);
  CheckLetterboxSctpInvariants(letterbox_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::WebgpuPipelineIsolation webgpu_repeat =
        prismd::BuildWebgpuPipelineIsolation(store);
    CheckWebgpuPipelineInvariants(webgpu_repeat);
    Require(webgpu_repeat.pipeline_cache_partitioned ==
                webgpu_baseline.pipeline_cache_partitioned,
            "repeated WebgpuPipelineIsolation pipeline_cache_partitioned must be deterministic");
    Require(webgpu_repeat.wgsl_f32_deterministic ==
                webgpu_baseline.wgsl_f32_deterministic,
            "repeated WebgpuPipelineIsolation wgsl_f32_deterministic must be deterministic");
    Require(webgpu_repeat.shader_warmup_isolated ==
                webgpu_baseline.shader_warmup_isolated,
            "repeated WebgpuPipelineIsolation shader_warmup_isolated must be deterministic");
    Require(webgpu_repeat.total_profiles == webgpu_baseline.total_profiles,
            "repeated WebgpuPipelineIsolation total_profiles must be deterministic");
    Require(webgpu_repeat.isolated_profiles ==
                webgpu_baseline.isolated_profiles,
            "repeated WebgpuPipelineIsolation isolated_profiles must be deterministic");
    Require(std::fabs(webgpu_repeat.isolation_pct -
                      webgpu_baseline.isolation_pct) < 1e-9,
            "repeated WebgpuPipelineIsolation isolation_pct must be deterministic");
    Require(prismd::WebgpuPipelineIsolationToJson(webgpu_repeat) ==
                webgpu_json_baseline,
            "repeated WebgpuPipelineIsolationToJson must be byte-for-byte deterministic");

    const prismd::LetterboxSctpAudit letterbox_repeat =
        prismd::BuildLetterboxSctpAudit(store);
    CheckLetterboxSctpInvariants(letterbox_repeat);
    Require(letterbox_repeat.letterbox_200x100_enforced ==
                letterbox_baseline.letterbox_200x100_enforced,
            "repeated LetterboxSctpAudit letterbox_200x100_enforced must be deterministic");
    Require(letterbox_repeat.container_query_clamped ==
                letterbox_baseline.container_query_clamped,
            "repeated LetterboxSctpAudit container_query_clamped must be deterministic");
    Require(letterbox_repeat.wco_geometry_clamped ==
                letterbox_baseline.wco_geometry_clamped,
            "repeated LetterboxSctpAudit wco_geometry_clamped must be deterministic");
    Require(letterbox_repeat.sctp_datachannel_guarded ==
                letterbox_baseline.sctp_datachannel_guarded,
            "repeated LetterboxSctpAudit sctp_datachannel_guarded must be deterministic");
    Require(letterbox_repeat.total_profiles ==
                letterbox_baseline.total_profiles,
            "repeated LetterboxSctpAudit total_profiles must be deterministic");
    Require(letterbox_repeat.compliant_profiles ==
                letterbox_baseline.compliant_profiles,
            "repeated LetterboxSctpAudit compliant_profiles must be deterministic");
    Require(std::fabs(letterbox_repeat.compliance_pct -
                      letterbox_baseline.compliance_pct) < 1e-9,
            "repeated LetterboxSctpAudit compliance_pct must be deterministic");
    Require(prismd::LetterboxSctpAuditToJson(letterbox_repeat) ==
                letterbox_json_baseline,
            "repeated LetterboxSctpAuditToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestWebgpuPipelineIsolationEmptyStore();
  TestWebgpuPipelineIsolationSingleProfile();
  TestWebgpuPipelineIsolationMultiProfileDeletionAndCoverageMath();
  TestWebgpuPipelineIsolationToJsonCustomAndNonFinite();

  TestLetterboxSctpAuditEmptyStore();
  TestLetterboxSctpAuditSingleProfile();
  TestLetterboxSctpAuditMultiProfileDeletionAndCoverageMath();
  TestLetterboxSctpAuditToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_webgpu_pipeline_and_letterbox_sctp","status":"PASS"})"
      << "\n";
  return 0;
}
