// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Audio & WebAuthn Guard Inspector
// and Per-Profile CookieStore, Background Sync, Push, and DoH Isolation Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "audio_webauthn_guard.h"
#include "cookiestore_sync_isolation.h"
#include "profile_store.h"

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
           ("prismd_audio_webauthn_cookiestore_test_" + suffix + "_" +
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

void CheckAudioWebAuthnInvariants(
    const prismd::AudioWebAuthnGuardReport& report) {
  Require(report.biquad_coeff_deterministic,
          "invariant: biquad_coeff_deterministic must be true");
  Require(report.compressor_reduction_clamped,
          "invariant: compressor_reduction_clamped must be true");
  Require(report.webauthn_prf_isolated,
          "invariant: webauthn_prf_isolated must be true");
  Require(report.media_session_coarsened,
          "invariant: media_session_coarsened must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_coverage_pct),
          "invariant: guard_coverage_pct must be finite");
  Require(report.guard_coverage_pct >= 0.0 &&
              report.guard_coverage_pct <= 100.0,
          "invariant: guard_coverage_pct must be in [0.0, 100.0]");
}

void CheckCookieStoreSyncInvariants(
    const prismd::CookieStoreSyncIsolationReport& report) {
  Require(report.cookie_store_fpi_enforced,
          "invariant: cookie_store_fpi_enforced must be true");
  Require(report.background_sync_isolated,
          "invariant: background_sync_isolated must be true");
  Require(report.push_subscription_partitioned,
          "invariant: push_subscription_partitioned must be true");
  Require(report.doh_bootstrap_isolated,
          "invariant: doh_bootstrap_isolated must be true");
  Require(report.isolated_profiles <= report.total_profiles,
          "invariant: isolated_profiles must not exceed total_profiles");
  Require(std::isfinite(report.isolation_coverage_pct),
          "invariant: isolation_coverage_pct must be finite");
  Require(report.isolation_coverage_pct >= 0.0 &&
              report.isolation_coverage_pct <= 100.0,
          "invariant: isolation_coverage_pct must be in [0.0, 100.0]");
}

void TestAudioWebAuthnGuardEmptyStore() {
  const prismd::AudioWebAuthnGuardReport defaults{};
  CheckAudioWebAuthnInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default AudioWebAuthnGuardReport total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default AudioWebAuthnGuardReport guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_coverage_pct - 100.0) < 1e-9,
          "default AudioWebAuthnGuardReport guard_coverage_pct should be 100.0");

  ScopedTempDir temp_dir("audio_webauthn_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::AudioWebAuthnGuardReport report =
      prismd::BuildAudioWebAuthnGuardReport(store);
  CheckAudioWebAuthnInvariants(report);

  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.guarded_profiles == 0,
          "empty store guarded_profiles should be 0");
  Require(std::fabs(report.guard_coverage_pct - 100.0) < 1e-9,
          "empty store guard_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"biquad_coeff_deterministic":true,"compressor_reduction_clamped":true,"webauthn_prf_isolated":true,"media_session_coarsened":true,"total_profiles":0,"guarded_profiles":0,"guard_coverage_pct":100.00})";
  Require(prismd::AudioWebAuthnGuardReportToJson(report) == expected_json,
          "empty AudioWebAuthnGuardReportToJson should match canonical JSON");
}

