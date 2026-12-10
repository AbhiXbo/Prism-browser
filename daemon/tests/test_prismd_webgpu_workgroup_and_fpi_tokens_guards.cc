// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile WebGPU Workgroup Isolation Guard
// Inspector and First-Party Isolation Tokens & Web Locks Audit Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "fpi_tokens_locks_audit.h"
#include "profile_store.h"
#include "webgpu_workgroup_isolation_guard.h"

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
           (".prismd_webgpu_fpi_test_" + suffix + "_" + std::to_string(now));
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

void CheckWebGpuWorkgroupIsolationGuardInvariants(
    const prismd::WebGpuWorkgroupIsolationGuardReport& report) {
  Require(report.workgroup_storage_bucketed,
          "invariant: workgroup_storage_bucketed must be true");
  Require(report.buffer_map_async_coarsened,
          "invariant: buffer_map_async_coarsened must be true");
  Require(report.adapter_feature_tier_masked,
          "invariant: adapter_feature_tier_masked must be true");
  Require(report.shader_uniform_vectors_clamped,
          "invariant: shader_uniform_vectors_clamped must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckWebGpuWorkgroupIsolationGuardJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "WebGpuWorkgroupIsolationGuardReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "WebGpuWorkgroupIsolationGuardReport JSON must contain no raw control "
      "bytes");
  RequireNoNonFiniteTokens(
      json,
      "WebGpuWorkgroupIsolationGuardReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "workgroup_storage_bucketed",
                        "missing workgroup_storage_bucketed key");
  RequireJsonKeyPresent(json, "buffer_map_async_coarsened",
                        "missing buffer_map_async_coarsened key");
  RequireJsonKeyPresent(json, "adapter_feature_tier_masked",
                        "missing adapter_feature_tier_masked key");
  RequireJsonKeyPresent(json, "shader_uniform_vectors_clamped",
                        "missing shader_uniform_vectors_clamped key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "guarded_profiles",
                        "missing guarded_profiles key");
  RequireJsonKeyPresent(json, "guard_pct", "missing guard_pct key");
}

void CheckFpiTokensLocksAuditInvariants(
    const prismd::FpiTokensLocksAuditReport& report) {
  Require(report.private_state_tokens_partitioned,
          "invariant: private_state_tokens_partitioned must be true");
  Require(report.topics_api_epoch_isolated,
          "invariant: topics_api_epoch_isolated must be true");
  Require(report.web_locks_storage_keyed,
          "invariant: web_locks_storage_keyed must be true");
  Require(report.fedcm_signin_status_partitioned,
          "invariant: fedcm_signin_status_partitioned must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckFpiTokensLocksAuditJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "FpiTokensLocksAuditReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "FpiTokensLocksAuditReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "FpiTokensLocksAuditReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "private_state_tokens_partitioned",
                        "missing private_state_tokens_partitioned key");
  RequireJsonKeyPresent(json, "topics_api_epoch_isolated",
                        "missing topics_api_epoch_isolated key");
  RequireJsonKeyPresent(json, "web_locks_storage_keyed",
                        "missing web_locks_storage_keyed key");
  RequireJsonKeyPresent(json, "fedcm_signin_status_partitioned",
                        "missing fedcm_signin_status_partitioned key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "audited_profiles",
                        "missing audited_profiles key");
  RequireJsonKeyPresent(json, "audit_pct", "missing audit_pct key");
}

