// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile WebAudio FFT Entropy Guard Inspector
// and QUIC Transport Parameter Ordering Audit Inspector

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
#include "quic_transport_order_audit.h"
#include "webaudio_fft_entropy_guard.h"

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
           ("prismd_webaudio_fft_quic_transport_test_" + suffix + "_" +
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

void CheckWebAudioFftEntropyGuardInvariants(
    const prismd::WebAudioFftEntropyGuardReport& report) {
  Require(report.fft_bin_db_clamped,
          "invariant: fft_bin_db_clamped must be true");
  Require(report.biquad_response_deterministic,
          "invariant: biquad_response_deterministic must be true");
  Require(report.offline_context_noise_seeded,
          "invariant: offline_context_noise_seeded must be true");
  Require(report.sample_rate_os_coherent,
          "invariant: sample_rate_os_coherent must be true");
  Require(report.guarded_profiles <= report.total_profiles,
          "invariant: guarded_profiles must not exceed total_profiles");
  Require(std::isfinite(report.guard_pct),
          "invariant: guard_pct must be finite");
  Require(report.guard_pct >= 0.0 && report.guard_pct <= 100.0,
          "invariant: guard_pct must be in [0.0, 100.0]");
}

void CheckWebAudioFftEntropyGuardJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "WebAudioFftEntropyGuardReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "WebAudioFftEntropyGuardReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "WebAudioFftEntropyGuardReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "fft_bin_db_clamped",
                        "missing fft_bin_db_clamped key");
  RequireJsonKeyPresent(json, "biquad_response_deterministic",
                        "missing biquad_response_deterministic key");
  RequireJsonKeyPresent(json, "offline_context_noise_seeded",
                        "missing offline_context_noise_seeded key");
  RequireJsonKeyPresent(json, "sample_rate_os_coherent",
                        "missing sample_rate_os_coherent key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "guarded_profiles",
                        "missing guarded_profiles key");
  RequireJsonKeyPresent(json, "guard_pct", "missing guard_pct key");
}

void CheckQuicTransportOrderAuditInvariants(
    const prismd::QuicTransportOrderAuditReport& report) {
  Require(report.transport_params_canonical,
          "invariant: transport_params_canonical must be true");
  Require(report.grease_param_randomized_bounded,
          "invariant: grease_param_randomized_bounded must be true");
  Require(report.initial_max_data_quantized,
          "invariant: initial_max_data_quantized must be true");
  Require(report.zero_rtt_replay_disabled,
          "invariant: zero_rtt_replay_disabled must be true");
  Require(report.audited_profiles <= report.total_profiles,
          "invariant: audited_profiles must not exceed total_profiles");
  Require(std::isfinite(report.audit_pct),
          "invariant: audit_pct must be finite");
  Require(report.audit_pct >= 0.0 && report.audit_pct <= 100.0,
          "invariant: audit_pct must be in [0.0, 100.0]");
}

void CheckQuicTransportOrderAuditJsonKeys(const std::string& json) {
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "QuicTransportOrderAuditReport JSON must be a JSON object");
  RequireNoRawControlChars(
      json,
      "QuicTransportOrderAuditReport JSON must contain no raw control bytes");
  RequireNoNonFiniteTokens(
      json, "QuicTransportOrderAuditReport JSON must not contain NaN or Inf");
  RequireJsonKeyPresent(json, "transport_params_canonical",
                        "missing transport_params_canonical key");
  RequireJsonKeyPresent(json, "grease_param_randomized_bounded",
                        "missing grease_param_randomized_bounded key");
  RequireJsonKeyPresent(json, "initial_max_data_quantized",
                        "missing initial_max_data_quantized key");
  RequireJsonKeyPresent(json, "zero_rtt_replay_disabled",
                        "missing zero_rtt_replay_disabled key");
  RequireJsonKeyPresent(json, "total_profiles", "missing total_profiles key");
  RequireJsonKeyPresent(json, "audited_profiles",
                        "missing audited_profiles key");
  RequireJsonKeyPresent(json, "audit_pct", "missing audit_pct key");
}