void TestAudioWebAuthnGuardSingleProfile() {
  ScopedTempDir temp_dir("audio_webauthn_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "AudioSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::AudioWebAuthnGuardReport report =
      prismd::BuildAudioWebAuthnGuardReport(store);
  CheckAudioWebAuthnInvariants(report);

  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.guarded_profiles == 1,
          "single profile guarded_profiles should be 1");
  Require(std::fabs(report.guard_coverage_pct - 100.0) < 1e-9,
          "single profile guard_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"biquad_coeff_deterministic":true,"compressor_reduction_clamped":true,"webauthn_prf_isolated":true,"media_session_coarsened":true,"total_profiles":1,"guarded_profiles":1,"guard_coverage_pct":100.00})";
  Require(prismd::AudioWebAuthnGuardReportToJson(report) == expected_json,
          "single-profile AudioWebAuthnGuardReportToJson should match canonical JSON");
}

void TestAudioWebAuthnGuardMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("audio_webauthn_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "AudioAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "AudioBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "AudioGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::AudioWebAuthnGuardReport populated =
      prismd::BuildAudioWebAuthnGuardReport(store);
  CheckAudioWebAuthnInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.guarded_profiles == 3,
          "multi-profile guarded_profiles should be 3");
  Require(std::fabs(populated.guard_coverage_pct - 100.0) < 1e-9,
          "multi-profile guard_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"biquad_coeff_deterministic":true,"compressor_reduction_clamped":true,"webauthn_prf_isolated":true,"media_session_coarsened":true,"total_profiles":3,"guarded_profiles":3,"guard_coverage_pct":100.00})";
  Require(prismd::AudioWebAuthnGuardReportToJson(populated) ==
              expected_populated_json,
          "multi-profile AudioWebAuthnGuardReportToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::AudioWebAuthnGuardReport after_delete =
      prismd::BuildAudioWebAuthnGuardReport(store);
  CheckAudioWebAuthnInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.guarded_profiles == 2,
          "after delete guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_coverage_pct - 100.0) < 1e-9,
          "after delete guard_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"biquad_coeff_deterministic":true,"compressor_reduction_clamped":true,"webauthn_prf_isolated":true,"media_session_coarsened":true,"total_profiles":2,"guarded_profiles":2,"guard_coverage_pct":100.00})";
  Require(prismd::AudioWebAuthnGuardReportToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete AudioWebAuthnGuardReportToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-a0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-a0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-a0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-a0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::AudioWebAuthnGuardReport partial =
      prismd::BuildAudioWebAuthnGuardReport(partial_store);
  CheckAudioWebAuthnInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.guarded_profiles == 2,
          "partial WAL guarded_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.guard_coverage_pct - (200.0 / 3.0)) < 1e-9,
          "partial WAL guard_coverage_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"biquad_coeff_deterministic":true,"compressor_reduction_clamped":true,"webauthn_prf_isolated":true,"media_session_coarsened":true,"total_profiles":3,"guarded_profiles":2,"guard_coverage_pct":66.67})";
  Require(prismd::AudioWebAuthnGuardReportToJson(partial) ==
              expected_partial_json,
          "partial AudioWebAuthnGuardReportToJson should round guard_coverage_pct to 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-z0000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-z0000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::AudioWebAuthnGuardReport zero_cov =
      prismd::BuildAudioWebAuthnGuardReport(zero_store);
  CheckAudioWebAuthnInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.guarded_profiles == 0,
          "zero-coverage WAL guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_coverage_pct - 0.0) < 1e-9,
          "zero-coverage WAL guard_coverage_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"biquad_coeff_deterministic":true,"compressor_reduction_clamped":true,"webauthn_prf_isolated":true,"media_session_coarsened":true,"total_profiles":2,"guarded_profiles":0,"guard_coverage_pct":0.00})";
  Require(prismd::AudioWebAuthnGuardReportToJson(zero_cov) ==
              expected_zero_json,
          "zero-coverage AudioWebAuthnGuardReportToJson should serialize 0.00");
}

void TestAudioWebAuthnGuardToJsonCustomAndNonFinite() {
  prismd::AudioWebAuthnGuardReport mixed{};
  mixed.biquad_coeff_deterministic = false;
  mixed.compressor_reduction_clamped = true;
  mixed.webauthn_prf_isolated = false;
  mixed.media_session_coarsened = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_coverage_pct = 75.5;

  const std::string expected_mixed =
      R"({"biquad_coeff_deterministic":false,"compressor_reduction_clamped":true,"webauthn_prf_isolated":false,"media_session_coarsened":true,"total_profiles":8,"guarded_profiles":6,"guard_coverage_pct":75.50})";
  Require(prismd::AudioWebAuthnGuardReportToJson(mixed) == expected_mixed,
          "mixed AudioWebAuthnGuardReportToJson should serialize all keys accurately");

  prismd::AudioWebAuthnGuardReport all_false{};
  all_false.biquad_coeff_deterministic = false;
  all_false.compressor_reduction_clamped = false;
  all_false.webauthn_prf_isolated = false;
  all_false.media_session_coarsened = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;
  all_false.guard_coverage_pct = 20.25;

  const std::string expected_all_false =
      R"({"biquad_coeff_deterministic":false,"compressor_reduction_clamped":false,"webauthn_prf_isolated":false,"media_session_coarsened":false,"total_profiles":5,"guarded_profiles":1,"guard_coverage_pct":20.25})";
  Require(prismd::AudioWebAuthnGuardReportToJson(all_false) ==
              expected_all_false,
          "all-false AudioWebAuthnGuardReportToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"biquad_coeff_deterministic":false,"compressor_reduction_clamped":false,"webauthn_prf_isolated":false,"media_session_coarsened":false,"total_profiles":5,"guarded_profiles":1,"guard_coverage_pct":0.00})";

  all_false.guard_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::AudioWebAuthnGuardReportToJson(all_false) == expected_clamped,
          "AudioWebAuthnGuardReportToJson must clamp NaN guard_coverage_pct to 0.00");

  all_false.guard_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::AudioWebAuthnGuardReportToJson(all_false) == expected_clamped,
          "AudioWebAuthnGuardReportToJson must clamp +inf guard_coverage_pct to 0.00");

  all_false.guard_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::AudioWebAuthnGuardReportToJson(all_false) == expected_clamped,
          "AudioWebAuthnGuardReportToJson must clamp -inf guard_coverage_pct to 0.00");
}

void TestCookieStoreSyncIsolationEmptyStore() {
  const prismd::CookieStoreSyncIsolationReport defaults{};
  CheckCookieStoreSyncInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default CookieStoreSyncIsolationReport total_profiles should be 0");
  Require(defaults.isolated_profiles == 0,
          "default CookieStoreSyncIsolationReport isolated_profiles should be 0");
  Require(std::fabs(defaults.isolation_coverage_pct - 100.0) < 1e-9,
          "default CookieStoreSyncIsolationReport isolation_coverage_pct should be 100.0");

  ScopedTempDir temp_dir("cookiestore_sync_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::CookieStoreSyncIsolationReport report =
      prismd::BuildCookieStoreSyncIsolationReport(store);
  CheckCookieStoreSyncInvariants(report);

  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.isolated_profiles == 0,
          "empty store isolated_profiles should be 0");
  Require(std::fabs(report.isolation_coverage_pct - 100.0) < 1e-9,
          "empty store isolation_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"cookie_store_fpi_enforced":true,"background_sync_isolated":true,"push_subscription_partitioned":true,"doh_bootstrap_isolated":true,"total_profiles":0,"isolated_profiles":0,"isolation_coverage_pct":100.00})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(report) == expected_json,
          "empty CookieStoreSyncIsolationReportToJson should match canonical JSON");
}

void TestCookieStoreSyncIsolationSingleProfile() {
  ScopedTempDir temp_dir("cookiestore_sync_single");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CookieSolo", "real-windows11-rtx4070-us", "chromium");
  Require(!p1.id.empty(), "created single profile id should be non-empty");
  Require(!p1.anchor_id.empty(),
          "created single profile anchor_id should be non-empty");

  const prismd::CookieStoreSyncIsolationReport report =
      prismd::BuildCookieStoreSyncIsolationReport(store);
  CheckCookieStoreSyncInvariants(report);

  Require(report.total_profiles == 1,
          "single profile total_profiles should be 1");
  Require(report.isolated_profiles == 1,
          "single profile isolated_profiles should be 1");
  Require(std::fabs(report.isolation_coverage_pct - 100.0) < 1e-9,
          "single profile isolation_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"cookie_store_fpi_enforced":true,"background_sync_isolated":true,"push_subscription_partitioned":true,"doh_bootstrap_isolated":true,"total_profiles":1,"isolated_profiles":1,"isolation_coverage_pct":100.00})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(report) == expected_json,
          "single-profile CookieStoreSyncIsolationReportToJson should match canonical JSON");
}

void TestCookieStoreSyncIsolationMultiProfileDeletionAndCoverageMath() {
  ScopedTempDir temp_dir("cookiestore_sync_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CookieAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "CookieBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "CookieGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created multi-profile ids should be non-empty");

  const prismd::CookieStoreSyncIsolationReport populated =
      prismd::BuildCookieStoreSyncIsolationReport(store);
  CheckCookieStoreSyncInvariants(populated);
  Require(populated.total_profiles == 3,
          "multi-profile total_profiles should be 3");
  Require(populated.isolated_profiles == 3,
          "multi-profile isolated_profiles should be 3");
  Require(std::fabs(populated.isolation_coverage_pct - 100.0) < 1e-9,
          "multi-profile isolation_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"cookie_store_fpi_enforced":true,"background_sync_isolated":true,"push_subscription_partitioned":true,"doh_bootstrap_isolated":true,"total_profiles":3,"isolated_profiles":3,"isolation_coverage_pct":100.00})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(populated) ==
              expected_populated_json,
          "multi-profile CookieStoreSyncIsolationReportToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::CookieStoreSyncIsolationReport after_delete =
      prismd::BuildCookieStoreSyncIsolationReport(store);
  CheckCookieStoreSyncInvariants(after_delete);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.isolated_profiles == 2,
          "after delete isolated_profiles should be 2");
  Require(std::fabs(after_delete.isolation_coverage_pct - 100.0) < 1e-9,
          "after delete isolation_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"cookie_store_fpi_enforced":true,"background_sync_isolated":true,"push_subscription_partitioned":true,"doh_bootstrap_isolated":true,"total_profiles":2,"isolated_profiles":2,"isolation_coverage_pct":100.00})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete CookieStoreSyncIsolationReportToJson should match canonical JSON");

  // Verify partial coverage math when an active profile lacks an anchor_id.
  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-c0000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-c0000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-08T00:00:01Z\t0\n"
      "prof-c0000003\tUnanchoredThree\t\tchromium\t2026-12-08T00:00:02Z\t0\n"
      "prof-c0000004\tDeletedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-08T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::CookieStoreSyncIsolationReport partial =
      prismd::BuildCookieStoreSyncIsolationReport(partial_store);
  CheckCookieStoreSyncInvariants(partial);
  Require(partial.total_profiles == 3,
          "partial WAL total_profiles should count only non-deleted profiles");
  Require(partial.isolated_profiles == 2,
          "partial WAL isolated_profiles should exclude empty anchor_id");
  Require(std::fabs(partial.isolation_coverage_pct - (200.0 / 3.0)) < 1e-9,
          "partial WAL isolation_coverage_pct should equal 200.0 / 3.0");

  const std::string expected_partial_json =
      R"({"cookie_store_fpi_enforced":true,"background_sync_isolated":true,"push_subscription_partitioned":true,"doh_bootstrap_isolated":true,"total_profiles":3,"isolated_profiles":2,"isolation_coverage_pct":66.67})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(partial) ==
              expected_partial_json,
          "partial CookieStoreSyncIsolationReportToJson should round isolation_coverage_pct to 66.67");

  // Verify 0.00% coverage when all active profiles lack an anchor_id.
  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-k0000001\tUnanchoredA\t\tchromium\t2026-12-08T00:00:00Z\t0\n"
      "prof-k0000002\tUnanchoredB\t\tgecko\t2026-12-08T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::CookieStoreSyncIsolationReport zero_cov =
      prismd::BuildCookieStoreSyncIsolationReport(zero_store);
  CheckCookieStoreSyncInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero-coverage WAL total_profiles should be 2");
  Require(zero_cov.isolated_profiles == 0,
          "zero-coverage WAL isolated_profiles should be 0");
  Require(std::fabs(zero_cov.isolation_coverage_pct - 0.0) < 1e-9,
          "zero-coverage WAL isolation_coverage_pct should be 0.0");

  const std::string expected_zero_json =
      R"({"cookie_store_fpi_enforced":true,"background_sync_isolated":true,"push_subscription_partitioned":true,"doh_bootstrap_isolated":true,"total_profiles":2,"isolated_profiles":0,"isolation_coverage_pct":0.00})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(zero_cov) ==
              expected_zero_json,
          "zero-coverage CookieStoreSyncIsolationReportToJson should serialize 0.00");
}