void TestWebGpuWorkgroupIsolationGuardEmptyStore() {
  const prismd::WebGpuWorkgroupIsolationGuardReport defaults{};
  CheckWebGpuWorkgroupIsolationGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default WebGpuWorkgroupIsolationGuardReport total_profiles should "
          "be 0");
  Require(defaults.guarded_profiles == 0,
          "default WebGpuWorkgroupIsolationGuardReport guarded_profiles should "
          "be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default WebGpuWorkgroupIsolationGuardReport guard_pct should be "
          "100.0");

  ScopedWorkDir work_dir("webgpu_wg_empty");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::WebGpuWorkgroupIsolationGuardReport report =
      prismd::BuildWebGpuWorkgroupIsolationGuard(store);
  CheckWebGpuWorkgroupIsolationGuardInvariants(report);
  Require(report.total_profiles == 0,
          "empty store WebGpuWorkgroupIsolationGuardReport total_profiles "
          "should be 0");
  Require(report.guarded_profiles == 0,
          "empty store WebGpuWorkgroupIsolationGuardReport guarded_profiles "
          "should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store WebGpuWorkgroupIsolationGuardReport guard_pct should "
          "be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json =
      prismd::WebGpuWorkgroupIsolationGuardToJson(report);
  CheckWebGpuWorkgroupIsolationGuardJsonKeys(member_json);
  Require(member_json == helper_json,
          "WebGpuWorkgroupIsolationGuardToJson must match report.ToJson() on "
          "empty store");
  const std::string expected_json =
      R"({"workgroup_storage_bucketed":true,"buffer_map_async_coarsened":true,"adapter_feature_tier_masked":true,"shader_uniform_vectors_clamped":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(helper_json == expected_json,
          "empty WebGpuWorkgroupIsolationGuardToJson should match canonical "
          "JSON");
}

