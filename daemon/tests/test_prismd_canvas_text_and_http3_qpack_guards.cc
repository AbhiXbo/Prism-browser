// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Canvas Text Metrics Guard Inspector
// and HTTP/3 QPACK & QUIC Transport Parameter Entropy Audit Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "canvas_text_metrics_guard.h"
#include "http3_qpack_entropy_audit.h"
#include "profile_store.h"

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

void RequireNoNonFiniteTokens(const std::string& json, const char* context) {
  Require(json.find("NaN") == std::string::npos &&
              json.find("nan") == std::string::npos &&
              json.find("Inf") == std::string::npos &&
              json.find("inf") == std::string::npos,
          context);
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
           ("prismd_canvas_text_http3_qpack_test_" + suffix + "_" +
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

void CheckCanvasTextMetricsGuardInvariants(
    const prismd::CanvasTextMetricsGuardReport& report) {
  Require(report.subpixel_quarter_px_quantized,
          "invariant: subpixel_quarter_px_quantized must be true");
  Require(report.font_bounding_box_clamped,
          "invariant: font_bounding_box_clamped must be true");
  Require(report.non_finite_metrics_rejected,
          "invariant: non_finite_metrics_rejected must be true");
  Require(report.bundled_font_metrics_coherent,
          "invariant: bundled_font_metrics_coherent must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckCanvasTextMetricsGuardJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "CanvasTextMetricsGuardReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "CanvasTextMetricsGuardReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "CanvasTextMetricsGuardReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "subpixel_quarter_px_quantized",
                        "missing subpixel_quarter_px_quantized key");
  RequireJsonKeyPresent(json, "font_bounding_box_clamped",
                        "missing font_bounding_box_clamped key");
  RequireJsonKeyPresent(json, "non_finite_metrics_rejected",
                        "missing non_finite_metrics_rejected key");
  RequireJsonKeyPresent(json, "bundled_font_metrics_coherent",
                        "missing bundled_font_metrics_coherent key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "guarded_profiles",
                        "missing guarded_profiles key");
  RequireJsonKeyPresent(json, "guard_pct", "missing guard_pct key");
}

void CheckHttp3QpackEntropyAuditInvariants(
    const prismd::Http3QpackEntropyAuditReport& report) {
  Require(report.qpack_dynamic_table_capped,
          "invariant: qpack_dynamic_table_capped must be true");
  Require(report.qpack_blocked_streams_bounded,
          "invariant: qpack_blocked_streams_bounded must be true");
  Require(report.quic_transport_params_canonical,
          "invariant: quic_transport_params_canonical must be true");
  Require(report.alpn_h3_grease_coherent,
          "invariant: alpn_h3_grease_coherent must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckHttp3QpackEntropyAuditJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "Http3QpackEntropyAuditReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "Http3QpackEntropyAuditReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "Http3QpackEntropyAuditReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "qpack_dynamic_table_capped",
                        "missing qpack_dynamic_table_capped key");
  RequireJsonKeyPresent(json, "qpack_blocked_streams_bounded",
                        "missing qpack_blocked_streams_bounded key");
  RequireJsonKeyPresent(json, "quic_transport_params_canonical",
                        "missing quic_transport_params_canonical key");
  RequireJsonKeyPresent(json, "alpn_h3_grease_coherent",
                        "missing alpn_h3_grease_coherent key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "audited_profiles",
                        "missing audited_profiles key");
  RequireJsonKeyPresent(json, "audit_pct", "missing audit_pct key");
}

void TestCanvasTextMetricsGuardEmptyStore() {
  const prismd::CanvasTextMetricsGuardReport defaults{};
  CheckCanvasTextMetricsGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default CanvasTextMetricsGuardReport total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default CanvasTextMetricsGuardReport guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default CanvasTextMetricsGuardReport guard_pct should be 100.0");

  ScopedTempDir temp_dir("canvas_text_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::CanvasTextMetricsGuardReport report =
      prismd::BuildCanvasTextMetricsGuard(store);
  CheckCanvasTextMetricsGuardInvariants(report);
  Require(
      report.total_profiles == 0,
      "empty store CanvasTextMetricsGuardReport total_profiles should be 0");
  Require(
      report.guarded_profiles == 0,
      "empty store CanvasTextMetricsGuardReport guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store CanvasTextMetricsGuardReport guard_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::CanvasTextMetricsGuardToJson(report);
  CheckCanvasTextMetricsGuardJsonKeys(member_json);
  Require(
      member_json == helper_json,
      "CanvasTextMetricsGuardToJson must match report.ToJson() on empty store");
  const std::string expected_json =
      R"({"subpixel_quarter_px_quantized":true,"font_bounding_box_clamped":true,"non_finite_metrics_rejected":true,"bundled_font_metrics_coherent":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(helper_json == expected_json,
          "empty CanvasTextMetricsGuardToJson should match canonical JSON");
}

void TestCanvasTextMetricsGuardPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("canvas_text_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CanvasTextAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "CanvasTextBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "CanvasTextGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::CanvasTextMetricsGuardReport populated =
      prismd::BuildCanvasTextMetricsGuard(store);
  CheckCanvasTextMetricsGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated CanvasTextMetricsGuardReport total_profiles should be 3");
  Require(
      populated.guarded_profiles == 3,
      "populated CanvasTextMetricsGuardReport guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated CanvasTextMetricsGuardReport guard_pct should be 100.0");

  const std::string populated_json =
      prismd::CanvasTextMetricsGuardToJson(populated);
  CheckCanvasTextMetricsGuardJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated CanvasTextMetricsGuardToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"subpixel_quarter_px_quantized":true,"font_bounding_box_clamped":true,"non_finite_metrics_rejected":true,"bundled_font_metrics_coherent":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated CanvasTextMetricsGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::CanvasTextMetricsGuardReport after_delete =
      prismd::BuildCanvasTextMetricsGuard(store);
  CheckCanvasTextMetricsGuardInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete CanvasTextMetricsGuardReport total_profiles should be 2");
  Require(
      after_delete.guarded_profiles == 2,
      "after delete CanvasTextMetricsGuardReport guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete CanvasTextMetricsGuardReport guard_pct should remain "
          "100.0");
  Require(prismd::CanvasTextMetricsGuardToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete CanvasTextMetricsGuardToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-ct000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-ct000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-ct000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-ct000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::CanvasTextMetricsGuardReport partial =
      prismd::BuildCanvasTextMetricsGuard(partial_store);
  CheckCanvasTextMetricsGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL CanvasTextMetricsGuardReport total_profiles should be 3");
  Require(
      partial.guarded_profiles == 2,
      "partial WAL CanvasTextMetricsGuardReport guarded_profiles should be 2");
  Require(
      std::fabs(partial.guard_pct - 66.67) < 1e-9,
      "partial WAL CanvasTextMetricsGuardReport guard_pct should equal 66.67");

  const std::string partial_json =
      prismd::CanvasTextMetricsGuardToJson(partial);
  CheckCanvasTextMetricsGuardJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial CanvasTextMetricsGuardToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"subpixel_quarter_px_quantized":true,"font_bounding_box_clamped":true,"non_finite_metrics_rejected":true,"bundled_font_metrics_coherent":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial CanvasTextMetricsGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-ctz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-ctz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::CanvasTextMetricsGuardReport zero_cov =
      prismd::BuildCanvasTextMetricsGuard(zero_store);
  CheckCanvasTextMetricsGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL CanvasTextMetricsGuardReport total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero WAL CanvasTextMetricsGuardReport guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL CanvasTextMetricsGuardReport guard_pct should be 0.0");

  const std::string zero_json = prismd::CanvasTextMetricsGuardToJson(zero_cov);
  CheckCanvasTextMetricsGuardJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero CanvasTextMetricsGuardToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"subpixel_quarter_px_quantized":true,"font_bounding_box_clamped":true,"non_finite_metrics_rejected":true,"bundled_font_metrics_coherent":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero CanvasTextMetricsGuardToJson should serialize 0.00");
}

void TestCanvasTextMetricsGuardToJsonParityAndNonFinite() {
  prismd::CanvasTextMetricsGuardReport mixed{};
  mixed.subpixel_quarter_px_quantized = false;
  mixed.font_bounding_box_clamped = true;
  mixed.non_finite_metrics_rejected = false;
  mixed.bundled_font_metrics_coherent = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::CanvasTextMetricsGuardToJson(mixed);
  CheckCanvasTextMetricsGuardJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed CanvasTextMetricsGuardToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"subpixel_quarter_px_quantized":false,"font_bounding_box_clamped":true,"non_finite_metrics_rejected":false,"bundled_font_metrics_coherent":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed CanvasTextMetricsGuardToJson should serialize all keys");

  prismd::CanvasTextMetricsGuardReport all_false{};
  all_false.subpixel_quarter_px_quantized = false;
  all_false.font_bounding_box_clamped = false;
  all_false.non_finite_metrics_rejected = false;
  all_false.bundled_font_metrics_coherent = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;

  const std::string expected_zero =
      R"({"subpixel_quarter_px_quantized":false,"font_bounding_box_clamped":false,"non_finite_metrics_rejected":false,"bundled_font_metrics_coherent":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";
  const std::string expected_hundred =
      R"({"subpixel_quarter_px_quantized":false,"font_bounding_box_clamped":false,"non_finite_metrics_rejected":false,"bundled_font_metrics_coherent":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":100.00})";

  all_false.guard_pct = 142.75;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::CanvasTextMetricsGuardToJson(all_false) ==
                  expected_hundred,
          "CanvasTextMetricsGuardToJson must clamp >100 guard_pct");

  all_false.guard_pct = -12.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::CanvasTextMetricsGuardToJson(all_false) == expected_zero,
          "CanvasTextMetricsGuardToJson must clamp <0 guard_pct");

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::CanvasTextMetricsGuardToJson(all_false) == expected_zero,
          "CanvasTextMetricsGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::CanvasTextMetricsGuardToJson(all_false) == expected_zero,
          "CanvasTextMetricsGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::CanvasTextMetricsGuardToJson(all_false) == expected_zero,
          "CanvasTextMetricsGuardToJson must clamp -inf guard_pct to 0.00");

  all_false.guard_pct = -0.0;
  Require(all_false.ToJson() == expected_zero &&
              prismd::CanvasTextMetricsGuardToJson(all_false) == expected_zero,
          "CanvasTextMetricsGuardToJson must normalize -0.0 guard_pct to 0.00");
}

