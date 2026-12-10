// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Timing Precision Audit Inspector
// and Per-Profile Relay Circuit Isolation Auditor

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
#include "relay_circuit_isolation.h"
#include "timing_precision_audit.h"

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
           ("prismd_timing_circuit_test_" + suffix + "_" + std::to_string(now));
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

void TestTimingPrecisionAuditEmptyStore() {
  ScopedTempDir temp_dir("timing_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::TimingPrecisionAudit report =
      prismd::BuildTimingPrecisionAudit(store);

  Require(report.timer_coarsening_enabled,
          "empty store timer_coarsening_enabled should be true");
  Require(report.performance_now_resolution_us == 100,
          "empty store performance_now_resolution_us should be 100");
  Require(report.shared_array_buffer_isolated,
          "empty store shared_array_buffer_isolated should be true");
  Require(report.deterministic_jitter_per_profile,
          "empty store deterministic_jitter_per_profile should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.audited_profiles == 0,
          "empty store audited_profiles should be 0");
  Require(std::fabs(report.coverage_pct - 100.0) < 1e-9,
          "empty store coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"timer_coarsening_enabled":true,"performance_now_resolution_us":100,"shared_array_buffer_isolated":true,"deterministic_jitter_per_profile":true,"total_profiles":0,"audited_profiles":0,"coverage_pct":100.00})";
  Require(prismd::TimingPrecisionAuditToJson(report) == expected_json,
          "empty TimingPrecisionAuditToJson should match canonical JSON");
}

void TestTimingPrecisionAuditSingleProfile() {
  ScopedTempDir temp_dir("timing_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "TimingSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::TimingPrecisionAudit report =
      prismd::BuildTimingPrecisionAudit(store);

  Require(report.timer_coarsening_enabled,
          "single profile timer_coarsening_enabled should be true");
  Require(report.performance_now_resolution_us == 100,
          "single profile performance_now_resolution_us should be 100");
  Require(report.shared_array_buffer_isolated,
          "single profile shared_array_buffer_isolated should be true");
  Require(report.deterministic_jitter_per_profile,
          "single profile deterministic_jitter_per_profile should be true");
  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.audited_profiles == 1,
          "single profile audited_profiles should be 1");
  Require(std::fabs(report.coverage_pct - 100.0) < 1e-9,
          "single profile coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"timer_coarsening_enabled":true,"performance_now_resolution_us":100,"shared_array_buffer_isolated":true,"deterministic_jitter_per_profile":true,"total_profiles":1,"audited_profiles":1,"coverage_pct":100.00})";
  Require(prismd::TimingPrecisionAuditToJson(report) == expected_json,
          "single-profile TimingPrecisionAuditToJson should match canonical JSON");
}

void TestTimingPrecisionAuditMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("timing_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "TimingAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "TimingBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "TimingGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::TimingPrecisionAudit populated =
      prismd::BuildTimingPrecisionAudit(store);
  Require(populated.timer_coarsening_enabled,
          "multi-profile timer_coarsening_enabled should be true");
  Require(populated.performance_now_resolution_us == 100,
          "multi-profile performance_now_resolution_us should be 100");
  Require(populated.shared_array_buffer_isolated,
          "multi-profile shared_array_buffer_isolated should be true");
  Require(populated.deterministic_jitter_per_profile,
          "multi-profile deterministic_jitter_per_profile should be true");
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.audited_profiles == 3,
          "multi-profile audited_profiles should be 3");
  Require(std::fabs(populated.coverage_pct - 100.0) < 1e-9,
          "multi-profile coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"timer_coarsening_enabled":true,"performance_now_resolution_us":100,"shared_array_buffer_isolated":true,"deterministic_jitter_per_profile":true,"total_profiles":3,"audited_profiles":3,"coverage_pct":100.00})";
  Require(prismd::TimingPrecisionAuditToJson(populated) ==
              expected_populated_json,
          "multi-profile TimingPrecisionAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::TimingPrecisionAudit after_delete =
      prismd::BuildTimingPrecisionAudit(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.audited_profiles == 2,
          "after delete audited_profiles should be 2");
  Require(std::fabs(after_delete.coverage_pct - 100.0) < 1e-9,
          "after delete coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"timer_coarsening_enabled":true,"performance_now_resolution_us":100,"shared_array_buffer_isolated":true,"deterministic_jitter_per_profile":true,"total_profiles":2,"audited_profiles":2,"coverage_pct":100.00})";
  Require(prismd::TimingPrecisionAuditToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete TimingPrecisionAuditToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-t0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-t0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-t0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-t0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::TimingPrecisionAudit partial =
      prismd::BuildTimingPrecisionAudit(partial_store);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.audited_profiles == 2,
          "partial WAL audited_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.coverage_pct - (200.0 / 3.0)) < 1e-9,
          "partial WAL coverage_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"timer_coarsening_enabled":true,"performance_now_resolution_us":100,"shared_array_buffer_isolated":true,"deterministic_jitter_per_profile":true,"total_profiles":3,"audited_profiles":2,"coverage_pct":66.67})";
  Require(prismd::TimingPrecisionAuditToJson(partial) == expected_partial_json,
          "partial TimingPrecisionAuditToJson should round coverage_pct to 66.67");
}

void TestTimingPrecisionAuditToJsonCustomAndNonFinite() {
  prismd::TimingPrecisionAudit mixed{};
  mixed.timer_coarsening_enabled = false;
  mixed.performance_now_resolution_us = 250;
  mixed.shared_array_buffer_isolated = true;
  mixed.deterministic_jitter_per_profile = false;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.coverage_pct = 75.5;

  const std::string expected_mixed =
      R"({"timer_coarsening_enabled":false,"performance_now_resolution_us":250,"shared_array_buffer_isolated":true,"deterministic_jitter_per_profile":false,"total_profiles":8,"audited_profiles":6,"coverage_pct":75.50})";
  Require(prismd::TimingPrecisionAuditToJson(mixed) == expected_mixed,
          "mixed TimingPrecisionAuditToJson should serialize all keys accurately");

  prismd::TimingPrecisionAudit all_false{};
  all_false.timer_coarsening_enabled = false;
  all_false.performance_now_resolution_us = 0;
  all_false.shared_array_buffer_isolated = false;
  all_false.deterministic_jitter_per_profile = false;
  all_false.total_profiles = 5;
  all_false.audited_profiles = 1;
  all_false.coverage_pct = 20.25;

  const std::string expected_all_false =
      R"({"timer_coarsening_enabled":false,"performance_now_resolution_us":0,"shared_array_buffer_isolated":false,"deterministic_jitter_per_profile":false,"total_profiles":5,"audited_profiles":1,"coverage_pct":20.25})";
  Require(prismd::TimingPrecisionAuditToJson(all_false) == expected_all_false,
          "all-false TimingPrecisionAuditToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"timer_coarsening_enabled":false,"performance_now_resolution_us":0,"shared_array_buffer_isolated":false,"deterministic_jitter_per_profile":false,"total_profiles":5,"audited_profiles":1,"coverage_pct":0.00})";

  all_false.coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::TimingPrecisionAuditToJson(all_false) == expected_clamped,
          "TimingPrecisionAuditToJson must clamp NaN coverage_pct to 0.00");

  all_false.coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::TimingPrecisionAuditToJson(all_false) == expected_clamped,
          "TimingPrecisionAuditToJson must clamp +inf coverage_pct to 0.00");

  all_false.coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::TimingPrecisionAuditToJson(all_false) == expected_clamped,
          "TimingPrecisionAuditToJson must clamp -inf coverage_pct to 0.00");
}

void TestRelayCircuitIsolationEmptyStore() {
  ScopedTempDir temp_dir("relay_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::RelayCircuitIsolationReport report =
      prismd::BuildRelayCircuitIsolationReport(store);

  Require(report.per_profile_circuit_isolation,
          "empty store per_profile_circuit_isolation should be true");
  Require(report.credential_redaction_enforced,
          "empty store credential_redaction_enforced should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.relay_backed_profiles == 0,
          "empty store relay_backed_profiles should be 0");
  Require(report.direct_profiles == 0,
          "empty store direct_profiles should be 0");
  Require(report.isolated_circuits == 0,
          "empty store isolated_circuits should be 0");
  Require(std::fabs(report.isolation_coverage_pct - 100.0) < 1e-9,
          "empty store isolation_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"per_profile_circuit_isolation":true,"credential_redaction_enforced":true,"total_profiles":0,"relay_backed_profiles":0,"direct_profiles":0,"isolated_circuits":0,"isolation_coverage_pct":100.00})";
  Require(prismd::RelayCircuitIsolationReportToJson(report) == expected_json,
          "empty RelayCircuitIsolationReportToJson should match canonical JSON");
}

void TestRelayCircuitIsolationSingleProfileAndRedaction() {
  ScopedTempDir temp_dir("relay_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "RelaySolo http://alice:s3cr3t-token@proxy.example.net:8080",
      "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");

  const prismd::RelayCircuitIsolationReport report =
      prismd::BuildRelayCircuitIsolationReport(store);

  Require(report.per_profile_circuit_isolation,
          "single profile per_profile_circuit_isolation should be true");
  Require(report.credential_redaction_enforced,
          "single profile credential_redaction_enforced should be true");
  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.relay_backed_profiles == 0,
          "single profile without attached relay should have relay_backed_profiles == 0");
  Require(report.direct_profiles == 1,
          "single profile should be classified as direct_profiles == 1");
  Require(report.isolated_circuits == 1,
          "single profile should have isolated_circuits == 1");
  Require(std::fabs(report.isolation_coverage_pct - 100.0) < 1e-9,
          "single profile isolation_coverage_pct should be 100.0");

  const std::string json = prismd::RelayCircuitIsolationReportToJson(report);
  const std::string expected_json =
      R"({"per_profile_circuit_isolation":true,"credential_redaction_enforced":true,"total_profiles":1,"relay_backed_profiles":0,"direct_profiles":1,"isolated_circuits":1,"isolation_coverage_pct":100.00})";
  Require(json == expected_json,
          "single-profile RelayCircuitIsolationReportToJson should match canonical JSON");
  Require(json.find("s3cr3t-token") == std::string::npos,
          "RelayCircuitIsolationReportToJson must never leak credential tokens");
  Require(json.find("alice") == std::string::npos &&
              json.find("proxy.example.net") == std::string::npos,
          "RelayCircuitIsolationReportToJson must never leak upstream user or host");
}

void TestRelayCircuitIsolationMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("relay_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CircuitAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "CircuitBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "CircuitGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::RelayCircuitIsolationReport populated =
      prismd::BuildRelayCircuitIsolationReport(store);
  Require(populated.per_profile_circuit_isolation,
          "multi-profile per_profile_circuit_isolation should be true");
  Require(populated.credential_redaction_enforced,
          "multi-profile credential_redaction_enforced should be true");
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.relay_backed_profiles == 0,
          "multi-profile relay_backed_profiles should be 0");
  Require(populated.direct_profiles == 3,
          "multi-profile direct_profiles should be 3");
  Require(populated.relay_backed_profiles + populated.direct_profiles ==
              populated.total_profiles,
          "relay_backed_profiles + direct_profiles must equal total_profiles");
  Require(populated.isolated_circuits == 3,
          "multi-profile isolated_circuits should be 3");
  Require(std::fabs(populated.isolation_coverage_pct - 100.0) < 1e-9,
          "multi-profile isolation_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"per_profile_circuit_isolation":true,"credential_redaction_enforced":true,"total_profiles":3,"relay_backed_profiles":0,"direct_profiles":3,"isolated_circuits":3,"isolation_coverage_pct":100.00})";
  Require(prismd::RelayCircuitIsolationReportToJson(populated) ==
              expected_populated_json,
          "multi-profile RelayCircuitIsolationReportToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::RelayCircuitIsolationReport after_delete =
      prismd::BuildRelayCircuitIsolationReport(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.relay_backed_profiles == 0,
          "after delete relay_backed_profiles should be 0");
  Require(after_delete.direct_profiles == 2,
          "after delete direct_profiles should be 2");
  Require(after_delete.isolated_circuits == 2,
          "after delete isolated_circuits should be 2");
  Require(std::fabs(after_delete.isolation_coverage_pct - 100.0) < 1e-9,
          "after delete isolation_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"per_profile_circuit_isolation":true,"credential_redaction_enforced":true,"total_profiles":2,"relay_backed_profiles":0,"direct_profiles":2,"isolated_circuits":2,"isolation_coverage_pct":100.00})";
  Require(prismd::RelayCircuitIsolationReportToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete RelayCircuitIsolationReportToJson should match canonical JSON");

  // Verify partial circuit isolation coverage math when two active records share
  // a profile ID in the WAL (reducing distinct isolated_circuits below total_profiles).
  const std::filesystem::path dup_dir = temp_dir.path / "dup_wal";
  WriteProfilesWal(
      dup_dir,
      "prof-c0000001\tCircuitOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-c0000001\tCircuitOneDup\treal-macos15-m3pro-us\tchromium\t2026-12-08T00:00:01Z\t0\n"
      "prof-c0000002\tCircuitTwo\treal-ubuntu24-rtx4060-de\tgecko\t2026-12-08T00:00:02Z\t0\n"
      "prof-c0000003\tCircuitDeleted\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore dup_store(dup_dir);

  const prismd::RelayCircuitIsolationReport partial =
      prismd::BuildRelayCircuitIsolationReport(dup_store);
  Require(partial.total_profiles == 3,
          "duplicate-id WAL total_profiles should count active records");
  Require(partial.relay_backed_profiles == 0,
          "duplicate-id WAL relay_backed_profiles should be 0");
  Require(partial.direct_profiles == 3,
          "duplicate-id WAL direct_profiles should be 3");
  Require(partial.isolated_circuits == 2,
          "duplicate-id WAL isolated_circuits should deduplicate circuit IDs");
  Require(std::fabs(partial.isolation_coverage_pct - (200.0 / 3.0)) < 1e-9,
          "duplicate-id WAL isolation_coverage_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"per_profile_circuit_isolation":true,"credential_redaction_enforced":true,"total_profiles":3,"relay_backed_profiles":0,"direct_profiles":3,"isolated_circuits":2,"isolation_coverage_pct":66.67})";
  Require(prismd::RelayCircuitIsolationReportToJson(partial) ==
              expected_partial_json,
          "partial RelayCircuitIsolationReportToJson should round coverage to 66.67");
}

void TestRelayCircuitIsolationToJsonDirectVsRelayAndNonFinite() {
  prismd::RelayCircuitIsolationReport direct_vs_relay{};
  direct_vs_relay.per_profile_circuit_isolation = true;
  direct_vs_relay.credential_redaction_enforced = true;
  direct_vs_relay.total_profiles = 5;
  direct_vs_relay.relay_backed_profiles = 3;
  direct_vs_relay.direct_profiles = 2;
  direct_vs_relay.isolated_circuits = 5;
  direct_vs_relay.isolation_coverage_pct = 100.0;

  const std::string expected_direct_vs_relay =
      R"({"per_profile_circuit_isolation":true,"credential_redaction_enforced":true,"total_profiles":5,"relay_backed_profiles":3,"direct_profiles":2,"isolated_circuits":5,"isolation_coverage_pct":100.00})";
  Require(prismd::RelayCircuitIsolationReportToJson(direct_vs_relay) ==
              expected_direct_vs_relay,
          "direct-vs-relay RelayCircuitIsolationReportToJson should serialize split counts");

  prismd::RelayCircuitIsolationReport mixed{};
  mixed.per_profile_circuit_isolation = false;
  mixed.credential_redaction_enforced = true;
  mixed.total_profiles = 8;
  mixed.relay_backed_profiles = 5;
  mixed.direct_profiles = 3;
  mixed.isolated_circuits = 6;
  mixed.isolation_coverage_pct = 75.5;

  const std::string expected_mixed =
      R"({"per_profile_circuit_isolation":false,"credential_redaction_enforced":true,"total_profiles":8,"relay_backed_profiles":5,"direct_profiles":3,"isolated_circuits":6,"isolation_coverage_pct":75.50})";
  Require(prismd::RelayCircuitIsolationReportToJson(mixed) == expected_mixed,
          "mixed RelayCircuitIsolationReportToJson should serialize all keys accurately");

  prismd::RelayCircuitIsolationReport all_false{};
  all_false.per_profile_circuit_isolation = false;
  all_false.credential_redaction_enforced = false;
  all_false.total_profiles = 4;
  all_false.relay_backed_profiles = 1;
  all_false.direct_profiles = 3;
  all_false.isolated_circuits = 1;
  all_false.isolation_coverage_pct = 25.25;

  const std::string expected_all_false =
      R"({"per_profile_circuit_isolation":false,"credential_redaction_enforced":false,"total_profiles":4,"relay_backed_profiles":1,"direct_profiles":3,"isolated_circuits":1,"isolation_coverage_pct":25.25})";
  Require(prismd::RelayCircuitIsolationReportToJson(all_false) ==
              expected_all_false,
          "all-false RelayCircuitIsolationReportToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"per_profile_circuit_isolation":false,"credential_redaction_enforced":false,"total_profiles":4,"relay_backed_profiles":1,"direct_profiles":3,"isolated_circuits":1,"isolation_coverage_pct":0.00})";

  all_false.isolation_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::RelayCircuitIsolationReportToJson(all_false) ==
              expected_clamped,
          "RelayCircuitIsolationReportToJson must clamp NaN isolation_coverage_pct to 0.00");

  all_false.isolation_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::RelayCircuitIsolationReportToJson(all_false) ==
              expected_clamped,
          "RelayCircuitIsolationReportToJson must clamp +inf isolation_coverage_pct to 0.00");

  all_false.isolation_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::RelayCircuitIsolationReportToJson(all_false) ==
              expected_clamped,
          "RelayCircuitIsolationReportToJson must clamp -inf isolation_coverage_pct to 0.00");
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

  const prismd::TimingPrecisionAudit timing_baseline =
      prismd::BuildTimingPrecisionAudit(store);
  const std::string timing_json_baseline =
      prismd::TimingPrecisionAuditToJson(timing_baseline);

  const prismd::RelayCircuitIsolationReport relay_baseline =
      prismd::BuildRelayCircuitIsolationReport(store);
  const std::string relay_json_baseline =
      prismd::RelayCircuitIsolationReportToJson(relay_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::TimingPrecisionAudit timing_repeat =
        prismd::BuildTimingPrecisionAudit(store);
    Require(timing_repeat.timer_coarsening_enabled ==
                timing_baseline.timer_coarsening_enabled,
            "repeated TimingPrecisionAudit timer_coarsening_enabled must be deterministic");
    Require(timing_repeat.performance_now_resolution_us ==
                timing_baseline.performance_now_resolution_us,
            "repeated TimingPrecisionAudit performance_now_resolution_us must be deterministic");
    Require(timing_repeat.shared_array_buffer_isolated ==
                timing_baseline.shared_array_buffer_isolated,
            "repeated TimingPrecisionAudit shared_array_buffer_isolated must be deterministic");
    Require(timing_repeat.deterministic_jitter_per_profile ==
                timing_baseline.deterministic_jitter_per_profile,
            "repeated TimingPrecisionAudit deterministic_jitter_per_profile must be deterministic");
    Require(timing_repeat.total_profiles == timing_baseline.total_profiles,
            "repeated TimingPrecisionAudit total_profiles must be deterministic");
    Require(timing_repeat.audited_profiles == timing_baseline.audited_profiles,
            "repeated TimingPrecisionAudit audited_profiles must be deterministic");
    Require(std::fabs(timing_repeat.coverage_pct -
                      timing_baseline.coverage_pct) < 1e-9,
            "repeated TimingPrecisionAudit coverage_pct must be deterministic");
    Require(prismd::TimingPrecisionAuditToJson(timing_repeat) ==
                timing_json_baseline,
            "repeated TimingPrecisionAuditToJson must be byte-for-byte deterministic");

    const prismd::RelayCircuitIsolationReport relay_repeat =
        prismd::BuildRelayCircuitIsolationReport(store);
    Require(relay_repeat.per_profile_circuit_isolation ==
                relay_baseline.per_profile_circuit_isolation,
            "repeated RelayCircuitIsolationReport per_profile_circuit_isolation must be deterministic");
    Require(relay_repeat.credential_redaction_enforced ==
                relay_baseline.credential_redaction_enforced,
            "repeated RelayCircuitIsolationReport credential_redaction_enforced must be deterministic");
    Require(relay_repeat.total_profiles == relay_baseline.total_profiles,
            "repeated RelayCircuitIsolationReport total_profiles must be deterministic");
    Require(relay_repeat.relay_backed_profiles ==
                relay_baseline.relay_backed_profiles,
            "repeated RelayCircuitIsolationReport relay_backed_profiles must be deterministic");
    Require(relay_repeat.direct_profiles == relay_baseline.direct_profiles,
            "repeated RelayCircuitIsolationReport direct_profiles must be deterministic");
    Require(relay_repeat.isolated_circuits == relay_baseline.isolated_circuits,
            "repeated RelayCircuitIsolationReport isolated_circuits must be deterministic");
    Require(std::fabs(relay_repeat.isolation_coverage_pct -
                      relay_baseline.isolation_coverage_pct) < 1e-9,
            "repeated RelayCircuitIsolationReport isolation_coverage_pct must be deterministic");
    Require(prismd::RelayCircuitIsolationReportToJson(relay_repeat) ==
                relay_json_baseline,
            "repeated RelayCircuitIsolationReportToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestTimingPrecisionAuditEmptyStore();
  TestTimingPrecisionAuditSingleProfile();
  TestTimingPrecisionAuditMultiProfileDeletionAndCoverageMath();
  TestTimingPrecisionAuditToJsonCustomAndNonFinite();

  TestRelayCircuitIsolationEmptyStore();
  TestRelayCircuitIsolationSingleProfileAndRedaction();
  TestRelayCircuitIsolationMultiProfileDeletionAndCoverageMath();
  TestRelayCircuitIsolationToJsonDirectVsRelayAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_timing_and_circuit_isolation","status":"PASS"})"
            << "\n";
  return 0;
}
