// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile WebGPU Storage Alignment Guard
// Inspector and Bundled COLRv1 Color Font Palette Isolation Audit Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "fonts_colr_palette_audit.h"
#include "profile_store.h"
#include "webgpu_storage_alignment_guard.h"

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

struct ScopedWorkDir {
  std::filesystem::path path;

  explicit ScopedWorkDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::current_path() /
           (".prismd_webgpu_align_colr_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedWorkDir() {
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

void CheckWebGpuStorageAlignmentGuardInvariants(
    const prismd::WebGpuStorageAlignmentGuardReport& report) {
  Require(report.storage_buffer_alignment_tiered,
          "invariant: storage_buffer_alignment_tiered must be true");
  Require(report.uniform_buffer_alignment_anchored,
          "invariant: uniform_buffer_alignment_anchored must be true");
  Require(report.bind_group_layout_masked,
          "invariant: bind_group_layout_masked must be true");
  Require(report.dynamic_offset_granularity_fixed,
          "invariant: dynamic_offset_granularity_fixed must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckWebGpuStorageAlignmentGuardJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "WebGpuStorageAlignmentGuardReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "WebGpuStorageAlignmentGuardReport JSON must contain no raw control "
      "bytes");
  RequireNoNonFiniteTokens(
      json,
      "WebGpuStorageAlignmentGuardReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "storage_buffer_alignment_tiered",
                        "missing storage_buffer_alignment_tiered key");
  RequireJsonKeyPresent(json, "uniform_buffer_alignment_anchored",
                        "missing uniform_buffer_alignment_anchored key");
  RequireJsonKeyPresent(json, "bind_group_layout_masked",
                        "missing bind_group_layout_masked key");
  RequireJsonKeyPresent(json, "dynamic_offset_granularity_fixed",
                        "missing dynamic_offset_granularity_fixed key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "guarded_profiles",
                        "missing guarded_profiles key");
  RequireJsonKeyPresent(json, "guard_pct", "missing guard_pct key");
}

void CheckFontsColrPaletteAuditInvariants(
    const prismd::FontsColrPaletteAuditReport& report) {
  Require(report.colr_v1_palette_clamped,
          "invariant: colr_v1_palette_clamped must be true");
  Require(report.os_emoji_font_isolated,
          "invariant: os_emoji_font_isolated must be true");
  Require(report.bundled_font_registry_active,
          "invariant: bundled_font_registry_active must be true");
  Require(report.fallback_family_canonicalized,
          "invariant: fallback_family_canonicalized must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckFontsColrPaletteAuditJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "FontsColrPaletteAuditReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "FontsColrPaletteAuditReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "FontsColrPaletteAuditReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "colr_v1_palette_clamped",
                        "missing colr_v1_palette_clamped key");
  RequireJsonKeyPresent(json, "os_emoji_font_isolated",
                        "missing os_emoji_font_isolated key");
  RequireJsonKeyPresent(json, "bundled_font_registry_active",
                        "missing bundled_font_registry_active key");
  RequireJsonKeyPresent(json, "fallback_family_canonicalized",
                        "missing fallback_family_canonicalized key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "audited_profiles",
                        "missing audited_profiles key");
  RequireJsonKeyPresent(json, "audit_pct", "missing audit_pct key");
}

void TestWebGpuStorageAlignmentGuardEmptyStore() {
  const prismd::WebGpuStorageAlignmentGuardReport defaults{};
  CheckWebGpuStorageAlignmentGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default WebGpuStorageAlignmentGuardReport total_profiles should "
          "be 0");
  Require(defaults.guarded_profiles == 0,
          "default WebGpuStorageAlignmentGuardReport guarded_profiles should "
          "be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default WebGpuStorageAlignmentGuardReport guard_pct should be "
          "100.0");

  ScopedWorkDir work_dir("webgpu_align_empty");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::WebGpuStorageAlignmentGuardReport report =
      prismd::BuildWebGpuStorageAlignmentGuard(store);
  CheckWebGpuStorageAlignmentGuardInvariants(report);
  Require(report.total_profiles == 0,
          "empty store WebGpuStorageAlignmentGuardReport total_profiles "
          "should be 0");
  Require(report.guarded_profiles == 0,
          "empty store WebGpuStorageAlignmentGuardReport guarded_profiles "
          "should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store WebGpuStorageAlignmentGuardReport guard_pct should be "
          "100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json =
      prismd::WebGpuStorageAlignmentGuardToJson(report);
  CheckWebGpuStorageAlignmentGuardJsonKeys(member_json);
  Require(member_json == helper_json,
          "WebGpuStorageAlignmentGuardToJson must match report.ToJson() on "
          "empty store");
  const std::string expected_json =
      R"({"storage_buffer_alignment_tiered":true,"uniform_buffer_alignment_anchored":true,"bind_group_layout_masked":true,"dynamic_offset_granularity_fixed":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(helper_json == expected_json,
          "empty WebGpuStorageAlignmentGuardToJson should match canonical "
          "JSON");
}

void TestWebGpuStorageAlignmentGuardPopulatedAndCoverageMath() {
  ScopedWorkDir work_dir("webgpu_align_populated");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "AlignAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("AlignBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("AlignGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::WebGpuStorageAlignmentGuardReport populated =
      prismd::BuildWebGpuStorageAlignmentGuard(store);
  CheckWebGpuStorageAlignmentGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated WebGpuStorageAlignmentGuardReport total_profiles should "
          "be 3");
  Require(populated.guarded_profiles == 3,
          "populated WebGpuStorageAlignmentGuardReport guarded_profiles should "
          "be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated WebGpuStorageAlignmentGuardReport guard_pct should be "
          "100.0");

  const std::string populated_json =
      prismd::WebGpuStorageAlignmentGuardToJson(populated);
  CheckWebGpuStorageAlignmentGuardJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated WebGpuStorageAlignmentGuardToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"storage_buffer_alignment_tiered":true,"uniform_buffer_alignment_anchored":true,"bind_group_layout_masked":true,"dynamic_offset_granularity_fixed":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated WebGpuStorageAlignmentGuardToJson should match canonical "
          "JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WebGpuStorageAlignmentGuardReport after_delete =
      prismd::BuildWebGpuStorageAlignmentGuard(store);
  CheckWebGpuStorageAlignmentGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete WebGpuStorageAlignmentGuardReport total_profiles "
          "should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete WebGpuStorageAlignmentGuardReport guarded_profiles "
          "should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete WebGpuStorageAlignmentGuardReport guard_pct should "
          "remain 100.0");
  Require(prismd::WebGpuStorageAlignmentGuardToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete WebGpuStorageAlignmentGuardToJson must match ToJson()");

  const std::filesystem::path partial_dir = work_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-al000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-al000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-al000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-al000004\tArchivedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::WebGpuStorageAlignmentGuardReport partial =
      prismd::BuildWebGpuStorageAlignmentGuard(partial_store);
  CheckWebGpuStorageAlignmentGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL WebGpuStorageAlignmentGuardReport total_profiles should "
          "be 3");
  Require(partial.guarded_profiles == 2,
          "partial WAL WebGpuStorageAlignmentGuardReport guarded_profiles "
          "should be 2");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL WebGpuStorageAlignmentGuardReport guard_pct should "
          "equal 66.67");

  const std::string partial_json =
      prismd::WebGpuStorageAlignmentGuardToJson(partial);
  CheckWebGpuStorageAlignmentGuardJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial WebGpuStorageAlignmentGuardToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"storage_buffer_alignment_tiered":true,"uniform_buffer_alignment_anchored":true,"bind_group_layout_masked":true,"dynamic_offset_granularity_fixed":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial WebGpuStorageAlignmentGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = work_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-alz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-alz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::WebGpuStorageAlignmentGuardReport zero_cov =
      prismd::BuildWebGpuStorageAlignmentGuard(zero_store);
  CheckWebGpuStorageAlignmentGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL WebGpuStorageAlignmentGuardReport total_profiles should "
          "be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero WAL WebGpuStorageAlignmentGuardReport guarded_profiles should "
          "be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL WebGpuStorageAlignmentGuardReport guard_pct should be 0.0");

  const std::string zero_json =
      prismd::WebGpuStorageAlignmentGuardToJson(zero_cov);
  CheckWebGpuStorageAlignmentGuardJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero WebGpuStorageAlignmentGuardToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"storage_buffer_alignment_tiered":true,"uniform_buffer_alignment_anchored":true,"bind_group_layout_masked":true,"dynamic_offset_granularity_fixed":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero WebGpuStorageAlignmentGuardToJson should serialize 0.00");

  const std::filesystem::path all_deleted_dir = work_dir.path / "deleted_wal";
  WriteProfilesWal(
      all_deleted_dir,
      "prof-ald00001\tArchivedA\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t1\n"
      "prof-ald00002\tArchivedB\t\tgecko\t2026-12-09T00:00:01Z\t1\n");
  prismd::ProfileStore all_deleted_store(all_deleted_dir);

  const prismd::WebGpuStorageAlignmentGuardReport all_deleted =
      prismd::BuildWebGpuStorageAlignmentGuard(all_deleted_store);
  CheckWebGpuStorageAlignmentGuardInvariants(all_deleted);
  Require(all_deleted.total_profiles == 0,
          "all-deleted WAL WebGpuStorageAlignmentGuardReport total_profiles "
          "should be 0");
  Require(all_deleted.guarded_profiles == 0,
          "all-deleted WAL WebGpuStorageAlignmentGuardReport guarded_profiles "
          "should be 0");
  Require(std::fabs(all_deleted.guard_pct - 100.0) < 1e-9,
          "all-deleted WAL WebGpuStorageAlignmentGuardReport guard_pct should "
          "be 100.0");
  CheckWebGpuStorageAlignmentGuardJsonKeys(all_deleted.ToJson());
}