void TestHttp3QpackEntropyAuditEmptyStore() {
  const prismd::Http3QpackEntropyAuditReport defaults{};
  CheckHttp3QpackEntropyAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default Http3QpackEntropyAuditReport total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default Http3QpackEntropyAuditReport audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default Http3QpackEntropyAuditReport audit_pct should be 100.0");

  ScopedTempDir temp_dir("http3_qpack_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::Http3QpackEntropyAuditReport report =
      prismd::BuildHttp3QpackEntropyAudit(store);
  CheckHttp3QpackEntropyAuditInvariants(report);
  Require(
      report.total_profiles == 0,
      "empty store Http3QpackEntropyAuditReport total_profiles should be 0");
  Require(
      report.audited_profiles == 0,
      "empty store Http3QpackEntropyAuditReport audited_profiles should be 0");
  Require(
      std::fabs(report.audit_pct - 100.0) < 1e-9,
      "empty store Http3QpackEntropyAuditReport audit_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::Http3QpackEntropyAuditToJson(report);
  CheckHttp3QpackEntropyAuditJsonKeys(member_json);
  Require(
      member_json == helper_json,
      "Http3QpackEntropyAuditToJson must match report.ToJson() on empty store");
  const std::string expected_json =
      R"({"qpack_dynamic_table_capped":true,"qpack_blocked_streams_bounded":true,"quic_transport_params_canonical":true,"alpn_h3_grease_coherent":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(helper_json == expected_json,
          "empty Http3QpackEntropyAuditToJson should match canonical JSON");
}

void TestHttp3QpackEntropyAuditPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("http3_qpack_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "Http3QpackAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "Http3QpackBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "Http3QpackGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::Http3QpackEntropyAuditReport populated =
      prismd::BuildHttp3QpackEntropyAudit(store);
  CheckHttp3QpackEntropyAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated Http3QpackEntropyAuditReport total_profiles should be 3");
  Require(
      populated.audited_profiles == 3,
      "populated Http3QpackEntropyAuditReport audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated Http3QpackEntropyAuditReport audit_pct should be 100.0");

  const std::string populated_json =
      prismd::Http3QpackEntropyAuditToJson(populated);
  CheckHttp3QpackEntropyAuditJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated Http3QpackEntropyAuditToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"qpack_dynamic_table_capped":true,"qpack_blocked_streams_bounded":true,"quic_transport_params_canonical":true,"alpn_h3_grease_coherent":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated Http3QpackEntropyAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::Http3QpackEntropyAuditReport after_delete =
      prismd::BuildHttp3QpackEntropyAudit(store);
  CheckHttp3QpackEntropyAuditInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete Http3QpackEntropyAuditReport total_profiles should be 2");
  Require(
      after_delete.audited_profiles == 2,
      "after delete Http3QpackEntropyAuditReport audited_profiles should be 2");
  Require(
      std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
      "after delete Http3QpackEntropyAuditReport audit_pct should be 100.0");
  Require(prismd::Http3QpackEntropyAuditToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete Http3QpackEntropyAuditToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-h3000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-h3000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-h3000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-h3000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::Http3QpackEntropyAuditReport partial =
      prismd::BuildHttp3QpackEntropyAudit(partial_store);
  CheckHttp3QpackEntropyAuditInvariants(partial);
  Require(
      partial.total_profiles == 3,
      "partial WAL Http3QpackEntropyAuditReport total_profiles should be 3");
  Require(
      partial.audited_profiles == 2,
      "partial WAL Http3QpackEntropyAuditReport audited_profiles should be 2");
  Require(
      std::fabs(partial.audit_pct - 66.67) < 1e-9,
      "partial WAL Http3QpackEntropyAuditReport audit_pct should equal 66.67");

  const std::string partial_json =
      prismd::Http3QpackEntropyAuditToJson(partial);
  CheckHttp3QpackEntropyAuditJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial Http3QpackEntropyAuditToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"qpack_dynamic_table_capped":true,"qpack_blocked_streams_bounded":true,"quic_transport_params_canonical":true,"alpn_h3_grease_coherent":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial Http3QpackEntropyAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-h3z00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-h3z00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::Http3QpackEntropyAuditReport zero_cov =
      prismd::BuildHttp3QpackEntropyAudit(zero_store);
  CheckHttp3QpackEntropyAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL Http3QpackEntropyAuditReport total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero WAL Http3QpackEntropyAuditReport audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL Http3QpackEntropyAuditReport audit_pct should be 0.0");

  const std::string zero_json = prismd::Http3QpackEntropyAuditToJson(zero_cov);
  CheckHttp3QpackEntropyAuditJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero Http3QpackEntropyAuditToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"qpack_dynamic_table_capped":true,"qpack_blocked_streams_bounded":true,"quic_transport_params_canonical":true,"alpn_h3_grease_coherent":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero Http3QpackEntropyAuditToJson should serialize 0.00");
}

void TestHttp3QpackEntropyAuditToJsonParityAndNonFinite() {
  prismd::Http3QpackEntropyAuditReport mixed{};
  mixed.qpack_dynamic_table_capped = false;
  mixed.qpack_blocked_streams_bounded = true;
  mixed.quic_transport_params_canonical = false;
  mixed.alpn_h3_grease_coherent = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::Http3QpackEntropyAuditToJson(mixed);
  CheckHttp3QpackEntropyAuditJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed Http3QpackEntropyAuditToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"qpack_dynamic_table_capped":false,"qpack_blocked_streams_bounded":true,"quic_transport_params_canonical":false,"alpn_h3_grease_coherent":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed Http3QpackEntropyAuditToJson should serialize all keys");

  prismd::Http3QpackEntropyAuditReport all_false{};
  all_false.qpack_dynamic_table_capped = false;
  all_false.qpack_blocked_streams_bounded = false;
  all_false.quic_transport_params_canonical = false;
  all_false.alpn_h3_grease_coherent = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;

  const std::string expected_zero =
      R"({"qpack_dynamic_table_capped":false,"qpack_blocked_streams_bounded":false,"quic_transport_params_canonical":false,"alpn_h3_grease_coherent":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";
  const std::string expected_hundred =
      R"({"qpack_dynamic_table_capped":false,"qpack_blocked_streams_bounded":false,"quic_transport_params_canonical":false,"alpn_h3_grease_coherent":false,"total_profiles":4,"audited_profiles":1,"audit_pct":100.00})";

  all_false.audit_pct = 150.25;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::Http3QpackEntropyAuditToJson(all_false) ==
                  expected_hundred,
          "Http3QpackEntropyAuditToJson must clamp >100 audit_pct");

  all_false.audit_pct = -5.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::Http3QpackEntropyAuditToJson(all_false) == expected_zero,
          "Http3QpackEntropyAuditToJson must clamp <0 audit_pct");

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::Http3QpackEntropyAuditToJson(all_false) == expected_zero,
          "Http3QpackEntropyAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::Http3QpackEntropyAuditToJson(all_false) == expected_zero,
          "Http3QpackEntropyAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::Http3QpackEntropyAuditToJson(all_false) == expected_zero,
          "Http3QpackEntropyAuditToJson must clamp -inf audit_pct to 0.00");
}

