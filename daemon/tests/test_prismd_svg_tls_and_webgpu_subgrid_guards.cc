// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile SVG Path, TLS Record & QUIC CID Guard
// and WebGPU Workgroup, CSS Subgrid Blur, FPI Storage Interest & WebRTC ICE RTT
// Audit Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "profile_store.h"
#include "svg_tls_record_guard.h"
#include "webgpu_subgrid_fpi_audit.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

void RequireNoRawControlChars(const std::string& json, const char* context) {
  for (const unsigned char ch : json) {
    Require(ch >= 0x20U && ch != 0x7FU, context);
  }
}

void RequireJsonKeyPresent(const std::string& json,
                           const std::string& key,
                           const char* context) {
  const std::string token = "\"" + key + "\":";
  Require(json.find(token) != std::string::npos, context);
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_svg_tls_webgpu_subgrid_test_" + suffix + "_" +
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

void CheckSvgTlsRecordGuardInvariants(
    const prismd::SvgTlsRecordGuardReport& report) {
  Require(report.svg_path_quantized,
          "invariant: svg_path_quantized must be true");
  Require(report.tls_record_size_clamped,
          "invariant: tls_record_size_clamped must be true");
  Require(report.tls_cert_compression_anchored,
          "invariant: tls_cert_compression_anchored must be true");
  Require(report.quic_cid_limit_anchored,
          "invariant: quic_cid_limit_anchored must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckSvgTlsRecordGuardJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "SvgTlsRecordGuardReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json, "SvgTlsRecordGuardReport JSON must contain no raw control bytes");
  RequireJsonKeyPresent(json, "svg_path_quantized",
                        "missing svg_path_quantized key");
  RequireJsonKeyPresent(json, "tls_record_size_clamped",
                        "missing tls_record_size_clamped key");
  RequireJsonKeyPresent(json, "tls_cert_compression_anchored",
                        "missing tls_cert_compression_anchored key");
  RequireJsonKeyPresent(json, "quic_cid_limit_anchored",
                        "missing quic_cid_limit_anchored key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "guarded_profiles",
                        "missing guarded_profiles key");
  RequireJsonKeyPresent(json, "guard_pct", "missing guard_pct key");
}

void CheckWebGpuSubgridFpiAuditInvariants(
    const prismd::WebGpuSubgridFpiAuditReport& report) {
  Require(report.webgpu_workgroup_anchored,
          "invariant: webgpu_workgroup_anchored must be true");
  Require(report.css_subgrid_blur_coherent,
          "invariant: css_subgrid_blur_coherent must be true");
  Require(report.fpi_storage_interest_isolated,
          "invariant: fpi_storage_interest_isolated must be true");
  Require(report.webrtc_ice_rtt_coarsened,
          "invariant: webrtc_ice_rtt_coarsened must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckWebGpuSubgridFpiAuditJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "WebGpuSubgridFpiAuditReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "WebGpuSubgridFpiAuditReport JSON must contain no raw control bytes");
  RequireJsonKeyPresent(json, "webgpu_workgroup_anchored",
                        "missing webgpu_workgroup_anchored key");
  RequireJsonKeyPresent(json, "css_subgrid_blur_coherent",
                        "missing css_subgrid_blur_coherent key");
  RequireJsonKeyPresent(json, "fpi_storage_interest_isolated",
                        "missing fpi_storage_interest_isolated key");
  RequireJsonKeyPresent(json, "webrtc_ice_rtt_coarsened",
                        "missing webrtc_ice_rtt_coarsened key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "audited_profiles",
                        "missing audited_profiles key");
  RequireJsonKeyPresent(json, "audit_pct", "missing audit_pct key");
}

void TestSvgTlsRecordGuardEmptyStore() {
  const prismd::SvgTlsRecordGuardReport defaults{};
  CheckSvgTlsRecordGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default SvgTlsRecordGuardReport total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default SvgTlsRecordGuardReport guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default SvgTlsRecordGuardReport guard_pct should be 100.0");

  ScopedTempDir temp_dir("svg_tls_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::SvgTlsRecordGuardReport report =
      prismd::BuildSvgTlsRecordGuard(store);
  CheckSvgTlsRecordGuardInvariants(report);
  Require(report.total_profiles == 0,
          "empty store SvgTlsRecordGuardReport total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store SvgTlsRecordGuardReport guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store SvgTlsRecordGuardReport guard_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::SvgTlsRecordGuardToJson(report);
  CheckSvgTlsRecordGuardJsonKeys(member_json);
  Require(member_json == helper_json,
          "SvgTlsRecordGuardToJson must match report.ToJson() on empty store");
  const std::string expected_json =
      R"({"svg_path_quantized":true,"tls_record_size_clamped":true,"tls_cert_compression_anchored":true,"quic_cid_limit_anchored":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(helper_json == expected_json,
          "empty SvgTlsRecordGuardToJson should match canonical JSON");
}

void TestSvgTlsRecordGuardPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("svg_tls_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "SvgTlsAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "SvgTlsBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "SvgTlsGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::SvgTlsRecordGuardReport populated =
      prismd::BuildSvgTlsRecordGuard(store);
  CheckSvgTlsRecordGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated SvgTlsRecordGuardReport total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "populated SvgTlsRecordGuardReport guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated SvgTlsRecordGuardReport guard_pct should be 100.0");

  const std::string populated_json = prismd::SvgTlsRecordGuardToJson(populated);
  CheckSvgTlsRecordGuardJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated SvgTlsRecordGuardToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"svg_path_quantized":true,"tls_record_size_clamped":true,"tls_cert_compression_anchored":true,"quic_cid_limit_anchored":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated SvgTlsRecordGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::SvgTlsRecordGuardReport after_delete =
      prismd::BuildSvgTlsRecordGuard(store);
  CheckSvgTlsRecordGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete SvgTlsRecordGuardReport total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete SvgTlsRecordGuardReport guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete SvgTlsRecordGuardReport guard_pct should remain 100.0");
  Require(prismd::SvgTlsRecordGuardToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete SvgTlsRecordGuardToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-st000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-st000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-st000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-st000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::SvgTlsRecordGuardReport partial =
      prismd::BuildSvgTlsRecordGuard(partial_store);
  CheckSvgTlsRecordGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL SvgTlsRecordGuardReport total_profiles should be 3");
  Require(partial.guarded_profiles == 2,
          "partial WAL SvgTlsRecordGuardReport guarded_profiles should be 2");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL SvgTlsRecordGuardReport guard_pct should equal 66.67");

  const std::string partial_json = prismd::SvgTlsRecordGuardToJson(partial);
  CheckSvgTlsRecordGuardJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial SvgTlsRecordGuardToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"svg_path_quantized":true,"tls_record_size_clamped":true,"tls_cert_compression_anchored":true,"quic_cid_limit_anchored":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial SvgTlsRecordGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-stz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-stz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::SvgTlsRecordGuardReport zero_cov =
      prismd::BuildSvgTlsRecordGuard(zero_store);
  CheckSvgTlsRecordGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL SvgTlsRecordGuardReport total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero WAL SvgTlsRecordGuardReport guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL SvgTlsRecordGuardReport guard_pct should be 0.0");

  const std::string zero_json = prismd::SvgTlsRecordGuardToJson(zero_cov);
  CheckSvgTlsRecordGuardJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero SvgTlsRecordGuardToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"svg_path_quantized":true,"tls_record_size_clamped":true,"tls_cert_compression_anchored":true,"quic_cid_limit_anchored":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero SvgTlsRecordGuardToJson should serialize 0.00");
}

void TestSvgTlsRecordGuardToJsonParityAndNonFinite() {
  prismd::SvgTlsRecordGuardReport mixed{};
  mixed.svg_path_quantized = false;
  mixed.tls_record_size_clamped = true;
  mixed.tls_cert_compression_anchored = false;
  mixed.quic_cid_limit_anchored = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::SvgTlsRecordGuardToJson(mixed);
  CheckSvgTlsRecordGuardJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed SvgTlsRecordGuardToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"svg_path_quantized":false,"tls_record_size_clamped":true,"tls_cert_compression_anchored":false,"quic_cid_limit_anchored":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed SvgTlsRecordGuardToJson should serialize all keys");

  prismd::SvgTlsRecordGuardReport all_false{};
  all_false.svg_path_quantized = false;
  all_false.tls_record_size_clamped = false;
  all_false.tls_cert_compression_anchored = false;
  all_false.quic_cid_limit_anchored = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;

  const std::string expected_zero =
      R"({"svg_path_quantized":false,"tls_record_size_clamped":false,"tls_cert_compression_anchored":false,"quic_cid_limit_anchored":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";
  const std::string expected_hundred =
      R"({"svg_path_quantized":false,"tls_record_size_clamped":false,"tls_cert_compression_anchored":false,"quic_cid_limit_anchored":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":100.00})";

  all_false.guard_pct = 142.75;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::SvgTlsRecordGuardToJson(all_false) == expected_hundred,
          "SvgTlsRecordGuardToJson must clamp >100 guard_pct");

  all_false.guard_pct = -12.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::SvgTlsRecordGuardToJson(all_false) == expected_zero,
          "SvgTlsRecordGuardToJson must clamp <0 guard_pct");

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::SvgTlsRecordGuardToJson(all_false) == expected_zero,
          "SvgTlsRecordGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::SvgTlsRecordGuardToJson(all_false) == expected_zero,
          "SvgTlsRecordGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::SvgTlsRecordGuardToJson(all_false) == expected_zero,
          "SvgTlsRecordGuardToJson must clamp -inf guard_pct to 0.00");

  all_false.guard_pct = -0.0;
  Require(all_false.ToJson() == expected_zero &&
              prismd::SvgTlsRecordGuardToJson(all_false) == expected_zero,
          "SvgTlsRecordGuardToJson must normalize -0.0 guard_pct to 0.00");
}