void TestWebAudioFftEntropyGuardEmptyStore() {
  const prismd::WebAudioFftEntropyGuardReport defaults{};
  CheckWebAudioFftEntropyGuardInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default WebAudioFftEntropyGuardReport total_profiles should be 0");
  Require(defaults.guarded_profiles == 0,
          "default WebAudioFftEntropyGuardReport guarded_profiles should be 0");
  Require(std::fabs(defaults.guard_pct - 100.0) < 1e-9,
          "default WebAudioFftEntropyGuardReport guard_pct should be 100.0");

  ScopedTempDir temp_dir("webaudio_fft_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::WebAudioFftEntropyGuardReport report =
      prismd::BuildWebAudioFftEntropyGuard(store);
  CheckWebAudioFftEntropyGuardInvariants(report);
  Require(
      report.total_profiles == 0,
      "empty store WebAudioFftEntropyGuardReport total_profiles should be 0");
  Require(
      report.guarded_profiles == 0,
      "empty store WebAudioFftEntropyGuardReport guarded_profiles should be 0");
  Require(std::fabs(report.guard_pct - 100.0) < 1e-9,
          "empty store WebAudioFftEntropyGuardReport guard_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::WebAudioFftEntropyGuardToJson(report);
  CheckWebAudioFftEntropyGuardJsonKeys(member_json);
  Require(
      member_json == helper_json,
      "WebAudioFftEntropyGuardToJson must match report.ToJson() on empty store");
  const std::string expected_json =
      R"({"fft_bin_db_clamped":true,"biquad_response_deterministic":true,"offline_context_noise_seeded":true,"sample_rate_os_coherent":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})";
  Require(helper_json == expected_json,
          "empty WebAudioFftEntropyGuardToJson should match canonical JSON");
}

void TestWebAudioFftEntropyGuardPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("webaudio_fft_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "WebAudioAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "WebAudioBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "WebAudioGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::WebAudioFftEntropyGuardReport populated =
      prismd::BuildWebAudioFftEntropyGuard(store);
  CheckWebAudioFftEntropyGuardInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated WebAudioFftEntropyGuardReport total_profiles should be 3");
  Require(
      populated.guarded_profiles == 3,
      "populated WebAudioFftEntropyGuardReport guarded_profiles should be 3");
  Require(std::fabs(populated.guard_pct - 100.0) < 1e-9,
          "populated WebAudioFftEntropyGuardReport guard_pct should be 100.0");

  const std::string populated_json =
      prismd::WebAudioFftEntropyGuardToJson(populated);
  CheckWebAudioFftEntropyGuardJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated WebAudioFftEntropyGuardToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"fft_bin_db_clamped":true,"biquad_response_deterministic":true,"offline_context_noise_seeded":true,"sample_rate_os_coherent":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated WebAudioFftEntropyGuardToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::WebAudioFftEntropyGuardReport after_delete =
      prismd::BuildWebAudioFftEntropyGuard(store);
  CheckWebAudioFftEntropyGuardInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete WebAudioFftEntropyGuardReport total_profiles should be 2");
  Require(
      after_delete.guarded_profiles == 2,
      "after delete WebAudioFftEntropyGuardReport guarded_profiles should be 2");
  Require(std::fabs(after_delete.guard_pct - 100.0) < 1e-9,
          "after delete WebAudioFftEntropyGuardReport guard_pct should remain "
          "100.0");
  Require(prismd::WebAudioFftEntropyGuardToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete WebAudioFftEntropyGuardToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-wa000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-wa000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-wa000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-wa000004\tArchivedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::WebAudioFftEntropyGuardReport partial =
      prismd::BuildWebAudioFftEntropyGuard(partial_store);
  CheckWebAudioFftEntropyGuardInvariants(partial);
  Require(
      partial.total_profiles == 3,
      "partial WAL WebAudioFftEntropyGuardReport total_profiles should be 3");
  Require(
      partial.guarded_profiles == 2,
      "partial WAL WebAudioFftEntropyGuardReport guarded_profiles should be 2");
  Require(
      std::fabs(partial.guard_pct - 66.67) < 1e-9,
      "partial WAL WebAudioFftEntropyGuardReport guard_pct should equal 66.67");

  const std::string partial_json =
      prismd::WebAudioFftEntropyGuardToJson(partial);
  CheckWebAudioFftEntropyGuardJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial WebAudioFftEntropyGuardToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"fft_bin_db_clamped":true,"biquad_response_deterministic":true,"offline_context_noise_seeded":true,"sample_rate_os_coherent":true,"total_profiles":3,"guarded_profiles":2,"guard_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial WebAudioFftEntropyGuardToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-waz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-waz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::WebAudioFftEntropyGuardReport zero_cov =
      prismd::BuildWebAudioFftEntropyGuard(zero_store);
  CheckWebAudioFftEntropyGuardInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL WebAudioFftEntropyGuardReport total_profiles should be 2");
  Require(
      zero_cov.guarded_profiles == 0,
      "zero WAL WebAudioFftEntropyGuardReport guarded_profiles should be 0");
  Require(std::fabs(zero_cov.guard_pct - 0.0) < 1e-9,
          "zero WAL WebAudioFftEntropyGuardReport guard_pct should be 0.0");

  const std::string zero_json = prismd::WebAudioFftEntropyGuardToJson(zero_cov);
  CheckWebAudioFftEntropyGuardJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero WebAudioFftEntropyGuardToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"fft_bin_db_clamped":true,"biquad_response_deterministic":true,"offline_context_noise_seeded":true,"sample_rate_os_coherent":true,"total_profiles":2,"guarded_profiles":0,"guard_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero WebAudioFftEntropyGuardToJson should serialize 0.00");

  const std::filesystem::path all_deleted_dir = temp_dir.path / "deleted_wal";
  WriteProfilesWal(
      all_deleted_dir,
      "prof-wad00001\tArchivedA\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t1\n"
      "prof-wad00002\tArchivedB\t\tgecko\t2026-12-09T00:00:01Z\t1\n");
  prismd::ProfileStore all_deleted_store(all_deleted_dir);

  const prismd::WebAudioFftEntropyGuardReport all_deleted =
      prismd::BuildWebAudioFftEntropyGuard(all_deleted_store);
  CheckWebAudioFftEntropyGuardInvariants(all_deleted);
  Require(
      all_deleted.total_profiles == 0,
      "all-deleted WAL WebAudioFftEntropyGuardReport total_profiles should be "
      "0");
  Require(
      all_deleted.guarded_profiles == 0,
      "all-deleted WAL WebAudioFftEntropyGuardReport guarded_profiles should "
      "be 0");
  Require(
      std::fabs(all_deleted.guard_pct - 100.0) < 1e-9,
      "all-deleted WAL WebAudioFftEntropyGuardReport guard_pct should be "
      "100.0");
  CheckWebAudioFftEntropyGuardJsonKeys(all_deleted.ToJson());
}

void TestWebAudioFftEntropyGuardToJsonParityAndNonFinite() {
  prismd::WebAudioFftEntropyGuardReport mixed{};
  mixed.fft_bin_db_clamped = false;
  mixed.biquad_response_deterministic = true;
  mixed.offline_context_noise_seeded = false;
  mixed.sample_rate_os_coherent = true;
  mixed.total_profiles = 8;
  mixed.guarded_profiles = 6;
  mixed.guard_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::WebAudioFftEntropyGuardToJson(mixed);
  CheckWebAudioFftEntropyGuardJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed WebAudioFftEntropyGuardToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"fft_bin_db_clamped":false,"biquad_response_deterministic":true,"offline_context_noise_seeded":false,"sample_rate_os_coherent":true,"total_profiles":8,"guarded_profiles":6,"guard_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed WebAudioFftEntropyGuardToJson should serialize all keys");

  prismd::WebAudioFftEntropyGuardReport all_false{};
  all_false.fft_bin_db_clamped = false;
  all_false.biquad_response_deterministic = false;
  all_false.offline_context_noise_seeded = false;
  all_false.sample_rate_os_coherent = false;
  all_false.total_profiles = 5;
  all_false.guarded_profiles = 1;

  const std::string expected_zero =
      R"({"fft_bin_db_clamped":false,"biquad_response_deterministic":false,"offline_context_noise_seeded":false,"sample_rate_os_coherent":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":0.00})";
  const std::string expected_hundred =
      R"({"fft_bin_db_clamped":false,"biquad_response_deterministic":false,"offline_context_noise_seeded":false,"sample_rate_os_coherent":false,"total_profiles":5,"guarded_profiles":1,"guard_pct":100.00})";

  all_false.guard_pct = 142.75;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::WebAudioFftEntropyGuardToJson(all_false) ==
                  expected_hundred,
          "WebAudioFftEntropyGuardToJson must clamp >100 guard_pct");

  all_false.guard_pct = -12.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebAudioFftEntropyGuardToJson(all_false) == expected_zero,
          "WebAudioFftEntropyGuardToJson must clamp <0 guard_pct");

  all_false.guard_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebAudioFftEntropyGuardToJson(all_false) == expected_zero,
          "WebAudioFftEntropyGuardToJson must clamp NaN guard_pct to 0.00");

  all_false.guard_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebAudioFftEntropyGuardToJson(all_false) == expected_zero,
          "WebAudioFftEntropyGuardToJson must clamp +inf guard_pct to 0.00");

  all_false.guard_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebAudioFftEntropyGuardToJson(all_false) == expected_zero,
          "WebAudioFftEntropyGuardToJson must clamp -inf guard_pct to 0.00");

  all_false.guard_pct = -0.0;
  Require(all_false.ToJson() == expected_zero &&
              prismd::WebAudioFftEntropyGuardToJson(all_false) == expected_zero,
          "WebAudioFftEntropyGuardToJson must normalize -0.0 guard_pct to "
          "0.00");
}

