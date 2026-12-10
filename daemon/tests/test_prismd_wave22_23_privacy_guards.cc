// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Wave 22-23 Privacy Guards:
// Per-Profile CSS Media, Font Synthesis & SVG CTM Guard, and
// WebRTC Encoded Transform, Wasm GC, WebAudio HRTF & Intl.DisplayNames Audit
// Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "css_media_font_synthesis_guard.h"
#include "profile_store.h"
#include "webrtc_wasm_gc_audit.h"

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
           ("prismd_wave22_23_privacy_guards_test_" + suffix + "_" +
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

void CheckCssMediaFontSynthesisGuardInvariants(
    const prismd::CssMediaFontSynthesisGuard& report) {
  Require(report.prefers_reduced_motion_anchored,
          "invariant: prefers_reduced_motion_anchored must be true");
  Require(report.font_synthesis_clamped,
          "invariant: font_synthesis_clamped must be true");
  Require(report.svg_ctm_quantized,
          "invariant: svg_ctm_quantized must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckCssMediaFontSynthesisGuardJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "CssMediaFontSynthesisGuard JSON must be a JSON object");
  RequireNoRawControlChars(
      json, "CssMediaFontSynthesisGuard JSON must contain no control chars");
  RequireJsonKeyPresent(json, "prefers_reduced_motion_anchored",
                        "missing prefers_reduced_motion_anchored key");
  RequireJsonKeyPresent(json, "font_synthesis_clamped",
                        "missing font_synthesis_clamped key");
  RequireJsonKeyPresent(json, "svg_ctm_quantized",
                        "missing svg_ctm_quantized key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "guarded_profiles",
                        "missing guarded_profiles key");
  RequireJsonKeyPresent(json, "guard_pct", "missing guard_pct key");
}

void CheckWebRtcWasmGcAuditInvariants(
    const prismd::WebRtcWasmGcAudit& report) {
  Require(report.webrtc_encoded_transform_coarsened,
          "invariant: webrtc_encoded_transform_coarsened must be true");
  Require(report.wasm_gc_timing_clamped,
          "invariant: wasm_gc_timing_clamped must be true");
  Require(report.webaudio_hrtf_anchored,
          "invariant: webaudio_hrtf_anchored must be true");
  Require(report.intl_display_names_anchored,
          "invariant: intl_display_names_anchored must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckWebRtcWasmGcAuditJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "WebRtcWasmGcAudit JSON must be a JSON object");
  RequireNoRawControlChars(
      json, "WebRtcWasmGcAudit JSON must contain no control chars");
  RequireJsonKeyPresent(json, "webrtc_encoded_transform_coarsened",
                        "missing webrtc_encoded_transform_coarsened key");
  RequireJsonKeyPresent(json, "wasm_gc_timing_clamped",
                        "missing wasm_gc_timing_clamped key");
  RequireJsonKeyPresent(json, "webaudio_hrtf_anchored",
                        "missing webaudio_hrtf_anchored key");
  RequireJsonKeyPresent(json, "intl_display_names_anchored",
                        "missing intl_display_names_anchored key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "audited_profiles",
                        "missing audited_profiles key");
  RequireJsonKeyPresent(json, "audit_pct", "missing audit_pct key");
}

void TestCssMediaFontSynthesisGuardEmptyStore() {
  const prismd::CssMediaFontSynthesisGuard defaults{};
  CheckCssMediaFontSynthesisGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default CssMediaFontSynthesisGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default CssMediaFontSynthesisGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default CssMediaFontSynthesisGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("css_media_font_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::CssMediaFontSynthesisGuard report =
      prismd::BuildCssMediaFontSynthesisGuard(store);
  CheckCssMediaFontSynthesisGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store CssMediaFontSynthesisGuard total_profiles should be 0");
  Require(
      report.guarded_profiles == 0,
      "empty store CssMediaFontSynthesisGuard guarded_profiles should be 0");
  Require(
      std::fabs(report.guard_pct - 100.0) < 1e-9,
      "empty store CssMediaFontSynthesisGuard guard_pct should be 100.0");

  const std::string json = prismd::CssMediaFontSynthesisGuardToJson(report);
  CheckCssMediaFontSynthesisGuardJsonKeys(json);
  Require(json == report.ToJson(),
          "CssMediaFontSynthesisGuardToJson must match report.ToJson()");
  const std::string expected_json =
      R"({"prefers_reduced_motion_anchored":true,"font_synthesis_clamped":true,"svg_ctm_quantized":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(
      json == expected_json,
      "empty CssMediaFontSynthesisGuardToJson should match canonical JSON");
}

void TestCssMediaFontSynthesisGuardPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("css_media_font_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CssFontAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "CssFontBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "CssFontGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::CssMediaFontSynthesisGuard populated =
      prismd::BuildCssMediaFontSynthesisGuard(store);
  CheckCssMediaFontSynthesisGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated CssMediaFontSynthesisGuard total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "populated CssMediaFontSynthesisGuard guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated CssMediaFontSynthesisGuard guard_pct should be 100.0");

  const std::string populated_json =
      prismd::CssMediaFontSynthesisGuardToJson(populated);
  CheckCssMediaFontSynthesisGuardJsonKeys(populated_json);
  const std::string expected_populated_json =
      R"({"prefers_reduced_motion_anchored":true,"font_synthesis_clamped":true,"svg_ctm_quantized":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(
      populated_json == expected_populated_json,
      "populated CssMediaFontSynthesisGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::CssMediaFontSynthesisGuard after_delete =
      prismd::BuildCssMediaFontSynthesisGuard(store);
  CheckCssMediaFontSynthesisGuardInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete CssMediaFontSynthesisGuard total_profiles should be 2");
  Require(
      after_delete.guarded_profiles == 2,
      "after delete CssMediaFontSynthesisGuard guarded_profiles should be 2");
  Require(
      std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
      "after delete CssMediaFontSynthesisGuard guard_pct should remain 100.0");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-cm000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-cm000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-cm000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-cm000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::CssMediaFontSynthesisGuard partial =
      prismd::BuildCssMediaFontSynthesisGuard(partial_store);
  CheckCssMediaFontSynthesisGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL CssMediaFontSynthesisGuard total_profiles should be 3");
  Require(
      partial.guarded_profiles == 2,
      "partial WAL CssMediaFontSynthesisGuard guarded_profiles should be 2");
  Require(
      std::fabs(partial.guard_pct - 66.67) < 1e-9,
      "partial WAL CssMediaFontSynthesisGuard guard_pct should equal 66.67");

  const std::string partial_json =
      prismd::CssMediaFontSynthesisGuardToJson(partial);
  CheckCssMediaFontSynthesisGuardJsonKeys(partial_json);
  const std::string expected_partial_json =
      R"({"prefers_reduced_motion_anchored":true,"font_synthesis_clamped":true,"svg_ctm_quantized":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial CssMediaFontSynthesisGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-cmz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-cmz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::CssMediaFontSynthesisGuard zero_cov =
      prismd::BuildCssMediaFontSynthesisGuard(zero_store);
  CheckCssMediaFontSynthesisGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL CssMediaFontSynthesisGuard total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero WAL CssMediaFontSynthesisGuard guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL CssMediaFontSynthesisGuard guard_pct should be 0.0");

  const std::string zero_json =
      prismd::CssMediaFontSynthesisGuardToJson(zero_cov);
  CheckCssMediaFontSynthesisGuardJsonKeys(zero_json);
  const std::string expected_zero_json =
      R"({"prefers_reduced_motion_anchored":true,"font_synthesis_clamped":true,"svg_ctm_quantized":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero CssMediaFontSynthesisGuardToJson should serialize 0.00");
}

void TestCssMediaFontSynthesisGuardToJsonCustomAndNonFinite() {
  prismd::CssMediaFontSynthesisGuard mixed{};
  mixed.prefers_reduced_motion_anchored = false;
  mixed.font_synthesis_clamped = true;
  mixed.svg_ctm_quantized = false;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_json =
      prismd::CssMediaFontSynthesisGuardToJson(mixed);
  CheckCssMediaFontSynthesisGuardJsonKeys(mixed_json);
  const std::string expected_mixed =
      R"({"prefers_reduced_motion_anchored":false,"font_synthesis_clamped":true,"svg_ctm_quantized":false,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_json == expected_mixed,
          "mixed CssMediaFontSynthesisGuardToJson should serialize all keys");

  prismd::CssMediaFontSynthesisGuard all_false{};
  all_false.prefers_reduced_motion_anchored = false;
  all_false.font_synthesis_clamped = false;
  all_false.svg_ctm_quantized = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;

  const std::string expected_zero =
      R"({"prefers_reduced_motion_anchored":false,"font_synthesis_clamped":false,"svg_ctm_quantized":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";
  const std::string expected_hundred =
      R"({"prefers_reduced_motion_anchored":false,"font_synthesis_clamped":false,"svg_ctm_quantized":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":100.00})";

  all_false.guard_pct = 142.75;
  Require(prismd::CssMediaFontSynthesisGuardToJson(all_false) ==
              expected_hundred,
          "CssMediaFontSynthesisGuardToJson must clamp >100 guard_pct");

  all_false.guard_pct = -12.5;
  Require(prismd::CssMediaFontSynthesisGuardToJson(all_false) == expected_zero,
          "CssMediaFontSynthesisGuardToJson must clamp <0 guard_pct");

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::CssMediaFontSynthesisGuardToJson(all_false) == expected_zero,
          "CssMediaFontSynthesisGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::CssMediaFontSynthesisGuardToJson(all_false) == expected_zero,
          "CssMediaFontSynthesisGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::CssMediaFontSynthesisGuardToJson(all_false) == expected_zero,
          "CssMediaFontSynthesisGuardToJson must clamp -inf guard_pct to 0.00");

  all_false.guard_pct = -0.0;
  Require(
      prismd::CssMediaFontSynthesisGuardToJson(all_false) == expected_zero,
      "CssMediaFontSynthesisGuardToJson must normalize -0.0 guard_pct to 0.00");
}