void TestWebGpuWorkgroupIsolationGuardPopulatedAndCoverageMath() {
  ScopedWorkDir work_dir("webgpu_wg_populated");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebGpuAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("WebGpuBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("WebGpuGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::WebGpuWorkgroupIsolationGuardReport populated =
      prismd::BuildWebGpuWorkgroupIsolationGuard(store);
  CheckWebGpuWorkgroupIsolationGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated WebGpuWorkgroupIsolationGuardReport total_profiles should "
          "be 3");
  Require(populated.guarded_profiles == 3,
          "populated WebGpuWorkgroupIsolationGuardReport guarded_profiles "
          "should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated WebGpuWorkgroupIsolationGuardReport guard_pct should be "
          "100.0");

  const std::string populated_json =
      prismd::WebGpuWorkgroupIsolationGuardToJson(populated);
  CheckWebGpuWorkgroupIsolationGuardJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated WebGpuWorkgroupIsolationGuardToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"workgroup_storage_bucketed":true,"buffer_map_async_coarsened":true,"adapter_feature_tier_masked":true,"shader_uniform_vectors_clamped":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated WebGpuWorkgroupIsolationGuardToJson should match "
          "canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WebGpuWorkgroupIsolationGuardReport after_delete =
      prismd::BuildWebGpuWorkgroupIsolationGuard(store);
  CheckWebGpuWorkgroupIsolationGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete WebGpuWorkgroupIsolationGuardReport total_profiles "
          "should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete WebGpuWorkgroupIsolationGuardReport guarded_profiles "
          "should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete WebGpuWorkgroupIsolationGuardReport guard_pct should "
          "remain 100.0");
  Require(prismd::WebGpuWorkgroupIsolationGuardToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete WebGpuWorkgroupIsolationGuardToJson must match "
          "ToJson()");

  const std::filesystem::path partial_dir = work_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-wg000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-wg000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-wg000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-wg000004\tArchivedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::WebGpuWorkgroupIsolationGuardReport partial =
      prismd::BuildWebGpuWorkgroupIsolationGuard(partial_store);
  CheckWebGpuWorkgroupIsolationGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL WebGpuWorkgroupIsolationGuardReport total_profiles "
          "should be 3");
  Require(partial.guarded_profiles == 2,
          "partial WAL WebGpuWorkgroupIsolationGuardReport guarded_profiles "
          "should be 2");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL WebGpuWorkgroupIsolationGuardReport guard_pct should "
          "equal 66.67");

  const std::string partial_json =
      prismd::WebGpuWorkgroupIsolationGuardToJson(partial);
  CheckWebGpuWorkgroupIsolationGuardJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial WebGpuWorkgroupIsolationGuardToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"workgroup_storage_bucketed":true,"buffer_map_async_coarsened":true,"adapter_feature_tier_masked":true,"shader_uniform_vectors_clamped":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial WebGpuWorkgroupIsolationGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = work_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-wgz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-wgz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::WebGpuWorkgroupIsolationGuardReport zero_cov =
      prismd::BuildWebGpuWorkgroupIsolationGuard(zero_store);
  CheckWebGpuWorkgroupIsolationGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL WebGpuWorkgroupIsolationGuardReport total_profiles should "
          "be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero WAL WebGpuWorkgroupIsolationGuardReport guarded_profiles "
          "should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL WebGpuWorkgroupIsolationGuardReport guard_pct should be "
          "0.0");

  const std::string zero_json =
      prismd::WebGpuWorkgroupIsolationGuardToJson(zero_cov);
  CheckWebGpuWorkgroupIsolationGuardJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero WebGpuWorkgroupIsolationGuardToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"workgroup_storage_bucketed":true,"buffer_map_async_coarsened":true,"adapter_feature_tier_masked":true,"shader_uniform_vectors_clamped":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero WebGpuWorkgroupIsolationGuardToJson should serialize 0.00");

  const std::filesystem::path all_deleted_dir = work_dir.path / "deleted_wal";
  WriteProfilesWal(
      all_deleted_dir,
      "prof-wgd00001\tArchivedA\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t1\n"
      "prof-wgd00002\tArchivedB\t\tgecko\t2026-12-09T00:00:01Z\t1\n");
  prismd::ProfileStore all_deleted_store(all_deleted_dir);

  const prismd::WebGpuWorkgroupIsolationGuardReport all_deleted =
      prismd::BuildWebGpuWorkgroupIsolationGuard(all_deleted_store);
  CheckWebGpuWorkgroupIsolationGuardInvariants(all_deleted);
  Require(all_deleted.total_profiles == 0,
          "all-deleted WAL WebGpuWorkgroupIsolationGuardReport total_profiles "
          "should be 0");
  Require(all_deleted.guarded_profiles == 0,
          "all-deleted WAL WebGpuWorkgroupIsolationGuardReport "
          "guarded_profiles should be 0");
  Require(std::fabs(all_deleted.guard_pct - 100.0) < 1e-9,
          "all-deleted WAL WebGpuWorkgroupIsolationGuardReport guard_pct "
          "should be 100.0");
  CheckWebGpuWorkgroupIsolationGuardJsonKeys(all_deleted.ToJson());
}