void TestWebGpuSubgridFpiAuditEmptyStore() {
  const prismd::WebGpuSubgridFpiAuditReport defaults{};
  CheckWebGpuSubgridFpiAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default WebGpuSubgridFpiAuditReport total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default WebGpuSubgridFpiAuditReport audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default WebGpuSubgridFpiAuditReport audit_pct should be 100.0");

  ScopedTempDir temp_dir("webgpu_subgrid_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::WebGpuSubgridFpiAuditReport report =
      prismd::BuildWebGpuSubgridFpiAudit(store);
  CheckWebGpuSubgridFpiAuditInvariants(report);
  Require(report.total_profiles == 0,
          "empty store WebGpuSubgridFpiAuditReport total_profiles should be 0");
  Require(
      report.audited_profiles == 0,
      "empty store WebGpuSubgridFpiAuditReport audited_profiles should be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store WebGpuSubgridFpiAuditReport audit_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::WebGpuSubgridFpiAuditToJson(report);
  CheckWebGpuSubgridFpiAuditJsonKeys(member_json);
  Require(
      member_json == helper_json,
      "WebGpuSubgridFpiAuditToJson must match report.ToJson() on empty store");
  const std::string expected_json =
      R"({"webgpu_workgroup_anchored":true,"css_subgrid_blur_coherent":true,"fpi_storage_interest_isolated":true,"webrtc_ice_rtt_coarsened":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(helper_json == expected_json,
          "empty WebGpuSubgridFpiAuditToJson should match canonical JSON");
}

void TestWebGpuSubgridFpiAuditPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("webgpu_subgrid_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebGpuSubgridAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "WebGpuSubgridBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "WebGpuSubgridGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::WebGpuSubgridFpiAuditReport populated =
      prismd::BuildWebGpuSubgridFpiAudit(store);
  CheckWebGpuSubgridFpiAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated WebGpuSubgridFpiAuditReport total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "populated WebGpuSubgridFpiAuditReport audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated WebGpuSubgridFpiAuditReport audit_pct should be 100.0");

  const std::string populated_json =
      prismd::WebGpuSubgridFpiAuditToJson(populated);
  CheckWebGpuSubgridFpiAuditJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated WebGpuSubgridFpiAuditToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"webgpu_workgroup_anchored":true,"css_subgrid_blur_coherent":true,"fpi_storage_interest_isolated":true,"webrtc_ice_rtt_coarsened":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated WebGpuSubgridFpiAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WebGpuSubgridFpiAuditReport after_delete =
      prismd::BuildWebGpuSubgridFpiAudit(store);
  CheckWebGpuSubgridFpiAuditInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete WebGpuSubgridFpiAuditReport total_profiles should be 2");
  Require(
      after_delete.audited_profiles == 2,
      "after delete WebGpuSubgridFpiAuditReport audited_profiles should be 2");
  Require(std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
          "after delete WebGpuSubgridFpiAuditReport audit_pct should be 100.0");
  Require(prismd::WebGpuSubgridFpiAuditToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete WebGpuSubgridFpiAuditToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-wg000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-wg000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-wg000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-wg000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::WebGpuSubgridFpiAuditReport partial =
      prismd::BuildWebGpuSubgridFpiAudit(partial_store);
  CheckWebGpuSubgridFpiAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL WebGpuSubgridFpiAuditReport total_profiles should be 3");
  Require(
      partial.audited_profiles == 2,
      "partial WAL WebGpuSubgridFpiAuditReport audited_profiles should be 2");
  Require(
      std::fabs(partial.audit_pct - 66.67) < 1e-9,
      "partial WAL WebGpuSubgridFpiAuditReport audit_pct should equal 66.67");

  const std::string partial_json = prismd::WebGpuSubgridFpiAuditToJson(partial);
  CheckWebGpuSubgridFpiAuditJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial WebGpuSubgridFpiAuditToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"webgpu_workgroup_anchored":true,"css_subgrid_blur_coherent":true,"fpi_storage_interest_isolated":true,"webrtc_ice_rtt_coarsened":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial WebGpuSubgridFpiAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-wgz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-wgz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::WebGpuSubgridFpiAuditReport zero_cov =
      prismd::BuildWebGpuSubgridFpiAudit(zero_store);
  CheckWebGpuSubgridFpiAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL WebGpuSubgridFpiAuditReport total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero WAL WebGpuSubgridFpiAuditReport audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL WebGpuSubgridFpiAuditReport audit_pct should be 0.0");

  const std::string zero_json = prismd::WebGpuSubgridFpiAuditToJson(zero_cov);
  CheckWebGpuSubgridFpiAuditJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero WebGpuSubgridFpiAuditToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"webgpu_workgroup_anchored":true,"css_subgrid_blur_coherent":true,"fpi_storage_interest_isolated":true,"webrtc_ice_rtt_coarsened":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero WebGpuSubgridFpiAuditToJson should serialize 0.00");
}

void TestWebGpuSubgridFpiAuditToJsonParityAndNonFinite() {
  prismd::WebGpuSubgridFpiAuditReport mixed{};
  mixed.webgpu_workgroup_anchored = false;
  mixed.css_subgrid_blur_coherent = true;
  mixed.fpi_storage_interest_isolated = false;
  mixed.webrtc_ice_rtt_coarsened = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::WebGpuSubgridFpiAuditToJson(mixed);
  CheckWebGpuSubgridFpiAuditJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed WebGpuSubgridFpiAuditToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"webgpu_workgroup_anchored":false,"css_subgrid_blur_coherent":true,"fpi_storage_interest_isolated":false,"webrtc_ice_rtt_coarsened":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed WebGpuSubgridFpiAuditToJson should serialize all keys");

  prismd::WebGpuSubgridFpiAuditReport all_false{};
  all_false.webgpu_workgroup_anchored = false;
  all_false.css_subgrid_blur_coherent = false;
  all_false.fpi_storage_interest_isolated = false;
  all_false.webrtc_ice_rtt_coarsened = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;

  const std::string expected_zero =
      R"({"webgpu_workgroup_anchored":false,"css_subgrid_blur_coherent":false,"fpi_storage_interest_isolated":false,"webrtc_ice_rtt_coarsened":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";
  const std::string expected_hundred =
      R"({"webgpu_workgroup_anchored":false,"css_subgrid_blur_coherent":false,"fpi_storage_interest_isolated":false,"webrtc_ice_rtt_coarsened":false,"total_profiles":4,"audited_profiles":1,"audit_pct":100.00})";

  all_false.audit_pct = 150.25;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::WebGpuSubgridFpiAuditToJson(all_false) ==
                  expected_hundred,
          "WebGpuSubgridFpiAuditToJson must clamp >100 audit_pct");

  all_false.audit_pct = -5.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuSubgridFpiAuditToJson(all_false) == expected_zero,
          "WebGpuSubgridFpiAuditToJson must clamp <0 audit_pct");

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuSubgridFpiAuditToJson(all_false) == expected_zero,
          "WebGpuSubgridFpiAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuSubgridFpiAuditToJson(all_false) == expected_zero,
          "WebGpuSubgridFpiAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuSubgridFpiAuditToJson(all_false) == expected_zero,
          "WebGpuSubgridFpiAuditToJson must clamp -inf audit_pct to 0.00");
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
  Require(store.DeleteProfile(p2.id),
          "determinism test DeleteProfile should succeed for p2");

  const prismd::SvgTlsRecordGuardReport svg_base =
      prismd::BuildSvgTlsRecordGuard(store);
  const std::string svg_json_base = prismd::SvgTlsRecordGuardToJson(svg_base);
  CheckSvgTlsRecordGuardInvariants(svg_base);
  CheckSvgTlsRecordGuardJsonKeys(svg_json_base);
  Require(svg_base.ToJson() == svg_json_base,
          "svg_base ToJson() and helper must match");

  const prismd::WebGpuSubgridFpiAuditReport webgpu_base =
      prismd::BuildWebGpuSubgridFpiAudit(store);
  const std::string webgpu_json_base =
      prismd::WebGpuSubgridFpiAuditToJson(webgpu_base);
  CheckWebGpuSubgridFpiAuditInvariants(webgpu_base);
  CheckWebGpuSubgridFpiAuditJsonKeys(webgpu_json_base);
  Require(webgpu_base.ToJson() == webgpu_json_base,
          "webgpu_base ToJson() and helper must match");

  for (int i = 0; i < 5; ++i) {
    const prismd::SvgTlsRecordGuardReport svg_rep =
        prismd::BuildSvgTlsRecordGuard(store);
    CheckSvgTlsRecordGuardInvariants(svg_rep);
    Require(svg_rep.svg_path_quantized == svg_base.svg_path_quantized,
            "repeated SvgTlsRecordGuardReport svg_path_quantized must be "
            "deterministic");
    Require(svg_rep.tls_record_size_clamped == svg_base.tls_record_size_clamped,
            "repeated SvgTlsRecordGuardReport tls_record_size_clamped must be "
            "deterministic");
    Require(svg_rep.tls_cert_compression_anchored ==
                svg_base.tls_cert_compression_anchored,
            "repeated SvgTlsRecordGuardReport tls_cert_compression_anchored "
            "must be deterministic");
    Require(svg_rep.quic_cid_limit_anchored == svg_base.quic_cid_limit_anchored,
            "repeated SvgTlsRecordGuardReport quic_cid_limit_anchored must be "
            "deterministic");
    Require(svg_rep.total_profiles == svg_base.total_profiles,
            "repeated SvgTlsRecordGuardReport total_profiles must be "
            "deterministic");
    Require(svg_rep.guarded_profiles == svg_base.guarded_profiles,
            "repeated SvgTlsRecordGuardReport guarded_profiles must be "
            "deterministic");
    Require(std::fabs(svg_rep.guard_pct - svg_base.guard_pct) < 1e-9,
            "repeated SvgTlsRecordGuardReport guard_pct must be deterministic");
    Require(svg_rep.ToJson() == svg_json_base &&
                prismd::SvgTlsRecordGuardToJson(svg_rep) == svg_json_base,
            "repeated SvgTlsRecordGuardReport JSON must be byte-for-byte "
            "deterministic");

    const prismd::WebGpuSubgridFpiAuditReport webgpu_rep =
        prismd::BuildWebGpuSubgridFpiAudit(store);
    CheckWebGpuSubgridFpiAuditInvariants(webgpu_rep);
    Require(webgpu_rep.webgpu_workgroup_anchored ==
                webgpu_base.webgpu_workgroup_anchored,
            "repeated WebGpuSubgridFpiAuditReport webgpu_workgroup_anchored "
            "must be deterministic");
    Require(webgpu_rep.css_subgrid_blur_coherent ==
                webgpu_base.css_subgrid_blur_coherent,
            "repeated WebGpuSubgridFpiAuditReport css_subgrid_blur_coherent "
            "must be deterministic");
    Require(webgpu_rep.fpi_storage_interest_isolated ==
                webgpu_base.fpi_storage_interest_isolated,
            "repeated WebGpuSubgridFpiAuditReport "
            "fpi_storage_interest_isolated must be deterministic");
    Require(webgpu_rep.webrtc_ice_rtt_coarsened ==
                webgpu_base.webrtc_ice_rtt_coarsened,
            "repeated WebGpuSubgridFpiAuditReport webrtc_ice_rtt_coarsened "
            "must be deterministic");
    Require(webgpu_rep.total_profiles == webgpu_base.total_profiles,
            "repeated WebGpuSubgridFpiAuditReport total_profiles must be "
            "deterministic");
    Require(webgpu_rep.audited_profiles == webgpu_base.audited_profiles,
            "repeated WebGpuSubgridFpiAuditReport audited_profiles must be "
            "deterministic");
    Require(std::fabs(webgpu_rep.audit_pct - webgpu_base.audit_pct) < 1e-9,
            "repeated WebGpuSubgridFpiAuditReport audit_pct must be "
            "deterministic");
    Require(
        webgpu_rep.ToJson() == webgpu_json_base &&
            prismd::WebGpuSubgridFpiAuditToJson(webgpu_rep) == webgpu_json_base,
        "repeated WebGpuSubgridFpiAuditReport JSON must be byte-for-byte "
        "deterministic");
  }
}

}  // namespace

int main() {
  TestSvgTlsRecordGuardEmptyStore();
  TestSvgTlsRecordGuardPopulatedAndCoverageMath();
  TestSvgTlsRecordGuardToJsonParityAndNonFinite();

  TestWebGpuSubgridFpiAuditEmptyStore();
  TestWebGpuSubgridFpiAuditPopulatedAndCoverageMath();
  TestWebGpuSubgridFpiAuditToJsonParityAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_svg_tls_and_webgpu_subgrid_guards","status":"PASS"})"
            << "\n";
  return 0;
}