void TestDeterminismAcrossRepeatedCalls() {
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("DetBeta", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DetGamma", "real-ubuntu24-rtx4060-de", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "determinism test profile ids should be non-empty");
  Require(store.DeleteProfile(p2.id),
          "determinism test DeleteProfile should succeed for p2");

  const prismd::CanvasTextMetricsGuardReport canvas_base =
      prismd::BuildCanvasTextMetricsGuard(store);
  const std::string canvas_json_base =
      prismd::CanvasTextMetricsGuardToJson(canvas_base);
  CheckCanvasTextMetricsGuardInvariants(canvas_base);
  CheckCanvasTextMetricsGuardJsonKeys(canvas_json_base);
  Require(canvas_base.ToJson() == canvas_json_base,
          "canvas_base ToJson() and helper must match");

  const prismd::Http3QpackEntropyAuditReport http3_base =
      prismd::BuildHttp3QpackEntropyAudit(store);
  const std::string http3_json_base =
      prismd::Http3QpackEntropyAuditToJson(http3_base);
  CheckHttp3QpackEntropyAuditInvariants(http3_base);
  CheckHttp3QpackEntropyAuditJsonKeys(http3_json_base);
  Require(http3_base.ToJson() == http3_json_base,
          "http3_base ToJson() and helper must match");

  for (int i = 0; i < 5; ++i) {
    const prismd::CanvasTextMetricsGuardReport canvas_rep =
        prismd::BuildCanvasTextMetricsGuard(store);
    CheckCanvasTextMetricsGuardInvariants(canvas_rep);
    Require(canvas_rep.subpixel_quarter_px_quantized ==
                canvas_base.subpixel_quarter_px_quantized,
            "repeated CanvasTextMetricsGuardReport "
            "subpixel_quarter_px_quantized must be deterministic");
    Require(canvas_rep.font_bounding_box_clamped ==
                canvas_base.font_bounding_box_clamped,
            "repeated CanvasTextMetricsGuardReport font_bounding_box_clamped "
            "must be deterministic");
    Require(canvas_rep.non_finite_metrics_rejected ==
                canvas_base.non_finite_metrics_rejected,
            "repeated CanvasTextMetricsGuardReport non_finite_metrics_rejected "
            "must be deterministic");
    Require(canvas_rep.bundled_font_metrics_coherent ==
                canvas_base.bundled_font_metrics_coherent,
            "repeated CanvasTextMetricsGuardReport "
            "bundled_font_metrics_coherent must be deterministic");
    Require(canvas_rep.total_profiles == canvas_base.total_profiles,
            "repeated CanvasTextMetricsGuardReport total_profiles must be "
            "deterministic");
    Require(canvas_rep.guarded_profiles == canvas_base.guarded_profiles,
            "repeated CanvasTextMetricsGuardReport guarded_profiles must be "
            "deterministic");
    Require(std::fabs(canvas_rep.guard_pct - canvas_base.guard_pct) < 1e-9,
            "repeated CanvasTextMetricsGuardReport guard_pct must be "
            "deterministic");
    Require(canvas_rep.ToJson() == canvas_json_base &&
                prismd::CanvasTextMetricsGuardToJson(canvas_rep) ==
                    canvas_json_base,
            "repeated CanvasTextMetricsGuardReport JSON must be byte-for-byte "
            "deterministic");

    const prismd::Http3QpackEntropyAuditReport http3_rep =
        prismd::BuildHttp3QpackEntropyAudit(store);
    CheckHttp3QpackEntropyAuditInvariants(http3_rep);
    Require(http3_rep.qpack_dynamic_table_capped ==
                http3_base.qpack_dynamic_table_capped,
            "repeated Http3QpackEntropyAuditReport qpack_dynamic_table_capped "
            "must be deterministic");
    Require(http3_rep.qpack_blocked_streams_bounded ==
                http3_base.qpack_blocked_streams_bounded,
            "repeated Http3QpackEntropyAuditReport "
            "qpack_blocked_streams_bounded must be deterministic");
    Require(http3_rep.quic_transport_params_canonical ==
                http3_base.quic_transport_params_canonical,
            "repeated Http3QpackEntropyAuditReport "
            "quic_transport_params_canonical must be deterministic");
    Require(http3_rep.alpn_h3_grease_coherent ==
                http3_base.alpn_h3_grease_coherent,
            "repeated Http3QpackEntropyAuditReport alpn_h3_grease_coherent "
            "must be deterministic");
    Require(http3_rep.total_profiles == http3_base.total_profiles,
            "repeated Http3QpackEntropyAuditReport total_profiles must be "
            "deterministic");
    Require(http3_rep.audited_profiles == http3_base.audited_profiles,
            "repeated Http3QpackEntropyAuditReport audited_profiles must be "
            "deterministic");
    Require(std::fabs(http3_rep.audit_pct - http3_base.audit_pct) < 1e-9,
            "repeated Http3QpackEntropyAuditReport audit_pct must be "
            "deterministic");
    Require(http3_rep.ToJson() == http3_json_base &&
                prismd::Http3QpackEntropyAuditToJson(http3_rep) ==
                    http3_json_base,
            "repeated Http3QpackEntropyAuditReport JSON must be byte-for-byte "
            "deterministic");
  }
}

}  // namespace

int main() {
  TestCanvasTextMetricsGuardEmptyStore();
  TestCanvasTextMetricsGuardPopulatedAndCoverageMath();
  TestCanvasTextMetricsGuardToJsonParityAndNonFinite();

  TestHttp3QpackEntropyAuditEmptyStore();
  TestHttp3QpackEntropyAuditPopulatedAndCoverageMath();
  TestHttp3QpackEntropyAuditToJsonParityAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_canvas_text_and_http3_qpack_guards","status":"PASS"})"
            << "\n";
  return 0;
}