void TestWebRtcWasmGcAuditEmptyStore() {
  const prismd::WebRtcWasmGcAudit defaults{};
  CheckWebRtcWasmGcAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default WebRtcWasmGcAudit total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default WebRtcWasmGcAudit audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default WebRtcWasmGcAudit audit_pct should be 100.0");

  ScopedTempDir temp_dir("webrtc_wasm_gc_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::WebRtcWasmGcAudit report =
      prismd::BuildWebRtcWasmGcAudit(store);
  CheckWebRtcWasmGcAuditInvariants(report);

  Require(report.total_profiles == 0,
          "empty store WebRtcWasmGcAudit total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store WebRtcWasmGcAudit audited_profiles should be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store WebRtcWasmGcAudit audit_pct should be 100.0");

  const std::string json = prismd::WebRtcWasmGcAuditToJson(report);
  CheckWebRtcWasmGcAuditJsonKeys(json);
  Require(json == report.ToJson(),
          "WebRtcWasmGcAuditToJson must match report.ToJson()");
  const std::string expected_json =
      R"({"webrtc_encoded_transform_coarsened":true,"wasm_gc_timing_clamped":true,"webaudio_hrtf_anchored":true,"intl_display_names_anchored":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(json == expected_json,
          "empty WebRtcWasmGcAuditToJson should match canonical JSON");
}

void TestWebRtcWasmGcAuditPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("webrtc_wasm_gc_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebRtcWasmAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "WebRtcWasmBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "WebRtcWasmGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::WebRtcWasmGcAudit populated =
      prismd::BuildWebRtcWasmGcAudit(store);
  CheckWebRtcWasmGcAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated WebRtcWasmGcAudit total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "populated WebRtcWasmGcAudit audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated WebRtcWasmGcAudit audit_pct should be 100.0");

  const std::string populated_json =
      prismd::WebRtcWasmGcAuditToJson(populated);
  CheckWebRtcWasmGcAuditJsonKeys(populated_json);
  const std::string expected_populated_json =
      R"({"webrtc_encoded_transform_coarsened":true,"wasm_gc_timing_clamped":true,"webaudio_hrtf_anchored":true,"intl_display_names_anchored":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated WebRtcWasmGcAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WebRtcWasmGcAudit after_delete =
      prismd::BuildWebRtcWasmGcAudit(store);
  CheckWebRtcWasmGcAuditInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete WebRtcWasmGcAudit total_profiles should be 2");
  Require(after_delete.audited_profiles == 2,
          "after delete WebRtcWasmGcAudit audited_profiles should be 2");
  Require(std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
          "after delete WebRtcWasmGcAudit audit_pct should remain 100.0");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-ww000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-ww000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-ww000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-ww000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::WebRtcWasmGcAudit partial =
      prismd::BuildWebRtcWasmGcAudit(partial_store);
  CheckWebRtcWasmGcAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL WebRtcWasmGcAudit total_profiles should be 3");
  Require(partial.audited_profiles == 2,
          "partial WAL WebRtcWasmGcAudit audited_profiles should be 2");
  Require(std::fabs(partial.audit_pct - 66.67) < 1e-9,
          "partial WAL WebRtcWasmGcAudit audit_pct should equal 66.67");

  const std::string partial_json = prismd::WebRtcWasmGcAuditToJson(partial);
  CheckWebRtcWasmGcAuditJsonKeys(partial_json);
  const std::string expected_partial_json =
      R"({"webrtc_encoded_transform_coarsened":true,"wasm_gc_timing_clamped":true,"webaudio_hrtf_anchored":true,"intl_display_names_anchored":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial WebRtcWasmGcAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-wwz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-wwz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::WebRtcWasmGcAudit zero_cov =
      prismd::BuildWebRtcWasmGcAudit(zero_store);
  CheckWebRtcWasmGcAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL WebRtcWasmGcAudit total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero WAL WebRtcWasmGcAudit audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL WebRtcWasmGcAudit audit_pct should be 0.0");

  const std::string zero_json = prismd::WebRtcWasmGcAuditToJson(zero_cov);
  CheckWebRtcWasmGcAuditJsonKeys(zero_json);
  const std::string expected_zero_json =
      R"({"webrtc_encoded_transform_coarsened":true,"wasm_gc_timing_clamped":true,"webaudio_hrtf_anchored":true,"intl_display_names_anchored":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero WebRtcWasmGcAuditToJson should serialize 0.00");
}