void TestWebGpuStorageAlignmentGuardToJsonParityAndNonFinite() {
  prismd::WebGpuStorageAlignmentGuardReport mixed{};
  mixed.storage_buffer_alignment_tiered = false;
  mixed.uniform_buffer_alignment_anchored = true;
  mixed.bind_group_layout_masked = false;
  mixed.dynamic_offset_granularity_fixed = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper =
      prismd::WebGpuStorageAlignmentGuardToJson(mixed);
  CheckWebGpuStorageAlignmentGuardJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed WebGpuStorageAlignmentGuardToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"storage_buffer_alignment_tiered":false,"uniform_buffer_alignment_anchored":true,"bind_group_layout_masked":false,"dynamic_offset_granularity_fixed":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed WebGpuStorageAlignmentGuardToJson should serialize all keys");

  prismd::WebGpuStorageAlignmentGuardReport all_false{};
  all_false.storage_buffer_alignment_tiered = false;
  all_false.uniform_buffer_alignment_anchored = false;
  all_false.bind_group_layout_masked = false;
  all_false.dynamic_offset_granularity_fixed = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;

  const std::string expected_zero =
      R"({"storage_buffer_alignment_tiered":false,"uniform_buffer_alignment_anchored":false,"bind_group_layout_masked":false,"dynamic_offset_granularity_fixed":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";
  const std::string expected_hundred =
      R"({"storage_buffer_alignment_tiered":false,"uniform_buffer_alignment_anchored":false,"bind_group_layout_masked":false,"dynamic_offset_granularity_fixed":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":100.00})";

  all_false.guard_pct = 142.75;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::WebGpuStorageAlignmentGuardToJson(all_false) ==
                  expected_hundred,
          "WebGpuStorageAlignmentGuardToJson must clamp >100 guard_pct");

  all_false.guard_pct = -12.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuStorageAlignmentGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuStorageAlignmentGuardToJson must clamp <0 guard_pct");

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuStorageAlignmentGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuStorageAlignmentGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuStorageAlignmentGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuStorageAlignmentGuardToJson must clamp +inf guard_pct to "
          "0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuStorageAlignmentGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuStorageAlignmentGuardToJson must clamp -inf guard_pct to "
          "0.00");

  all_false.guard_pct = -0.0;
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuStorageAlignmentGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuStorageAlignmentGuardToJson must normalize -0.0 guard_pct to "
          "0.00");
}