void TestQuicTransportOrderAuditEmptyStore() {
  const prismd::QuicTransportOrderAuditReport defaults{};
  CheckQuicTransportOrderAuditInvariants(defaults);
  Require(defaults.total_profiles == 0,
          "default QuicTransportOrderAuditReport total_profiles should be 0");
  Require(defaults.audited_profiles == 0,
          "default QuicTransportOrderAuditReport audited_profiles should be 0");
  Require(std::fabs(defaults.audit_pct - 100.0) < 1e-9,
          "default QuicTransportOrderAuditReport audit_pct should be 100.0");

  ScopedTempDir temp_dir("quic_transport_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::QuicTransportOrderAuditReport report =
      prismd::BuildQuicTransportOrderAudit(store);
  CheckQuicTransportOrderAuditInvariants(report);
  Require(
      report.total_profiles == 0,
      "empty store QuicTransportOrderAuditReport total_profiles should be 0");
  Require(
      report.audited_profiles == 0,
      "empty store QuicTransportOrderAuditReport audited_profiles should be 0");
  Require(
      std::fabs(report.audit_pct - 100.0) < 1e-9,
      "empty store QuicTransportOrderAuditReport audit_pct should be 100.0");

  const std::string member_json = report.ToJson();
  const std::string helper_json = prismd::QuicTransportOrderAuditToJson(report);
  CheckQuicTransportOrderAuditJsonKeys(member_json);
  Require(
      member_json == helper_json,
      "QuicTransportOrderAuditToJson must match report.ToJson() on empty "
      "store");
  const std::string expected_json =
      R"({"transport_params_canonical":true,"grease_param_randomized_bounded":true,"initial_max_data_quantized":true,"zero_rtt_replay_disabled":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})";
  Require(helper_json == expected_json,
          "empty QuicTransportOrderAuditToJson should match canonical JSON");
}

void TestQuicTransportOrderAuditPopulatedAndCoverageMath() {
  ScopedTempDir temp_dir("quic_transport_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "QuicOrderAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "QuicOrderBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "QuicOrderGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::QuicTransportOrderAuditReport populated =
      prismd::BuildQuicTransportOrderAudit(store);
  CheckQuicTransportOrderAuditInvariants(populated);
  Require(populated.total_profiles == 3,
          "populated QuicTransportOrderAuditReport total_profiles should be 3");
  Require(
      populated.audited_profiles == 3,
      "populated QuicTransportOrderAuditReport audited_profiles should be 3");
  Require(std::fabs(populated.audit_pct - 100.0) < 1e-9,
          "populated QuicTransportOrderAuditReport audit_pct should be 100.0");

  const std::string populated_json =
      prismd::QuicTransportOrderAuditToJson(populated);
  CheckQuicTransportOrderAuditJsonKeys(populated_json);
  Require(populated_json == populated.ToJson(),
          "populated QuicTransportOrderAuditToJson must match ToJson()");
  const std::string expected_populated_json =
      R"({"transport_params_canonical":true,"grease_param_randomized_bounded":true,"initial_max_data_quantized":true,"zero_rtt_replay_disabled":true,"total_profiles":3,"audited_profiles":3,"audit_pct":100.00})";
  Require(populated_json == expected_populated_json,
          "populated QuicTransportOrderAuditToJson should match canonical "
          "JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::QuicTransportOrderAuditReport after_delete =
      prismd::BuildQuicTransportOrderAudit(store);
  CheckQuicTransportOrderAuditInvariants(after_delete);
  Require(
      after_delete.total_profiles == 2,
      "after delete QuicTransportOrderAuditReport total_profiles should be 2");
  Require(
      after_delete.audited_profiles == 2,
      "after delete QuicTransportOrderAuditReport audited_profiles should be "
      "2");
  Require(
      std::fabs(after_delete.audit_pct - 100.0) < 1e-9,
      "after delete QuicTransportOrderAuditReport audit_pct should be 100.0");
  Require(prismd::QuicTransportOrderAuditToJson(after_delete) ==
              after_delete.ToJson(),
          "after delete QuicTransportOrderAuditToJson must match ToJson()");

  const std::filesystem::path partial_dir = temp_dir.path / "partial_wal";
  WriteProfilesWal(
      partial_dir,
      "prof-qt000001\tAnchoredOne\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-qt000002\tAnchoredTwo\treal-macos15-m3pro-us\tgecko\t2026-12-09T00:00:01Z\t0\n"
      "prof-qt000003\tUnanchoredThree\t\tchromium\t2026-12-09T00:00:02Z\t0\n"
      "prof-qt000004\tArchivedFour\treal-ubuntu24-rtx4060-de\tchromium\t2026-12-09T00:00:03Z\t1\n");
  prismd::ProfileStore partial_store(partial_dir);

  const prismd::QuicTransportOrderAuditReport partial =
      prismd::BuildQuicTransportOrderAudit(partial_store);
  CheckQuicTransportOrderAuditInvariants(partial);
  Require(
      partial.total_profiles == 3,
      "partial WAL QuicTransportOrderAuditReport total_profiles should be 3");
  Require(
      partial.audited_profiles == 2,
      "partial WAL QuicTransportOrderAuditReport audited_profiles should be 2");
  Require(
      std::fabs(partial.audit_pct - 66.67) < 1e-9,
      "partial WAL QuicTransportOrderAuditReport audit_pct should equal 66.67");

  const std::string partial_json =
      prismd::QuicTransportOrderAuditToJson(partial);
  CheckQuicTransportOrderAuditJsonKeys(partial_json);
  Require(partial_json == partial.ToJson(),
          "partial QuicTransportOrderAuditToJson must match ToJson()");
  const std::string expected_partial_json =
      R"({"transport_params_canonical":true,"grease_param_randomized_bounded":true,"initial_max_data_quantized":true,"zero_rtt_replay_disabled":true,"total_profiles":3,"audited_profiles":2,"audit_pct":66.67})";
  Require(partial_json == expected_partial_json,
          "partial QuicTransportOrderAuditToJson should serialize 66.67");

  const std::filesystem::path zero_dir = temp_dir.path / "zero_wal";
  WriteProfilesWal(
      zero_dir,
      "prof-qtz00001\tUnanchoredA\t\tchromium\t2026-12-09T00:00:00Z\t0\n"
      "prof-qtz00002\tUnanchoredB\t\tgecko\t2026-12-09T00:00:01Z\t0\n");
  prismd::ProfileStore zero_store(zero_dir);

  const prismd::QuicTransportOrderAuditReport zero_cov =
      prismd::BuildQuicTransportOrderAudit(zero_store);
  CheckQuicTransportOrderAuditInvariants(zero_cov);
  Require(zero_cov.total_profiles == 2,
          "zero WAL QuicTransportOrderAuditReport total_profiles should be 2");
  Require(
      zero_cov.audited_profiles == 0,
      "zero WAL QuicTransportOrderAuditReport audited_profiles should be 0");
  Require(std::fabs(zero_cov.audit_pct - 0.0) < 1e-9,
          "zero WAL QuicTransportOrderAuditReport audit_pct should be 0.0");

  const std::string zero_json = prismd::QuicTransportOrderAuditToJson(zero_cov);
  CheckQuicTransportOrderAuditJsonKeys(zero_json);
  Require(zero_json == zero_cov.ToJson(),
          "zero QuicTransportOrderAuditToJson must match ToJson()");
  const std::string expected_zero_json =
      R"({"transport_params_canonical":true,"grease_param_randomized_bounded":true,"initial_max_data_quantized":true,"zero_rtt_replay_disabled":true,"total_profiles":2,"audited_profiles":0,"audit_pct":0.00})";
  Require(zero_json == expected_zero_json,
          "zero QuicTransportOrderAuditToJson should serialize 0.00");

  const std::filesystem::path all_deleted_dir = temp_dir.path / "deleted_wal";
  WriteProfilesWal(
      all_deleted_dir,
      "prof-qtd00001\tArchivedA\treal-windows11-rtx4070-us\tchromium\t2026-12-09T00:00:00Z\t1\n"
      "prof-qtd00002\tArchivedB\t\tgecko\t2026-12-09T00:00:01Z\t1\n");
  prismd::ProfileStore all_deleted_store(all_deleted_dir);

  const prismd::QuicTransportOrderAuditReport all_deleted =
      prismd::BuildQuicTransportOrderAudit(all_deleted_store);
  CheckQuicTransportOrderAuditInvariants(all_deleted);
  Require(
      all_deleted.total_profiles == 0,
      "all-deleted WAL QuicTransportOrderAuditReport total_profiles should be "
      "0");
  Require(
      all_deleted.audited_profiles == 0,
      "all-deleted WAL QuicTransportOrderAuditReport audited_profiles should "
      "be 0");
  Require(
      std::fabs(all_deleted.audit_pct - 100.0) < 1e-9,
      "all-deleted WAL QuicTransportOrderAuditReport audit_pct should be "
      "100.0");
  CheckQuicTransportOrderAuditJsonKeys(all_deleted.ToJson());
}

void TestQuicTransportOrderAuditToJsonParityAndNonFinite() {
  prismd::QuicTransportOrderAuditReport mixed{};
  mixed.transport_params_canonical = false;
  mixed.grease_param_randomized_bounded = true;
  mixed.initial_max_data_quantized = false;
  mixed.zero_rtt_replay_disabled = true;
  mixed.total_profiles = 8;
  mixed.audited_profiles = 6;
  mixed.audit_pct = 75.5;

  const std::string mixed_member = mixed.ToJson();
  const std::string mixed_helper = prismd::QuicTransportOrderAuditToJson(mixed);
  CheckQuicTransportOrderAuditJsonKeys(mixed_member);
  Require(mixed_member == mixed_helper,
          "mixed QuicTransportOrderAuditToJson must match ToJson()");
  const std::string expected_mixed =
      R"({"transport_params_canonical":false,"grease_param_randomized_bounded":true,"initial_max_data_quantized":false,"zero_rtt_replay_disabled":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.50})";
  Require(mixed_helper == expected_mixed,
          "mixed QuicTransportOrderAuditToJson should serialize all keys");

  prismd::QuicTransportOrderAuditReport all_false{};
  all_false.transport_params_canonical = false;
  all_false.grease_param_randomized_bounded = false;
  all_false.initial_max_data_quantized = false;
  all_false.zero_rtt_replay_disabled = false;
  all_false.total_profiles = 4;
  all_false.audited_profiles = 1;

  const std::string expected_zero =
      R"({"transport_params_canonical":false,"grease_param_randomized_bounded":false,"initial_max_data_quantized":false,"zero_rtt_replay_disabled":false,"total_profiles":4,"audited_profiles":1,"audit_pct":0.00})";
  const std::string expected_hundred =
      R"({"transport_params_canonical":false,"grease_param_randomized_bounded":false,"initial_max_data_quantized":false,"zero_rtt_replay_disabled":false,"total_profiles":4,"audited_profiles":1,"audit_pct":100.00})";

  all_false.audit_pct = 150.25;
  Require(all_false.ToJson() == expected_hundred &&
              prismd::QuicTransportOrderAuditToJson(all_false) ==
                  expected_hundred,
          "QuicTransportOrderAuditToJson must clamp >100 audit_pct");

  all_false.audit_pct = -5.5;
  Require(all_false.ToJson() == expected_zero &&
              prismd::QuicTransportOrderAuditToJson(all_false) == expected_zero,
          "QuicTransportOrderAuditToJson must clamp <0 audit_pct");

  all_false.audit_pct = std::numeric_limits<double>::quiet_NaN();
  Require(all_false.ToJson() == expected_zero &&
              prismd::QuicTransportOrderAuditToJson(all_false) == expected_zero,
          "QuicTransportOrderAuditToJson must clamp NaN audit_pct to 0.00");

  all_false.audit_pct = std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::QuicTransportOrderAuditToJson(all_false) == expected_zero,
          "QuicTransportOrderAuditToJson must clamp +inf audit_pct to 0.00");

  all_false.audit_pct = -std::numeric_limits<double>::infinity();
  Require(all_false.ToJson() == expected_zero &&
              prismd::QuicTransportOrderAuditToJson(all_false) == expected_zero,
          "QuicTransportOrderAuditToJson must clamp -inf audit_pct to 0.00");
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

  const prismd::WebAudioFftEntropyGuardReport webaudio_base =
      prismd::BuildWebAudioFftEntropyGuard(store);
  const std::string webaudio_json_base =
      prismd::WebAudioFftEntropyGuardToJson(webaudio_base);
  CheckWebAudioFftEntropyGuardInvariants(webaudio_base);
  CheckWebAudioFftEntropyGuardJsonKeys(webaudio_json_base);
  Require(webaudio_base.ToJson() == webaudio_json_base,
          "webaudio_base ToJson() and helper must match");

  const prismd::QuicTransportOrderAuditReport quic_base =
      prismd::BuildQuicTransportOrderAudit(store);
  const std::string quic_json_base =
      prismd::QuicTransportOrderAuditToJson(quic_base);
  CheckQuicTransportOrderAuditInvariants(quic_base);
  CheckQuicTransportOrderAuditJsonKeys(quic_json_base);
  Require(quic_base.ToJson() == quic_json_base,
          "quic_base ToJson() and helper must match");

  for (int i = 0; i < 5; ++i) {
    const prismd::WebAudioFftEntropyGuardReport webaudio_rep =
        prismd::BuildWebAudioFftEntropyGuard(store);
    CheckWebAudioFftEntropyGuardInvariants(webaudio_rep);
    Require(webaudio_rep.fft_bin_db_clamped == webaudio_base.fft_bin_db_clamped,
            "repeated WebAudioFftEntropyGuardReport fft_bin_db_clamped must be "
            "deterministic");
    Require(webaudio_rep.biquad_response_deterministic ==
                webaudio_base.biquad_response_deterministic,
            "repeated WebAudioFftEntropyGuardReport "
            "biquad_response_deterministic must be deterministic");
    Require(webaudio_rep.offline_context_noise_seeded ==
                webaudio_base.offline_context_noise_seeded,
            "repeated WebAudioFftEntropyGuardReport "
            "offline_context_noise_seeded must be deterministic");
    Require(webaudio_rep.sample_rate_os_coherent ==
                webaudio_base.sample_rate_os_coherent,
            "repeated WebAudioFftEntropyGuardReport sample_rate_os_coherent "
            "must be deterministic");
    Require(webaudio_rep.total_profiles == webaudio_base.total_profiles,
            "repeated WebAudioFftEntropyGuardReport total_profiles must be "
            "deterministic");
    Require(webaudio_rep.guarded_profiles == webaudio_base.guarded_profiles,
            "repeated WebAudioFftEntropyGuardReport guarded_profiles must be "
            "deterministic");
    Require(std::fabs(webaudio_rep.guard_pct - webaudio_base.guard_pct) < 1e-9,
            "repeated WebAudioFftEntropyGuardReport guard_pct must be "
            "deterministic");
    Require(webaudio_rep.ToJson() == webaudio_json_base &&
                prismd::WebAudioFftEntropyGuardToJson(webaudio_rep) ==
                    webaudio_json_base,
            "repeated WebAudioFftEntropyGuardReport JSON must be byte-for-byte "
            "deterministic");

    const prismd::QuicTransportOrderAuditReport quic_rep =
        prismd::BuildQuicTransportOrderAudit(store);
    CheckQuicTransportOrderAuditInvariants(quic_rep);
    Require(quic_rep.transport_params_canonical ==
                quic_base.transport_params_canonical,
            "repeated QuicTransportOrderAuditReport transport_params_canonical "
            "must be deterministic");
    Require(quic_rep.grease_param_randomized_bounded ==
                quic_base.grease_param_randomized_bounded,
            "repeated QuicTransportOrderAuditReport "
            "grease_param_randomized_bounded must be deterministic");
    Require(quic_rep.initial_max_data_quantized ==
                quic_base.initial_max_data_quantized,
            "repeated QuicTransportOrderAuditReport initial_max_data_quantized "
            "must be deterministic");
    Require(quic_rep.zero_rtt_replay_disabled ==
                quic_base.zero_rtt_replay_disabled,
            "repeated QuicTransportOrderAuditReport zero_rtt_replay_disabled "
            "must be deterministic");
    Require(quic_rep.total_profiles == quic_base.total_profiles,
            "repeated QuicTransportOrderAuditReport total_profiles must be "
            "deterministic");
    Require(quic_rep.audited_profiles == quic_base.audited_profiles,
            "repeated QuicTransportOrderAuditReport audited_profiles must be "
            "deterministic");
    Require(std::fabs(quic_rep.audit_pct - quic_base.audit_pct) < 1e-9,
            "repeated QuicTransportOrderAuditReport audit_pct must be "
            "deterministic");
    Require(quic_rep.ToJson() == quic_json_base &&
                prismd::QuicTransportOrderAuditToJson(quic_rep) ==
                    quic_json_base,
            "repeated QuicTransportOrderAuditReport JSON must be byte-for-byte "
            "deterministic");
  }
}

}  // namespace

int main() {
  TestWebAudioFftEntropyGuardEmptyStore();
  TestWebAudioFftEntropyGuardPopulatedAndCoverageMath();
  TestWebAudioFftEntropyGuardToJsonParityAndNonFinite();

  TestQuicTransportOrderAuditEmptyStore();
  TestQuicTransportOrderAuditPopulatedAndCoverageMath();
  TestQuicTransportOrderAuditToJsonParityAndNonFinite();

  TestDeterminismAcrossRepeatedCalls();

  std::cout << R"({"suite":"prismd_webaudio_fft_and_quic_transport_guards","status":"PASS"})"
            << "\n";
  return 0;
}
