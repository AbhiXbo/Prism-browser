// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile QPACK & TLS Ticket Partition
// Inspector and Per-Profile BFCache, Prerender FPI, IME Bounds, and Virtual
// Keyboard Guard Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "bfcache_ime_guard.h"
#include "profile_store.h"
#include "qpack_ticket_partition.h"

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
           ("prismd_qpack_ticket_bfcache_ime_test_" + suffix + "_" +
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

void CheckQpackTicketPartitionInvariants(
    const prismd::QpackTicketPartition& report) {
  Require(report.qpack_table_partitioned,
          "invariant: qpack_table_partitioned must be true");
  Require(report.tls_ticket_fpi_isolated,
          "invariant: tls_ticket_fpi_isolated must be true");
  Require(report.webtransport_mtu_clamped,
          "invariant: webtransport_mtu_clamped must be true");
  Require(report.isolated_profiles <= report.total_profiles,
          "invariant: isolated_profiles must not exceed total_profiles");
  Require(std::isfinite(report.isolation_pct),
          "invariant: isolation_pct must be finite");
  Require(report.isolation_pct >= 0.0 && report.isolation_pct <= 100.0,
          "invariant: isolation_pct must be in [0.0, 100.0]");
}

void CheckBfcacheImeGuardInvariants(const prismd::BfcacheImeGuard& report) {
  Require(report.bfcache_cross_site_evicted,
          "invariant: bfcache_cross_site_evicted must be true");
  Require(report.prerender_fpi_guarded,
          "invariant: prerender_fpi_guarded must be true");
  Require(report.ime_bounds_letterboxed,
          "invariant: ime_bounds_letterboxed must be true");
  Require(report.virtual_keyboard_clamped,
          "invariant: virtual_keyboard_clamped must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void TestQpackTicketPartitionEmptyStore() {
  const prismd::QpackTicketPartition defaults{};
  CheckQpackTicketPartitionInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default QpackTicketPartition total_profiles should be 0");
  Require(defaults.isolated_profiles == 0,
          "default QpackTicketPartition isolated_profiles should be 0");
  Require(std::fabs(defaults.isolation_pct - 100.0) < 1e-9,
          "default QpackTicketPartition isolation_pct should be 100.0");

  ScopedTempDir temp_dir("qpack_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::QpackTicketPartition report =
      prismd::BuildQpackTicketPartition(store);
  CheckQpackTicketPartitionInvariants(report);

  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.isolated_profiles == 0,
          "empty store isolated_profiles should be 0");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "empty store isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"qpack_table_partitioned":true,"tls_ticket_fpi_isolated":true,"webtransport_mtu_clamped":true,"total_profiles":0,"isolated_profiles":0,"isolation_pct":100.00})";
  Require(prismd::QpackTicketPartitionToJson(report) == expected_json,
          "empty QpackTicketPartitionToJson should match canonical JSON");
}

void TestQpackTicketPartitionSingleProfile() {
  ScopedTempDir temp_dir("qpack_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "QpackSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::QpackTicketPartition report =
      prismd::BuildQpackTicketPartition(store);
  CheckQpackTicketPartitionInvariants(report);

  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.isolated_profiles == 1,
          "single profile isolated_profiles should be 1");
  Require(std::fabs(report.isolation_pct - 100.0) < 1e-9,
          "single profile isolation_pct should be 100.0");

  const std::string expected_json =
      R"({"qpack_table_partitioned":true,"tls_ticket_fpi_isolated":true,"webtransport_mtu_clamped":true,"total_profiles":1,"isolated_profiles":1,"isolation_pct":100.00})";
  Require(prismd::QpackTicketPartitionToJson(report) == expected_json,
          "single-profile QpackTicketPartitionToJson should match canonical JSON");
}

void TestQpackTicketPartitionMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("qpack_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "QpackAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "QpackBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "QpackGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::QpackTicketPartition populated =
      prismd::BuildQpackTicketPartition(store);
  CheckQpackTicketPartitionInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.isolated_profiles == 3,
          "multi-profile isolated_profiles should be 3");
  Require(std::fabs(populated.isolation_pct - 100.0) < 1e-9,
          "multi-profile isolation_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"qpack_table_partitioned":true,"tls_ticket_fpi_isolated":true,"webtransport_mtu_clamped":true,"total_profiles":3,"isolated_profiles":3,"isolation_pct":100.00})";
  Require(prismd::QpackTicketPartitionToJson(populated) ==
              expected_populated_json,
          "multi-profile QpackTicketPartitionToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::QpackTicketPartition after_delete =
      prismd::BuildQpackTicketPartition(store);
  CheckQpackTicketPartitionInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.isolated_profiles == 2,
          "after delete isolated_profiles should be 2");
  Require(std::fabs(after_delete.isolation_pct - 100.0) < 1e-9,
          "after delete isolation_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"qpack_table_partitioned":true,"tls_ticket_fpi_isolated":true,"webtransport_mtu_clamped":true,"total_profiles":2,"isolated_profiles":2,"isolation_pct":100.00})";
  Require(prismd::QpackTicketPartitionToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete QpackTicketPartitionToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-q0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-q0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-q0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-q0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::QpackTicketPartition partial =
      prismd::BuildQpackTicketPartition(partial_store);
  CheckQpackTicketPartitionInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.isolated_profiles == 2,
          "partial WAL isolated_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.isolation_pct - 66.67) < 1e-9,
          "partial WAL isolation_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"qpack_table_partitioned":true,"tls_ticket_fpi_isolated":true,"webtransport_mtu_clamped":true,"total_profiles":3,"isolated_profiles":2,"isolation_pct":66.67})";
  Require(prismd::QpackTicketPartitionToJson(partial) == expected_partial_json,
          "partial QpackTicketPartitionToJson should serialize 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-qz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-qz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::QpackTicketPartition zero_cov =
      prismd::BuildQpackTicketPartition(zero_store);
  CheckQpackTicketPartitionInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.isolated_profiles == 0,
          "zero-coverage WAL isolated_profiles should be 0");
  Require(std::fabs(zero_cov.isolation_pct - 0.0) < 1e-9,
          "zero-coverage WAL isolation_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"qpack_table_partitioned":true,"tls_ticket_fpi_isolated":true,"webtransport_mtu_clamped":true,"total_profiles":2,"isolated_profiles":0,"isolation_pct":0.00})";
  Require(prismd::QpackTicketPartitionToJson(zero_cov) == expected_zero_json,
          "zero-coverage QpackTicketPartitionToJson should serialize 0.00");
}

void TestQpackTicketPartitionToJsonCustomAndNonFinite() {
  prismd::QpackTicketPartition mixed{};
  mixed.qpack_table_partitioned = false;
  mixed.tls_ticket_fpi_isolated = true;
  mixed.webtransport_mtu_clamped = false;
  mixed.total_profiles = 8;
  mixed.isolated_profiles = 6;
  mixed.isolation_pct = 75.5;

  const std::string expected_mixed =
      R"({"qpack_table_partitioned":false,"tls_ticket_fpi_isolated":true,"webtransport_mtu_clamped":false,"total_profiles":8,"isolated_profiles":6,"isolation_pct":75.50})";
  Require(prismd::QpackTicketPartitionToJson(mixed) == expected_mixed,
          "mixed QpackTicketPartitionToJson should serialize all keys accurately");

  prismd::QpackTicketPartition all_false{};
  all_false.qpack_table_partitioned = false;
  all_false.tls_ticket_fpi_isolated = false;
  all_false.webtransport_mtu_clamped = false;
  all_false.total_profiles = 5;
  all_false.isolated_profiles = 1;
  all_false.isolation_pct = 20.25;

  const std::string expected_all_false =
      R"({"qpack_table_partitioned":false,"tls_ticket_fpi_isolated":false,"webtransport_mtu_clamped":false,"total_profiles":5,"isolated_profiles":1,"isolation_pct":20.25})";
  Require(prismd::QpackTicketPartitionToJson(all_false) == expected_all_false,
          "all-false QpackTicketPartitionToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"qpack_table_partitioned":false,"tls_ticket_fpi_isolated":false,"webtransport_mtu_clamped":false,"total_profiles":5,"isolated_profiles":1,"isolation_pct":0.00})";

  all_false.isolation_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::QpackTicketPartitionToJson(all_false) == expected_clamped,
          "QpackTicketPartitionToJson must clamp NaN isolation_pct to 0.00");

  all_false.isolation_pct = std::numeric_limits<double>::infinity();
  Require(prismd::QpackTicketPartitionToJson(all_false) == expected_clamped,
          "QpackTicketPartitionToJson must clamp +inf isolation_pct to 0.00");

  all_false.isolation_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::QpackTicketPartitionToJson(all_false) == expected_clamped,
          "QpackTicketPartitionToJson must clamp -inf isolation_pct to 0.00");

  all_false.isolation_pct = -0.0;
  Require(prismd::QpackTicketPartitionToJson(all_false) == expected_clamped,
          "QpackTicketPartitionToJson must normalize -0.0 isolation_pct to 0.00");
}

void TestBfcacheImeGuardEmptyStore() {
  const prismd::BfcacheImeGuard defaults{};
  CheckBfcacheImeGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default BfcacheImeGuard total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default BfcacheImeGuard guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default BfcacheImeGuard guard_pct should be 100.0");

  ScopedTempDir temp_dir("bfcache_ime_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::BfcacheImeGuard report = prismd::BuildBfcacheImeGuard(store);
  CheckBfcacheImeGuardInvariants(report);

  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store guard_pct should be 100.0");

  const std::string expected_json =
      R"({"bfcache_cross_site_evicted":true,"prerender_fpi_guarded":true,"ime_bounds_letterboxed":true,"virtual_keyboard_clamped":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(prismd::BfcacheImeGuardToJson(report) == expected_json,
          "empty BfcacheImeGuardToJson should match canonical JSON");
}

void TestBfcacheImeGuardSingleProfile() {
  ScopedTempDir temp_dir("bfcache_ime_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "BfcacheSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::BfcacheImeGuard report = prismd::BuildBfcacheImeGuard(store);
  CheckBfcacheImeGuardInvariants(report);

  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.guarded_profiles == 1,
          "single profile guarded_profiles should be 1");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "single profile guard_pct should be 100.0");

  const std::string expected_json =
      R"({"bfcache_cross_site_evicted":true,"prerender_fpi_guarded":true,"ime_bounds_letterboxed":true,"virtual_keyboard_clamped":true,"total_profiles":1,"guarded_profiles":1,"guard_pct":100.00})";
  Require(prismd::BfcacheImeGuardToJson(report) == expected_json,
          "single-profile BfcacheImeGuardToJson should match canonical JSON");
}

void TestBfcacheImeGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("bfcache_ime_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "BfcacheAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "BfcacheBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "BfcacheGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::BfcacheImeGuard populated = prismd::BuildBfcacheImeGuard(store);
  CheckBfcacheImeGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "multi-profile guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "multi-profile guard_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"bfcache_cross_site_evicted":true,"prerender_fpi_guarded":true,"ime_bounds_letterboxed":true,"virtual_keyboard_clamped":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(prismd::BfcacheImeGuardToJson(populated) == expected_populated_json,
          "multi-profile BfcacheImeGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::BfcacheImeGuard after_delete =
      prismd::BuildBfcacheImeGuard(store);
  CheckBfcacheImeGuardInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete guard_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"bfcache_cross_site_evicted":true,"prerender_fpi_guarded":true,"ime_bounds_letterboxed":true,"virtual_keyboard_clamped":true,"total_profiles":2,"guarded_profiles":2,"guard_pct":100.00})";
  Require(prismd::BfcacheImeGuardToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete BfcacheImeGuardToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-b0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-b0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-b0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-b0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::BfcacheImeGuard partial =
      prismd::BuildBfcacheImeGuard(partial_store);
  CheckBfcacheImeGuardInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.guarded_profiles == 2,
          "partial WAL guarded_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.guard_pct - 66.67) < 1e-9,
          "partial WAL guard_pct should equal 66.67");

  const std::string expected_partial_json =
      R"({"bfcache_cross_site_evicted":true,"prerender_fpi_guarded":true,"ime_bounds_letterboxed":true,"virtual_keyboard_clamped":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(prismd::BfcacheImeGuardToJson(partial) == expected_partial_json,
          "partial BfcacheImeGuardToJson should serialize 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-bz000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-bz000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::BfcacheImeGuard zero_cov =
      prismd::BuildBfcacheImeGuard(zero_store);
  CheckBfcacheImeGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero-coverage WAL guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero-coverage WAL guard_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"bfcache_cross_site_evicted":true,"prerender_fpi_guarded":true,"ime_bounds_letterboxed":true,"virtual_keyboard_clamped":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(prismd::BfcacheImeGuardToJson(zero_cov) == expected_zero_json,
          "zero-coverage BfcacheImeGuardToJson should serialize 0.00");
}

void TestBfcacheImeGuardToJsonCustomAndNonFinite() {
  prismd::BfcacheImeGuard mixed{};
  mixed.bfcache_cross_site_evicted = false;
  mixed.prerender_fpi_guarded = true;
  mixed.ime_bounds_letterboxed = false;
  mixed.virtual_keyboard_clamped = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string expected_mixed =
      R"({"bfcache_cross_site_evicted":false,"prerender_fpi_guarded":true,"ime_bounds_letterboxed":false,"virtual_keyboard_clamped":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(prismd::BfcacheImeGuardToJson(mixed) == expected_mixed,
          "mixed BfcacheImeGuardToJson should serialize all keys accurately");

  prismd::BfcacheImeGuard all_false{};
  all_false.bfcache_cross_site_evicted = false;
  all_false.prerender_fpi_guarded = false;
  all_false.ime_bounds_letterboxed = false;
  all_false.virtual_keyboard_clamped = false;
  all_false.total_profiles = 4;
  all_false.guarded_profiles = 1;
  all_false.guard_pct = 25.25;

  const std::string expected_all_false =
      R"({"bfcache_cross_site_evicted":false,"prerender_fpi_guarded":false,"ime_bounds_letterboxed":false,"virtual_keyboard_clamped":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":25.25})";
  Require(prismd::BfcacheImeGuardToJson(all_false) == expected_all_false,
          "all-false BfcacheImeGuardToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"bfcache_cross_site_evicted":false,"prerender_fpi_guarded":false,"ime_bounds_letterboxed":false,"virtual_keyboard_clamped":false,"total_profiles":4,"guarded_profiles":1,"guard_pct":0.00})";

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::BfcacheImeGuardToJson(all_false) == expected_clamped,
          "BfcacheImeGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(prismd::BfcacheImeGuardToJson(all_false) == expected_clamped,
          "BfcacheImeGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::BfcacheImeGuardToJson(all_false) == expected_clamped,
          "BfcacheImeGuardToJson must clamp -inf guard_pct to 0.00");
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

  const prismd::QpackTicketPartition qpack_baseline =
      prismd::BuildQpackTicketPartition(store);
  const std::string qpack_json_baseline =
      prismd::QpackTicketPartitionToJson(qpack_baseline);
  CheckQpackTicketPartitionInvariants(qpack_baseline);

  const prismd::BfcacheImeGuard bfcache_baseline =
      prismd::BuildBfcacheImeGuard(store);
  const std::string bfcache_json_baseline =
      prismd::BfcacheImeGuardToJson(bfcache_baseline);
  CheckBfcacheImeGuardInvariants(bfcache_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::QpackTicketPartition qpack_repeat =
        prismd::BuildQpackTicketPartition(store);
    CheckQpackTicketPartitionInvariants(qpack_repeat);
    Require(qpack_repeat.qpack_table_partitioned ==
                qpack_baseline.qpack_table_partitioned,
            "repeated QpackTicketPartition qpack_table_partitioned must be deterministic");
    Require(qpack_repeat.tls_ticket_fpi_isolated ==
                qpack_baseline.tls_ticket_fpi_isolated,
            "repeated QpackTicketPartition tls_ticket_fpi_isolated must be deterministic");
    Require(qpack_repeat.webtransport_mtu_clamped ==
                qpack_baseline.webtransport_mtu_clamped,
            "repeated QpackTicketPartition webtransport_mtu_clamped must be deterministic");
    Require(qpack_repeat.total_profiles == qpack_baseline.total_profiles,
            "repeated QpackTicketPartition total_profiles must be deterministic");
    Require(qpack_repeat.isolated_profiles == qpack_baseline.isolated_profiles,
            "repeated QpackTicketPartition isolated_profiles must be deterministic");
    Require(std::fabs(qpack_repeat.isolation_pct -
                      qpack_baseline.isolation_pct) < 1e-9,
            "repeated QpackTicketPartition isolation_pct must be deterministic");
    Require(prismd::QpackTicketPartitionToJson(qpack_repeat) ==
                qpack_json_baseline,
            "repeated QpackTicketPartitionToJson must be byte-for-byte deterministic");

    const prismd::BfcacheImeGuard bfcache_repeat =
        prismd::BuildBfcacheImeGuard(store);
    CheckBfcacheImeGuardInvariants(bfcache_repeat);
    Require(bfcache_repeat.bfcache_cross_site_evicted ==
                bfcache_baseline.bfcache_cross_site_evicted,
            "repeated BfcacheImeGuard bfcache_cross_site_evicted must be deterministic");
    Require(bfcache_repeat.prerender_fpi_guarded ==
                bfcache_baseline.prerender_fpi_guarded,
            "repeated BfcacheImeGuard prerender_fpi_guarded must be deterministic");
    Require(bfcache_repeat.ime_bounds_letterboxed ==
                bfcache_baseline.ime_bounds_letterboxed,
            "repeated BfcacheImeGuard ime_bounds_letterboxed must be deterministic");
    Require(bfcache_repeat.virtual_keyboard_clamped ==
                bfcache_baseline.virtual_keyboard_clamped,
            "repeated BfcacheImeGuard virtual_keyboard_clamped must be deterministic");
    Require(bfcache_repeat.total_profiles == bfcache_baseline.total_profiles,
            "repeated BfcacheImeGuard total_profiles must be deterministic");
    Require(bfcache_repeat.guarded_profiles ==
                bfcache_baseline.guarded_profiles,
            "repeated BfcacheImeGuard guarded_profiles must be deterministic");
    Require(std::fabs(bfcache_repeat.guard_pct - bfcache_baseline.guard_pct) <
                1e-9,
            "repeated BfcacheImeGuard guard_pct must be deterministic");
    Require(prismd::BfcacheImeGuardToJson(bfcache_repeat) ==
                bfcache_json_baseline,
            "repeated BfcacheImeGuardToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestQpackTicketPartitionEmptyStore();
  TestQpackTicketPartitionSingleProfile();
  TestQpackTicketPartitionMultiProfileDeletionAndCoverageMath();
  TestQpackTicketPartitionToJsonCustomAndNonFinite();

  TestBfcacheImeGuardEmptyStore();
  TestBfcacheImeGuardSingleProfile();
  TestBfcacheImeGuardMultiProfileDeletionAndCoverageMath();
  TestBfcacheImeGuardToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_qpack_ticket_and_bfcache_ime","status":"PASS"})"
      << "\n";
  return 0;
}