void TestFontsColrPaletteAuditEmptyStore() {
  const prismd::FontsColrPaletteAuditReport defaults{};
  CheckFontsColrPaletteAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default FontsColrPaletteAuditReport total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default FontsColrPaletteAuditReport audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default FontsColrPaletteAuditReport audit_pct should be 100.0");

  ScopedWorkDir work_dir("fonts_colr_empty");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::FontsColrPaletteAuditReport report =
      prismd::BuildFontsColrPaletteAudit(store);
  CheckFontsColrPaletteAuditInvariants(report);
  Require(report.total_profiles == 0,
          "empty store FontsColrPaletteAuditReport total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store FontsColrPaletteAuditReport audited_profiles should "
          "be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store FontsColrPaletteAuditReport audit_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::FontsColrPaletteAuditToJson(report);
  CheckFontsColrPaletteAuditJsonKeys(member_json);
  Require(member_json == helper_json,
          "FontsColrPaletteAuditToJson must match report.ToJson() on empty "
          "store");
  const std::string expected_json =
      R"({"colr_v1_palette_clamped":true,"os_emoji_font_isolated":true,"bundled_font_registry_active":true,"fallback_family_canonicalized":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(helper_json == expected_json,
          "empty FontsColrPaletteAuditToJson should match canonical JSON");
}