void TestWebGpuWorkgroupIsolationGuardToJsonParityAndNonFinite() {
  prismd::WebGpuWorkgroupIsolationGuardReport mixed{};
  mixed.workgroup_storage_bucketed = false;
  mixed.buffer_map_async_coarsened = true;
  mixed.adapter_feature_tier_masked = false;
  mixed.shader_uniform_vectors_clamped = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper =
      prismd::WebGpuWorkgroupIsolationGuardToJson(mixed);
  CheckWebGpuWorkgroupIsolationGuardJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed WebGpuWorkgroupIsolationGuardToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"workgroup_storage_bucketed":false,"buffer_map_async_coarsened":true,"adapter_feature_tier_masked":false,"shader_uniform_vectors_clamped":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed WebGpuWorkgroupIsolationGuardToJson should serialize all "
          "keys");

  prismd::WebGpuWorkgroupIsolationGuardReport all_false{};
  all_false.workgroup_storage_bucketed = false;
  all_false.buffer_map_async_coarsened = false;
  all_false.adapter_feature_tier_masked = false;
  all_false.shader_uniform_vectors_clamped = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;

  const std::string expected_zero =
      R"({"workgroup_storage_bucketed":false,"buffer_map_async_coarsened":false,"adapter_feature_tier_masked":false,"shader_uniform_vectors_clamped":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";
  const std::string expected_hundred =
      R"({"workgroup_storage_bucketed":false,"buffer_map_async_coarsened":false,"adapter_feature_tier_masked":false,"shader_uniform_vectors_clamped":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":100.00})";

  all_false.guard_pct = 142.75;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::WebGpuWorkgroupIsolationGuardToJson(all_false) ==
                  expected_hundred,
          "WebGpuWorkgroupIsolationGuardToJson must clamp >100 guard_pct");

  all_false.guard_pct = -12.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuWorkgroupIsolationGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuWorkgroupIsolationGuardToJson must clamp <0 guard_pct");

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuWorkgroupIsolationGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuWorkgroupIsolationGuardToJson must clamp NaN guard_pct to "
          "0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuWorkgroupIsolationGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuWorkgroupIsolationGuardToJson must clamp +inf guard_pct to "
          "0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuWorkgroupIsolationGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuWorkgroupIsolationGuardToJson must clamp -inf guard_pct to "
          "0.00");

  all_false.guard_pct = -0.0;
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebGpuWorkgroupIsolationGuardToJson(all_false) ==
                  expected_zero,
          "WebGpuWorkgroupIsolationGuardToJson must normalize -0.0 guard_pct "
          "to 0.00");
}

void TestFpiTokensLocksAuditEmptyStore() {
  const prismd::FpiTokensLocksAuditReport defaults{};
  CheckFpiTokensLocksAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default FpiTokensLocksAuditReport total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default FpiTokensLocksAuditReport audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default FpiTokensLocksAuditReport audit_pct should be 100.0");

  ScopedWorkDir work_dir("fpi_tokens_empty");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::FpiTokensLocksAuditReport report =
      prismd::BuildFpiTokensLocksAudit(store);
  CheckFpiTokensLocksAuditInvariants(report);
  Require(report.total_profiles == 0,
          "empty store FpiTokensLocksAuditReport total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store FpiTokensLocksAuditReport audited_profiles should be 0");
  Require(std::fabs(report.audit_pct - 100.0) < 1e-9,
          "empty store FpiTokensLocksAuditReport audit_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::FpiTokensLocksAuditToJson(report);
  CheckFpiTokensLocksAuditJsonKeys(member_json);
  Require(
      member_json == helper_json,
      "FpiTokensLocksAuditToJson must match report.ToJson() on empty store");
  const std::string expected_json =
      R"({"private_state_tokens_partitioned":true,"topics_api_epoch_isolated":true,"web_locks_storage_keyed":true,"fedcm_signin_status_partitioned":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(helper_json == expected_json,
          "empty FpiTokensLocksAuditToJson should match canonical JSON");
}