void TestCookieStoreSyncIsolationToJsonCustomAndNonFinite() {
  prismd::CookieStoreSyncIsolationReport mixed{};
  mixed.cookie_store_fpi_enforced = false;
  mixed.background_sync_isolated = true;
  mixed.push_subscription_partitioned = false;
  mixed.doh_bootstrap_isolated = true;
  mixed.total_profiles = 8;
  mixed.isolated_profiles = 6;
  mixed.isolation_coverage_pct = 75.5;

  const std::string expected_mixed =
      R"({"cookie_store_fpi_enforced":false,"background_sync_isolated":true,"push_subscription_partitioned":false,"doh_bootstrap_isolated":true,"total_profiles":8,"isolated_profiles":6,"isolation_coverage_pct":75.50})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(mixed) == expected_mixed,
          "mixed CookieStoreSyncIsolationReportToJson should serialize all keys accurately");

  prismd::CookieStoreSyncIsolationReport all_false{};
  all_false.cookie_store_fpi_enforced = false;
  all_false.background_sync_isolated = false;
  all_false.push_subscription_partitioned = false;
  all_false.doh_bootstrap_isolated = false;
  all_false.total_profiles = 4;
  all_false.isolated_profiles = 1;
  all_false.isolation_coverage_pct = 25.25;

  const std::string expected_all_false =
      R"({"cookie_store_fpi_enforced":false,"background_sync_isolated":false,"push_subscription_partitioned":false,"doh_bootstrap_isolated":false,"total_profiles":4,"isolated_profiles":1,"isolation_coverage_pct":25.25})";
  Require(prismd::CookieStoreSyncIsolationReportToJson(all_false) ==
              expected_all_false,
          "all-false CookieStoreSyncIsolationReportToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"cookie_store_fpi_enforced":false,"background_sync_isolated":false,"push_subscription_partitioned":false,"doh_bootstrap_isolated":false,"total_profiles":4,"isolated_profiles":1,"isolation_coverage_pct":0.00})";

  all_false.isolation_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::CookieStoreSyncIsolationReportToJson(all_false) ==
              expected_clamped,
          "CookieStoreSyncIsolationReportToJson must clamp NaN isolation_coverage_pct to 0.00");

  all_false.isolation_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::CookieStoreSyncIsolationReportToJson(all_false) ==
              expected_clamped,
          "CookieStoreSyncIsolationReportToJson must clamp +inf isolation_coverage_pct to 0.00");

  all_false.isolation_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::CookieStoreSyncIsolationReportToJson(all_false) ==
              expected_clamped,
          "CookieStoreSyncIsolationReportToJson must clamp -inf isolation_coverage_pct to 0.00");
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

  const prismd::AudioWebAuthnGuardReport audio_baseline =
      prismd::BuildAudioWebAuthnGuardReport(store);
  const std::string audio_json_baseline =
      prismd::AudioWebAuthnGuardReportToJson(audio_baseline);
  CheckAudioWebAuthnInvariants(audio_baseline);

  const prismd::CookieStoreSyncIsolationReport cookie_baseline =
      prismd::BuildCookieStoreSyncIsolationReport(store);
  const std::string cookie_json_baseline =
      prismd::CookieStoreSyncIsolationReportToJson(cookie_baseline);
  CheckCookieStoreSyncInvariants(cookie_baseline);

  for (int i = 0; i < 5; ++i) {
    const prismd::AudioWebAuthnGuardReport audio_repeat =
        prismd::BuildAudioWebAuthnGuardReport(store);
    CheckAudioWebAuthnInvariants(audio_repeat);
    Require(audio_repeat.biquad_coeff_deterministic ==
                audio_baseline.biquad_coeff_deterministic,
            "repeated AudioWebAuthnGuardReport biquad_coeff_deterministic must be deterministic");
    Require(audio_repeat.compressor_reduction_clamped ==
                audio_baseline.compressor_reduction_clamped,
            "repeated AudioWebAuthnGuardReport compressor_reduction_clamped must be deterministic");
    Require(audio_repeat.webauthn_prf_isolated ==
                audio_baseline.webauthn_prf_isolated,
            "repeated AudioWebAuthnGuardReport webauthn_prf_isolated must be deterministic");
    Require(audio_repeat.media_session_coarsened ==
                audio_baseline.media_session_coarsened,
            "repeated AudioWebAuthnGuardReport media_session_coarsened must be deterministic");
    Require(audio_repeat.total_profiles == audio_baseline.total_profiles,
            "repeated AudioWebAuthnGuardReport total_profiles must be deterministic");
    Require(audio_repeat.guarded_profiles == audio_baseline.guarded_profiles,
            "repeated AudioWebAuthnGuardReport guarded_profiles must be deterministic");
    Require(std::fabs(audio_repeat.guard_coverage_pct -
                      audio_baseline.guard_coverage_pct) < 1e-9,
            "repeated AudioWebAuthnGuardReport guard_coverage_pct must be deterministic");
    Require(prismd::AudioWebAuthnGuardReportToJson(audio_repeat) ==
                audio_json_baseline,
            "repeated AudioWebAuthnGuardReportToJson must be byte-for-byte deterministic");

    const prismd::CookieStoreSyncIsolationReport cookie_repeat =
        prismd::BuildCookieStoreSyncIsolationReport(store);
    CheckCookieStoreSyncInvariants(cookie_repeat);
    Require(cookie_repeat.cookie_store_fpi_enforced ==
                cookie_baseline.cookie_store_fpi_enforced,
            "repeated CookieStoreSyncIsolationReport cookie_store_fpi_enforced must be deterministic");
    Require(cookie_repeat.background_sync_isolated ==
                cookie_baseline.background_sync_isolated,
            "repeated CookieStoreSyncIsolationReport background_sync_isolated must be deterministic");
    Require(cookie_repeat.push_subscription_partitioned ==
                cookie_baseline.push_subscription_partitioned,
            "repeated CookieStoreSyncIsolationReport push_subscription_partitioned must be deterministic");
    Require(cookie_repeat.doh_bootstrap_isolated ==
                cookie_baseline.doh_bootstrap_isolated,
            "repeated CookieStoreSyncIsolationReport doh_bootstrap_isolated must be deterministic");
    Require(cookie_repeat.total_profiles == cookie_baseline.total_profiles,
            "repeated CookieStoreSyncIsolationReport total_profiles must be deterministic");
    Require(cookie_repeat.isolated_profiles ==
                cookie_baseline.isolated_profiles,
            "repeated CookieStoreSyncIsolationReport isolated_profiles must be deterministic");
    Require(std::fabs(cookie_repeat.isolation_coverage_pct -
                      cookie_baseline.isolation_coverage_pct) < 1e-9,
            "repeated CookieStoreSyncIsolationReport isolation_coverage_pct must be deterministic");
    Require(prismd::CookieStoreSyncIsolationReportToJson(cookie_repeat) ==
                cookie_json_baseline,
            "repeated CookieStoreSyncIsolationReportToJson must be byte-for-byte deterministic");
  }
}

}  // namespace

int main() {
  TestAudioWebAuthnGuardEmptyStore();
  TestAudioWebAuthnGuardSingleProfile();
  TestAudioWebAuthnGuardMultiProfileDeletionAndCoverageMath();
  TestAudioWebAuthnGuardToJsonCustomAndNonFinite();

  TestCookieStoreSyncIsolationEmptyStore();
  TestCookieStoreSyncIsolationSingleProfile();
  TestCookieStoreSyncIsolationMultiProfileDeletionAndCoverageMath();
  TestCookieStoreSyncIsolationToJsonCustomAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout
      << R"({"suite":"prismd_audio_webauthn_and_cookiestore_sync","status":"PASS"})"
      << "\n";
  return 0;
}