void TestFontsColrPaletteAuditPopulatedAndCoverageMath() {
  ScopedWorkDir work_dir("fonts_colr_populated");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "ColrAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("ColrBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("ColrGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::FontsColrPaletteAuditReport populated =
      prismd::BuildFontsColrPaletteAudit(store);
  CheckFontsColrPaletteAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated FontsColrPaletteAuditReport total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "populated FontsColrPaletteAuditReport audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated FontsColrPaletteAuditReport audit_pct should be 100.0");

  const std::string populated_json =
      prismd::FontsColrPaletteAuditToJson(populated);
  CheckFontsColrPaletteAuditJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated FontsColrPaletteAuditToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"colr_v1_palette_clamped":true,"os_emoji_font_isolated":true,"bundled_font_registry_active":true,"fallback_family_canonicalized":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated FontsColrPaletteAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::FontsColrPaletteAuditReport after_delete =
      prismd::BuildFontsColrPaletteAudit(store);
  CheckFontsColrPaletteAuditInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete FontsColrPaletteAuditReport total_profiles should be 2");
  Require(
      after_delete.audited_profiles == 2,
      "after delete FontsColrPaletteAuditReport audited_profiles should be 2");
  Require(
      std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
      "after delete FontsColrPaletteAuditReport audit_pct should be 100.0");
  Require(prismd::FontsColrPaletteAuditToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete FontsColrPaletteAuditToJson must match ToJson()");

  const std::filesystem::path partial_dir = work_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-cl000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-cl000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-cl000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-cl000004\tArchivedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::FontsColrPaletteAuditReport partial =
      prismd::BuildFontsColrPaletteAudit(partial_store);
  CheckFontsColrPaletteAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL FontsColrPaletteAuditReport total_profiles should be 3");
  Require(
      partial.audited_profiles == 2,
      "partial WAL FontsColrPaletteAuditReport audited_profiles should be 2");
  Require(std::fabs(partial.audit_pct - 66.67) < 1e-9,
          "partial WAL FontsColrPaletteAuditReport audit_pct should equal "
          "66.67");

  const std::string partial_json = prismd::FontsColrPaletteAuditToJson(partial);
  CheckFontsColrPaletteAuditJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial FontsColrPaletteAuditToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"colr_v1_palette_clamped":true,"os_emoji_font_isolated":true,"bundled_font_registry_active":true,"fallback_family_canonicalized":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial FontsColrPaletteAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = work_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-clz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-clz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::FontsColrPaletteAuditReport zero_cov =
      prismd::BuildFontsColrPaletteAudit(zero_store);
  CheckFontsColrPaletteAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL FontsColrPaletteAuditReport total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero WAL FontsColrPaletteAuditReport audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL FontsColrPaletteAuditReport audit_pct should be 0.0");

  const std::string zero_json = prismd::FontsColrPaletteAuditToJson(zero_cov);
  CheckFontsColrPaletteAuditJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero FontsColrPaletteAuditToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"colr_v1_palette_clamped":true,"os_emoji_font_isolated":true,"bundled_font_registry_active":true,"fallback_family_canonicalized":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero FontsColrPaletteAuditToJson should serialize 0.00");

  const std::filesystem::path all_deleted_dir = work_dir.path / "deleted_wal";
  WriteProfilesWal(
      all_deleted_dir,
      "prof-cld00001\tArchivedA\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t1\n"
      "prof-cld00002\tArchivedB\t\tgecko\t2026-12-09T00:00:01Z\t1\n");
  prismd::ProfileStore all_deleted_store(all_deleted_dir);

  const prismd::FontsColrPaletteAuditReport all_deleted =
      prismd::BuildFontsColrPaletteAudit(all_deleted_store);
  CheckFontsColrPaletteAuditInvariants(all_deleted);
  Require(
      all_deleted.total_profiles == 0,
      "all-deleted WAL FontsColrPaletteAuditReport total_profiles should be 0");
  Require(all_deleted.audited_profiles == 0,
          "all-deleted WAL FontsColrPaletteAuditReport audited_profiles should "
          "be 0");
  Require(std::fabs(all_deleted.audit_pct - 100.0) < 1e-9,
          "all-deleted WAL FontsColrPaletteAuditReport audit_pct should be "
          "100.0");
  CheckFontsColrPaletteAuditJsonKeys(all_deleted.ToJson());
}

void TestFontsColrPaletteAuditToJsonParityAndNonFinite() {
  prismd::FontsColrPaletteAuditReport mixed{};
  mixed.colr_v1_palette_clamped = false;
  mixed.os_emoji_font_isolated = true;
  mixed.bundled_font_registry_active = false;
  mixed.fallback_family_canonicalized = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::FontsColrPaletteAuditToJson(mixed);
  CheckFontsColrPaletteAuditJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed FontsColrPaletteAuditToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"colr_v1_palette_clamped":false,"os_emoji_font_isolated":true,"bundled_font_registry_active":false,"fallback_family_canonicalized":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed FontsColrPaletteAuditToJson should serialize all keys");

  prismd::FontsColrPaletteAuditReport all_false{};
  all_false.colr_v1_palette_clamped = false;
  all_false.os_emoji_font_isolated = false;
  all_false.bundled_font_registry_active = false;
  all_false.fallback_family_canonicalized = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;

  const std::string expected_zero =
      R"({"colr_v1_palette_clamped":false,"os_emoji_font_isolated":false,"bundled_font_registry_active":false,"fallback_family_canonicalized":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";
  const std::string expected_hundred =
      R"({"colr_v1_palette_clamped":false,"os_emoji_font_isolated":false,"bundled_font_registry_active":false,"fallback_family_canonicalized":false,"total_profiles":4,"audited_profiles":1,"audit_pct":100.00})";

  all_false.audit_pct = 150.25;
  Require(
      all_false.ToJson() == expected_hundred &&
          prismd::FontsColrPaletteAuditToJson(all_false) == expected_hundred,
      "FontsColrPaletteAuditToJson must clamp >100 audit_pct");

  all_false.audit_pct = -5.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::FontsColrPaletteAuditToJson(all_false) == expected_zero,
          "FontsColrPaletteAuditToJson must clamp <0 audit_pct");

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::FontsColrPaletteAuditToJson(all_false) == expected_zero,
          "FontsColrPaletteAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::FontsColrPaletteAuditToJson(all_false) == expected_zero,
          "FontsColrPaletteAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::FontsColrPaletteAuditToJson(all_false) == expected_zero,
          "FontsColrPaletteAuditToJson must clamp -inf audit_pct to 0.00");
}