void TestWebRtcWasmGcAuditToJsonCustomAndNonFinite() {
  prismd::WebRtcWasmGcAudit mixed{};
  mixed.webrtc_encoded_transform_coarsened = false;
  mixed.wasm_gc_timing_clamped = true;
  mixed.webaudio_hrtf_anchored = false;
  mixed.intl_display_names_anchored = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_json = prismd::WebRtcWasmGcAuditToJson(mixed);
  CheckWebRtcWasmGcAuditJsonKeys(mixed_json);
  const std::string expected_mixed =
      R"({"webrtc_encoded_transform_coarsened":false,"wasm_gc_timing_clamped":true,"webaudio_hrtf_anchored":false,"intl_display_names_anchored":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_json == expected_mixed,
          "mixed WebRtcWasmGcAuditToJson should serialize all keys");

  prismd::WebRtcWasmGcAudit all_false{};
  all_false.webrtc_encoded_transform_coarsened = false;
  all_false.wasm_gc_timing_clamped = false;
  all_false.webaudio_hrtf_anchored = false;
  all_false.intl_display_names_anchored = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;

  const std::string expected_zero =
      R"({"webrtc_encoded_transform_coarsened":false,"wasm_gc_timing_clamped":false,"webaudio_hrtf_anchored":false,"intl_display_names_anchored":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";
  const std::string expected_hundred =
      R"({"webrtc_encoded_transform_coarsened":false,"wasm_gc_timing_clamped":false,"webaudio_hrtf_anchored":false,"intl_display_names_anchored":false,"total_profiles":4,"audited_profiles":1,"audit_pct":100.00})";

  all_false.audit_pct = 150.25;
  Require(prismd::WebRtcWasmGcAuditToJson(all_false) == expected_hundred,
          "WebRtcWasmGcAuditToJson must clamp >100 audit_pct");

  all_false.audit_pct = -5.5;
  Require(prismd::WebRtcWasmGcAuditToJson(all_false) == expected_zero,
          "WebRtcWasmGcAuditToJson must clamp <0 audit_pct");

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::WebRtcWasmGcAuditToJson(all_false) == expected_zero,
          "WebRtcWasmGcAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(prismd::WebRtcWasmGcAuditToJson(all_false) == expected_zero,
          "WebRtcWasmGcAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::WebRtcWasmGcAuditToJson(all_false) == expected_zero,
          "WebRtcWasmGcAuditToJson must clamp -inf audit_pct to 0.00");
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

  const prismd::CssMediaFontSynthesisGuard css_base =
      prismd::BuildCssMediaFontSynthesisGuard(store);
  const std::string css_json_base =
      prismd::CssMediaFontSynthesisGuardToJson(css_base);
  CheckCssMediaFontSynthesisGuardInvariants(css_base);
  CheckCssMediaFontSynthesisGuardJsonKeys(css_json_base);

  const prismd::WebRtcWasmGcAudit webrtc_base =
      prismd::BuildWebRtcWasmGcAudit(store);
  const std::string webrtc_json_base =
      prismd::WebRtcWasmGcAuditToJson(webrtc_base);
  CheckWebRtcWasmGcAuditInvariants(webrtc_base);
  CheckWebRtcWasmGcAuditJsonKeys(webrtc_json_base);

  for (int i = 0; i < 5; ++i) {
    const prismd::CssMediaFontSynthesisGuard css_rep =
        prismd::BuildCssMediaFontSynthesisGuard(store);
    CheckCssMediaFontSynthesisGuardInvariants(css_rep);
    Require(css_rep.prefers_reduced_motion_anchored ==
                css_base.prefers_reduced_motion_anchored,
            "repeated CssMediaFontSynthesisGuard prefers_reduced_motion_anchored must be deterministic");
    Require(css_rep.font_synthesis_clamped == css_base.font_synthesis_clamped,
            "repeated CssMediaFontSynthesisGuard font_synthesis_clamped must be deterministic");
    Require(css_rep.svg_ctm_quantized == css_base.svg_ctm_quantized,
            "repeated CssMediaFontSynthesisGuard svg_ctm_quantized must be deterministic");
    Require(css_rep.total_profiles == css_base.total_profiles,
            "repeated CssMediaFontSynthesisGuard total_profiles must be deterministic");
    Require(css_rep.guarded_profiles == css_base.guarded_profiles,
            "repeated CssMediaFontSynthesisGuard guarded_profiles must be deterministic");
    Require(std::fabs(css_rep.guard_pct - css_base.guard_pct) < 1e-9,
            "repeated CssMediaFontSynthesisGuard guard_pct must be deterministic");
    Require(prismd::CssMediaFontSynthesisGuardToJson(css_rep) == css_json_base,
            "repeated CssMediaFontSynthesisGuardToJson must be byte-for-byte deterministic");

    const prismd::WebRtcWasmGcAudit webrtc_rep =
        prismd::BuildWebRtcWasmGcAudit(store);
    CheckWebRtcWasmGcAuditInvariants(webrtc_rep);
    Require(webrtc_rep.webrtc_encoded_transform_coarsened ==
                webrtc_base.webrtc_encoded_transform_coarsened,
            "repeated WebRtcWasmGcAudit webrtc_encoded_transform_coarsened must be deterministic");
    Require(webrtc_rep.wasm_gc_timing_clamped ==
                webrtc_base.wasm_gc_timing_clamped,
            "repeated WebRtcWasmGcAudit wasm_gc_timing_clamped must be deterministic");
    Require(webrtc_rep.webaudio_hrtf_anchored ==
                webrtc_base.webaudio_hrtf_anchored,
            "repeated WebRtcWasmGcAudit webaudio_hrtf_anchored must be deterministic");
    Require(webrtc_rep.intl_display_names_anchored ==
                webrtc_base.intl_display_names_anchored,
            "repeated WebRtcWasmGcAudit intl_display_names_anchored must be deterministic");
    Require(webrtc_rep.total_profiles == webrtc_base.total_profiles,
            "repeated WebRtcWasmGcAudit total_profiles must be deterministic");
    Require(webrtc_rep.audited_profiles == webrtc_base.audited_profiles,
            "repeated WebRtcWasmGcAudit audited_profiles must be deterministic");
    Require(std::fabs(webrtc_rep.audit_pct - webrtc_base.audit_pct) < 1e-9,
            "repeated WebRtcWasmGcAudit audit_pct must be deterministic");
    Require(prismd::WebRtcWasmGcAuditToJson(webrtc_rep) == webrtc_json_base,
            "repeated WebRtcWasmGcAuditToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestCssMediaFontSynthesisGuardEmptyStore();
  TestCssMediaFontSynthesisGuardPopulatedAndCoverageMath();
  TestCssMediaFontSynthesisGuardToJsonCustomAndNonFinite();

  TestWebRtcWasmGcAuditEmptyStore();
  TestWebRtcWasmGcAuditPopulatedAndCoverageMath();
  TestWebRtcWasmGcAuditToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_wave22_23_privacy_guards","status":"PASS"})"
      << "\n";
  return 0;
}