void TestFpiTokensLocksAuditPopulatedAndCoverageMath() {
  ScopedWorkDir work_dir("fpi_tokens_populated");
  prismd::ProfileStore store(work_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "FpiTokensAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("FpiTokensBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "FpiTokensGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::FpiTokensLocksAuditReport populated =
      prismd::BuildFpiTokensLocksAudit(store);
  CheckFpiTokensLocksAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated FpiTokensLocksAuditReport total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "populated FpiTokensLocksAuditReport audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated FpiTokensLocksAuditReport audit_pct should be 100.0");

  const std::string populated_json =
      prismd::FpiTokensLocksAuditToJson(populated);
  CheckFpiTokensLocksAuditJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated FpiTokensLocksAuditToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"private_state_tokens_partitioned":true,"topics_api_epoch_isolated":true,"web_locks_storage_keyed":true,"fedcm_signin_status_partitioned":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated FpiTokensLocksAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::FpiTokensLocksAuditReport after_delete =
      prismd::BuildFpiTokensLocksAudit(store);
  CheckFpiTokensLocksAuditInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete FpiTokensLocksAuditReport total_profiles should be 2");
  Require(
      after_delete.audited_profiles == 2,
      "after delete FpiTokensLocksAuditReport audited_profiles should be 2");
  Require(
      std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
      "after delete FpiTokensLocksAuditReport audit_pct should be 100.0");
  Require(prismd::FpiTokensLocksAuditToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete FpiTokensLocksAuditToJson must match ToJson()");

  const std::filesystem::path partial_dir = work_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-fp000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-fp000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-fp000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-fp000004\tArchivedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::FpiTokensLocksAuditReport partial =
      prismd::BuildFpiTokensLocksAudit(partial_store);
  CheckFpiTokensLocksAuditInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL FpiTokensLocksAuditReport total_profiles should be 3");
  Require(partial.audited_profiles == 2,
          "partial WAL FpiTokensLocksAuditReport audited_profiles should be 2");
  Require(std::fabs(partial.audit_pct - 66.67) < 1e-9,
          "partial WAL FpiTokensLocksAuditReport audit_pct should equal 66.67");

  const std::string partial_json = prismd::FpiTokensLocksAuditToJson(partial);
  CheckFpiTokensLocksAuditJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial FpiTokensLocksAuditToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"private_state_tokens_partitioned":true,"topics_api_epoch_isolated":true,"web_locks_storage_keyed":true,"fedcm_signin_status_partitioned":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial FpiTokensLocksAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = work_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-fpz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-fpz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::FpiTokensLocksAuditReport zero_cov =
      prismd::BuildFpiTokensLocksAudit(zero_store);
  CheckFpiTokensLocksAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL FpiTokensLocksAuditReport total_profiles should be 2");
  Require(zero_cov.audited_profiles == 0,
          "zero WAL FpiTokensLocksAuditReport audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL FpiTokensLocksAuditReport audit_pct should be 0.0");

  const std::string zero_json = prismd::FpiTokensLocksAuditToJson(zero_cov);
  CheckFpiTokensLocksAuditJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero FpiTokensLocksAuditToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"private_state_tokens_partitioned":true,"topics_api_epoch_isolated":true,"web_locks_storage_keyed":true,"fedcm_signin_status_partitioned":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero FpiTokensLocksAuditToJson should serialize 0.00");

  const std::filesystem::path all_deleted_dir = work_dir.path / "deleted_wal";
  WriteProfilesWal(
      all_deleted_dir,
      "prof-fpd00001\tArchivedA\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t1\n"
      "prof-fpd00002\tArchivedB\t\tgecko\t2026-12-09T00:00:01Z\t1\n");
  prismd::ProfileStore all_deleted_store(all_deleted_dir);

  const prismd::FpiTokensLocksAuditReport all_deleted =
      prismd::BuildFpiTokensLocksAudit(all_deleted_store);
  CheckFpiTokensLocksAuditInvariants(all_deleted);
  Require(
      all_deleted.total_profiles == 0,
      "all-deleted WAL FpiTokensLocksAuditReport total_profiles should be 0");
  Require(
      all_deleted.audited_profiles == 0,
      "all-deleted WAL FpiTokensLocksAuditReport audited_profiles should be 0");
  Require(std::fabs(all_deleted.audit_pct - 100.0) < 1e-9,
          "all-deleted WAL FpiTokensLocksAuditReport audit_pct should be "
          "100.0");
  CheckFpiTokensLocksAuditJsonKeys(all_deleted.ToJson());
}

void TestFpiTokensLocksAuditToJsonParityAndNonFinite() {
  prismd::FpiTokensLocksAuditReport mixed{};
  mixed.private_state_tokens_partitioned = false;
  mixed.topics_api_epoch_isolated = true;
  mixed.web_locks_storage_keyed = false;
  mixed.fedcm_signin_status_partitioned = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::FpiTokensLocksAuditToJson(mixed);
  CheckFpiTokensLocksAuditJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed FpiTokensLocksAuditToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"private_state_tokens_partitioned":false,"topics_api_epoch_isolated":true,"web_locks_storage_keyed":false,"fedcm_signin_status_partitioned":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed FpiTokensLocksAuditToJson should serialize all keys");

  prismd::FpiTokensLocksAuditReport all_false{};
  all_false.private_state_tokens_partitioned = false;
  all_false.topics_api_epoch_isolated = false;
  all_false.web_locks_storage_keyed = false;
  all_false.fedcm_signin_status_partitioned = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;

  const std::string expected_zero =
      R"({"private_state_tokens_partitioned":false,"topics_api_epoch_isolated":false,"web_locks_storage_keyed":false,"fedcm_signin_status_partitioned":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";
  const std::string expected_hundred =
      R"({"private_state_tokens_partitioned":false,"topics_api_epoch_isolated":false,"web_locks_storage_keyed":false,"fedcm_signin_status_partitioned":false,"total_profiles":4,"audited_profiles":1,"audit_pct":100.00})";

  all_false.audit_pct = 150.25;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::FpiTokensLocksAuditToJson(all_false) == expected_hundred,
          "FpiTokensLocksAuditToJson must clamp >100 audit_pct");

  all_false.audit_pct = -5.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::FpiTokensLocksAuditToJson(all_false) == expected_zero,
          "FpiTokensLocksAuditToJson must clamp <0 audit_pct");

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::FpiTokensLocksAuditToJson(all_false) == expected_zero,
          "FpiTokensLocksAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::FpiTokensLocksAuditToJson(all_false) == expected_zero,
          "FpiTokensLocksAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::FpiTokensLocksAuditToJson(all_false) == expected_zero,
          "FpiTokensLocksAuditToJson must clamp -inf audit_pct to 0.00");
}