void TestDeterminismAcrossRepeatedCalls() {
  ScopedWorkDir work_dir("determinism");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("DetBeta", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("DetGamma", "real-ubuntu24-rtx4060-de", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "determinism test profile ids should be non-empty");
  Require(store.DeleteProfile(p2.id),
          "determinism test DeleteProfile should succeed for p2");

  const prismd::WebGpuStorageAlignmentGuardReport align_base =
      prismd::BuildWebGpuStorageAlignmentGuard(store);
  const std::string align_json_base =
      prismd::WebGpuStorageAlignmentGuardToJson(align_base);
  CheckWebGpuStorageAlignmentGuardInvariants(align_base);
  CheckWebGpuStorageAlignmentGuardJsonKeys(align_json_base);
  Require(align_base.ToJson() == align_json_base,
          "align_base ToJson() and helper must match");

  const prismd::FontsColrPaletteAuditReport colr_base =
      prismd::BuildFontsColrPaletteAudit(store);
  const std::string colr_json_base =
      prismd::FontsColrPaletteAuditToJson(colr_base);
  CheckFontsColrPaletteAuditInvariants(colr_base);
  CheckFontsColrPaletteAuditJsonKeys(colr_json_base);
  Require(colr_base.ToJson() == colr_json_base,
          "colr_base ToJson() and helper must match");

  for (int i = 0; i < 5; ++i) {
    const prismd::WebGpuStorageAlignmentGuardReport align_rep =
        prismd::BuildWebGpuStorageAlignmentGuard(store);
    CheckWebGpuStorageAlignmentGuardInvariants(align_rep);
    Require(align_rep.storage_buffer_alignment_tiered ==
                align_base.storage_buffer_alignment_tiered,
            "repeated WebGpuStorageAlignmentGuardReport "
            "storage_buffer_alignment_tiered must be deterministic");
    Require(align_rep.uniform_buffer_alignment_anchored ==
                align_base.uniform_buffer_alignment_anchored,
            "repeated WebGpuStorageAlignmentGuardReport "
            "uniform_buffer_alignment_anchored must be deterministic");
    Require(align_rep.bind_group_layout_masked ==
                align_base.bind_group_layout_masked,
            "repeated WebGpuStorageAlignmentGuardReport "
            "bind_group_layout_masked must be deterministic");
    Require(align_rep.dynamic_offset_granularity_fixed ==
                align_base.dynamic_offset_granularity_fixed,
            "repeated WebGpuStorageAlignmentGuardReport "
            "dynamic_offset_granularity_fixed must be deterministic");
    Require(align_rep.total_profiles == align_base.total_profiles,
            "repeated WebGpuStorageAlignmentGuardReport total_profiles must be "
            "deterministic");
    Require(align_rep.guarded_profiles == align_base.guarded_profiles,
            "repeated WebGpuStorageAlignmentGuardReport guarded_profiles must "
            "be deterministic");
    Require(std::fabs(align_rep.guard_pct - align_base.guard_pct) < 1e-9,
            "repeated WebGpuStorageAlignmentGuardReport guard_pct must be "
            "deterministic");
    Require(align_rep.ToJson() == align_json_base &&
                prismd::WebGpuStorageAlignmentGuardToJson(align_rep) ==
                    align_json_base,
            "repeated WebGpuStorageAlignmentGuardReport JSON must be "
            "byte-for-byte deterministic");

    const prismd::FontsColrPaletteAuditReport colr_rep =
        prismd::BuildFontsColrPaletteAudit(store);
    CheckFontsColrPaletteAuditInvariants(colr_rep);
    Require(colr_rep.colr_v1_palette_clamped ==
                colr_base.colr_v1_palette_clamped,
            "repeated FontsColrPaletteAuditReport colr_v1_palette_clamped must "
            "be deterministic");
    Require(
        colr_rep.os_emoji_font_isolated == colr_base.os_emoji_font_isolated,
        "repeated FontsColrPaletteAuditReport os_emoji_font_isolated must be "
        "deterministic");
    Require(colr_rep.bundled_font_registry_active ==
                colr_base.bundled_font_registry_active,
            "repeated FontsColrPaletteAuditReport bundled_font_registry_active "
            "must be deterministic");
    Require(colr_rep.fallback_family_canonicalized ==
                colr_base.fallback_family_canonicalized,
            "repeated FontsColrPaletteAuditReport "
            "fallback_family_canonicalized must be deterministic");
    Require(colr_rep.total_profiles == colr_base.total_profiles,
            "repeated FontsColrPaletteAuditReport total_profiles must be "
            "deterministic");
    Require(colr_rep.audited_profiles == colr_base.audited_profiles,
            "repeated FontsColrPaletteAuditReport audited_profiles must be "
            "deterministic");
    Require(std::fabs(colr_rep.audit_pct - colr_base.audit_pct) < 1e-9,
            "repeated FontsColrPaletteAuditReport audit_pct must be "
            "deterministic");
    Require(colr_rep.ToJson() == colr_json_base &&
                prismd::FontsColrPaletteAuditToJson(colr_rep) == colr_json_base,
            "repeated FontsColrPaletteAuditReport JSON must be byte-for-byte "
            "deterministic");
  }
}

}  // namespace

int main() {
  TestWebGpuStorageAlignmentGuardEmptyStore();
  TestWebGpuStorageAlignmentGuardPopulatedAndCoverageMath();
  TestWebGpuStorageAlignmentGuardToJsonParityAndNonFinite();

  TestFontsColrPaletteAuditEmptyStore();
  TestFontsColrPaletteAuditPopulatedAndCoverageMath();
  TestFontsColrPaletteAuditToJsonParityAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_webgpu_alignment_and_colr_palette_guards","status":"PASS"})"
      << "\n";
  return 0;
}