void TestDeterminismAcrossRepeatedCalls() {
  ScopedWorkDir work_dir("determinism");
  prismd::ProfileStore store(work_dir.path / "profiles");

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

  const prismd::WebGpuWorkgroupIsolationGuardReport webgpu_base =
      prismd::BuildWebGpuWorkgroupIsolationGuard(store);
  const std::string webgpu_json_base =
      prismd::WebGpuWorkgroupIsolationGuardToJson(webgpu_base);
  CheckWebGpuWorkgroupIsolationGuardInvariants(webgpu_base);
  CheckWebGpuWorkgroupIsolationGuardJsonKeys(webgpu_json_base);
  Require(webgpu_base.ToJson() == webgpu_json_base,
          "webgpu_base ToJson() and helper must match");

  const prismd::FpiTokensLocksAuditReport fpi_base =
      prismd::BuildFpiTokensLocksAudit(store);
  const std::string fpi_json_base = prismd::FpiTokensLocksAuditToJson(fpi_base);
  CheckFpiTokensLocksAuditInvariants(fpi_base);
  CheckFpiTokensLocksAuditJsonKeys(fpi_json_base);
  Require(fpi_base.ToJson() == fpi_json_base,
          "fpi_base ToJson() and helper must match");

  for (int i = 0; i < 5; ++i) {
    const prismd::WebGpuWorkgroupIsolationGuardReport webgpu_rep =
        prismd::BuildWebGpuWorkgroupIsolationGuard(store);
    CheckWebGpuWorkgroupIsolationGuardInvariants(webgpu_rep);
    Require(webgpu_rep.workgroup_storage_bucketed ==
                webgpu_base.workgroup_storage_bucketed,
            "repeated WebGpuWorkgroupIsolationGuardReport "
            "workgroup_storage_bucketed must be deterministic");
    Require(webgpu_rep.buffer_map_async_coarsened ==
                webgpu_base.buffer_map_async_coarsened,
            "repeated WebGpuWorkgroupIsolationGuardReport "
            "buffer_map_async_coarsened must be deterministic");
    Require(webgpu_rep.adapter_feature_tier_masked ==
                webgpu_base.adapter_feature_tier_masked,
            "repeated WebGpuWorkgroupIsolationGuardReport "
            "adapter_feature_tier_masked must be deterministic");
    Require(webgpu_rep.shader_uniform_vectors_clamped ==
                webgpu_base.shader_uniform_vectors_clamped,
            "repeated WebGpuWorkgroupIsolationGuardReport "
            "shader_uniform_vectors_clamped must be deterministic");
    Require(webgpu_rep.total_profiles == webgpu_base.total_profiles,
            "repeated WebGpuWorkgroupIsolationGuardReport total_profiles must "
            "be deterministic");
    Require(webgpu_rep.guarded_profiles == webgpu_base.guarded_profiles,
            "repeated WebGpuWorkgroupIsolationGuardReport guarded_profiles "
            "must be deterministic");
    Require(std::fabs(webgpu_rep.guard_pct - webgpu_base.guard_pct) < 1e-9,
            "repeated WebGpuWorkgroupIsolationGuardReport guard_pct must be "
            "deterministic");
    Require(webgpu_rep.ToJson() == webgpu_json_base &&
                prismd::WebGpuWorkgroupIsolationGuardToJson(webgpu_rep) ==
                    webgpu_json_base,
            "repeated WebGpuWorkgroupIsolationGuardReport JSON must be "
            "byte-for-byte deterministic");

    const prismd::FpiTokensLocksAuditReport fpi_rep =
        prismd::BuildFpiTokensLocksAudit(store);
    CheckFpiTokensLocksAuditInvariants(fpi_rep);
    Require(fpi_rep.private_state_tokens_partitioned ==
                fpi_base.private_state_tokens_partitioned,
            "repeated FpiTokensLocksAuditReport "
            "private_state_tokens_partitioned must be deterministic");
    Require(fpi_rep.topics_api_epoch_isolated ==
                fpi_base.topics_api_epoch_isolated,
            "repeated FpiTokensLocksAuditReport topics_api_epoch_isolated must "
            "be deterministic");
    Require(
        fpi_rep.web_locks_storage_keyed == fpi_base.web_locks_storage_keyed,
        "repeated FpiTokensLocksAuditReport web_locks_storage_keyed must be "
        "deterministic");
    Require(fpi_rep.fedcm_signin_status_partitioned ==
                fpi_base.fedcm_signin_status_partitioned,
            "repeated FpiTokensLocksAuditReport "
            "fedcm_signin_status_partitioned must be deterministic");
    Require(fpi_rep.total_profiles == fpi_base.total_profiles,
            "repeated FpiTokensLocksAuditReport total_profiles must be "
            "deterministic");
    Require(fpi_rep.audited_profiles == fpi_base.audited_profiles,
            "repeated FpiTokensLocksAuditReport audited_profiles must be "
            "deterministic");
    Require(std::fabs(fpi_rep.audit_pct - fpi_base.audit_pct) < 1e-9,
            "repeated FpiTokensLocksAuditReport audit_pct must be "
            "deterministic");
    Require(fpi_rep.ToJson() == fpi_json_base &&
                prismd::FpiTokensLocksAuditToJson(fpi_rep) == fpi_json_base,
            "repeated FpiTokensLocksAuditReport JSON must be byte-for-byte "
            "deterministic");
  }
}

}  // namespace

int main() {
  TestWebGpuWorkgroupIsolationGuardEmptyStore();
  TestWebGpuWorkgroupIsolationGuardPopulatedAndCoverageMath();
  TestWebGpuWorkgroupIsolationGuardToJsonParityAndNonFinite();

  TestFpiTokensLocksAuditEmptyStore();
  TestFpiTokensLocksAuditPopulatedAndCoverageMath();
  TestFpiTokensLocksAuditToJsonParityAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_webgpu_workgroup_and_fpi_tokens_guards","status":"PASS"})"
      << "\n";
  return 0;
}
