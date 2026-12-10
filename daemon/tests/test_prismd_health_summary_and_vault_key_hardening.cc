// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Health Summary Aggregator
// and Zero-Knowledge Vault Key Metadata & Status Inspector

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "fleet_health_summary.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "vault_key_status.h"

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
           ("prismd_health_vault_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

bool HasRawControlChar(const std::string& json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

std::string ExpectedFleetGrade(double average_score, std::size_t total) {
  if (total == 0U) {
    return "N/A";
  }
  if (average_score >= 90.0) {
    return "A";
  }
  if (average_score >= 80.0) {
    return "B";
  }
  if (average_score >= 70.0) {
    return "C";
  }
  if (average_score >= 50.0) {
    return "D";
  }
  return "F";
}

void AssertFleetHealthSummaryInvariants(
    const prismd::FleetHealthSummary& summary) {
  Require(summary.healthy_profiles + summary.warning_profiles +
                  summary.critical_profiles ==
              summary.total_profiles,
          "healthy + warning + critical must equal total_profiles");
  Require(std::isfinite(summary.average_health_score),
          "average_health_score must be finite");
  Require(summary.average_health_score >= 0.0 &&
              summary.average_health_score <= 100.0,
          "average_health_score must be bounded in [0.0, 100.0]");
  Require(summary.fleet_grade ==
              ExpectedFleetGrade(summary.average_health_score,
                                 summary.total_profiles),
          "fleet_grade must match average_health_score threshold");
  Require(summary.status_buckets.size() == 3U,
          "status_buckets must always contain exactly 3 buckets");
  Require(summary.status_buckets[0].status == "healthy" &&
              summary.status_buckets[0].count == summary.healthy_profiles,
          "bucket[0] must match healthy_profiles");
  Require(summary.status_buckets[1].status == "warning" &&
              summary.status_buckets[1].count == summary.warning_profiles,
          "bucket[1] must match warning_profiles");
  Require(summary.status_buckets[2].status == "critical" &&
              summary.status_buckets[2].count == summary.critical_profiles,
          "bucket[2] must match critical_profiles");

  std::size_t count_sum = 0;
  double pct_sum = 0.0;
  for (const auto& bucket : summary.status_buckets) {
    Require(bucket.count <= summary.total_profiles,
            "bucket count must not exceed total_profiles");
    Require(std::isfinite(bucket.percentage),
            "bucket percentage must be finite");
    Require(bucket.percentage >= 0.0 && bucket.percentage <= 100.0,
            "bucket percentage must be bounded in [0.0, 100.0]");
    const double expected_pct =
        (summary.total_profiles == 0U)
            ? 0.0
            : (static_cast<double>(bucket.count) * 100.0) /
                  static_cast<double>(summary.total_profiles);
    Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
            "bucket percentage must equal count / total * 100");
    count_sum += bucket.count;
    pct_sum += bucket.percentage;
  }

  Require(count_sum == summary.total_profiles,
          "sum of bucket counts must equal total_profiles");
  if (summary.total_profiles == 0U) {
    Require(std::fabs(summary.average_health_score - 0.0) < 1e-9,
            "empty fleet average_health_score must be 0.0");
    Require(std::fabs(pct_sum - 0.0) < 1e-9,
            "empty fleet percentage sum must be 0.0");
  } else {
    Require(std::fabs(pct_sum - 100.0) < 1e-6,
            "non-empty fleet percentage sum must equal 100.0");
  }
}

void AssertVaultKeyStatusInvariants(const prismd::VaultKeyStatus& status) {
  Require(status.cipher_suite == "AES-256-GCM",
          "cipher_suite must be AES-256-GCM");
  Require(status.kdf == "PBKDF2-HMAC-SHA256",
          "kdf must be PBKDF2-HMAC-SHA256");
  Require(status.key_bits == 256U, "key_bits must be 256");
  Require(status.nonce_bits == 96U, "nonce_bits must be 96");
  Require(status.tag_bits == 128U, "tag_bits must be 128");
  Require(status.zero_knowledge_enforced,
          "zero_knowledge_enforced must always be true");
}

void RegisterDummyEngine(prismd::ProfileStore& store,
                         const std::filesystem::path& dir,
                         const std::string& flavor,
                         const std::string& version) {
  const std::filesystem::path bin_path = dir / (flavor + "_engine_bin");
  {
    std::ofstream ofs(bin_path, std::ios::binary);
    ofs << "prism-engine-test-binary-" << flavor;
  }
  Require(store.RegisterEngine(flavor, version, bin_path.string()),
          "RegisterEngine should succeed");
}

void StartLoopbackRelay(prismd::ProxyRelayManager& relays,
                        const std::string& profile_id) {
  prismd::ProxyRelayConfig cfg;
  cfg.profile_id = profile_id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 8080;
  Require(relays.StartRelay(cfg).has_value(),
          "StartRelay for profile should succeed");
}

void TestEmptyStoresAndDeletedOnlyExclusion() {
  ScopedTempDir temp_dir("empty_stores");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(data_dir / "profiles");
  prismd::SnapshotStore snapshots(data_dir / "snapshots");
  prismd::ProxyRelayManager relays;

  const std::string expected_empty_health_json =
      R"({"total_profiles":0,"healthy_profiles":0,"warning_profiles":0,"critical_profiles":0,"average_health_score":0.00,"fleet_grade":"N/A","status_buckets":[{"status":"healthy","count":0,"percentage":0.00},{"status":"warning","count":0,"percentage":0.00},{"status":"critical","count":0,"percentage":0.00}]})";

  // 1. Empty store + empty anchor catalog.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::FleetHealthSummary empty_health =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, empty_anchors);
  AssertFleetHealthSummaryInvariants(empty_health);
  const std::string empty_health_json =
      prismd::FleetHealthSummaryToJson(empty_health);
  Require(!HasRawControlChar(empty_health_json),
          "empty FleetHealthSummaryToJson must not contain control bytes");
  Require(empty_health_json == expected_empty_health_json,
          "empty store + empty catalog must match canonical JSON");

  // 2. Empty store + blank/malformed anchors + real built-in anchors.
  const std::vector<prismd::AnchorSummary> blank_anchors = {
      {"", "windows", "GPU-A", "UTC"},
      {"bad\x07id", "linux", "GPU-B", "UTC"},
  };
  const prismd::FleetHealthSummary blank_health =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, blank_anchors);
  AssertFleetHealthSummaryInvariants(blank_health);
  Require(prismd::FleetHealthSummaryToJson(blank_health) ==
              expected_empty_health_json,
          "empty store + blank catalog must match canonical empty JSON");

  const std::vector<prismd::AnchorSummary> builtin_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!builtin_anchors.empty(),
          "LoadBuiltinAnchors must return non-empty anchors");
  const prismd::FleetHealthSummary builtin_empty_health =
      prismd::BuildFleetHealthSummary(store, snapshots, relays,
                                      builtin_anchors);
  AssertFleetHealthSummaryInvariants(builtin_empty_health);
  Require(prismd::FleetHealthSummaryToJson(builtin_empty_health) ==
              expected_empty_health_json,
          "empty store + built-in catalog must match canonical empty JSON");

  // 3. Empty VaultKeyStatus across ready, empty-path, missing, and file paths.
  const prismd::VaultKeyStatus ready_empty_vault =
      prismd::BuildVaultKeyStatus(store, snapshots, data_dir.string());
  AssertVaultKeyStatusInvariants(ready_empty_vault);
  Require(ready_empty_vault.profile_count == 0U &&
              ready_empty_vault.snapshot_count == 0U &&
              ready_empty_vault.data_dir_ready,
          "empty store with existing dir must report 0/0 and ready=true");
  const std::string expected_ready_empty_vault_json =
      R"({"cipher_suite":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"nonce_bits":96,"tag_bits":128,"profile_count":0,"snapshot_count":0,"data_dir_ready":true,"zero_knowledge_enforced":true})";
  Require(prismd::VaultKeyStatusToJson(ready_empty_vault) ==
              expected_ready_empty_vault_json,
          "ready empty VaultKeyStatusToJson must match canonical JSON");

  const prismd::VaultKeyStatus empty_path_vault =
      prismd::BuildVaultKeyStatus(store, snapshots, "");
  AssertVaultKeyStatusInvariants(empty_path_vault);
  Require(!empty_path_vault.data_dir_ready,
          "empty data_dir must report data_dir_ready=false");

  const prismd::VaultKeyStatus missing_path_vault = prismd::BuildVaultKeyStatus(
      store, snapshots, (temp_dir.path / "no_such_dir").string());
  AssertVaultKeyStatusInvariants(missing_path_vault);
  Require(!missing_path_vault.data_dir_ready,
          "non-existent data_dir must report data_dir_ready=false");

  const std::filesystem::path regular_file = temp_dir.path / "not_a_dir.dat";
  {
    std::ofstream ofs(regular_file);
    ofs << "payload";
  }
  const prismd::VaultKeyStatus file_path_vault =
      prismd::BuildVaultKeyStatus(store, snapshots, regular_file.string());
  AssertVaultKeyStatusInvariants(file_path_vault);
  Require(!file_path_vault.data_dir_ready,
          "regular file path must report data_dir_ready=false");

  // 4. Store containing only deleted profiles behaves like empty for fleet health.
  const prismd::ProfileRecord ghost1 = store.CreateProfile(
      "GhostValid", builtin_anchors.front().anchor_id, "chromium");
  const prismd::ProfileRecord ghost2 =
      store.CreateProfile("GhostMissing", "missing-anchor", "gecko");
  Require(snapshots.CreateSnapshot(ghost1, "ghost-snap").has_value(),
          "snapshot on ghost profile should succeed");
  Require(store.DeleteProfile(ghost1.id) && store.DeleteProfile(ghost2.id),
          "deleting ghost profiles must succeed");

  const prismd::FleetHealthSummary deleted_only_health =
      prismd::BuildFleetHealthSummary(store, snapshots, relays,
                                      builtin_anchors);
  AssertFleetHealthSummaryInvariants(deleted_only_health);
  Require(prismd::FleetHealthSummaryToJson(deleted_only_health) ==
              expected_empty_health_json,
          "all-deleted store must yield canonical empty FleetHealthSummary JSON");
}

void TestPopulatedProfilesGradesAndVaultKeyStatus() {
  ScopedTempDir temp_dir("populated_profiles_vault");
  const std::filesystem::path data_dir = temp_dir.path / "vault_root";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(data_dir / "profiles");
  prismd::SnapshotStore snapshots(data_dir / "snapshots");
  prismd::ProxyRelayManager relays;

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-win", "windows", "RTX 4070", "America/New_York"},
      {"anchor-mac", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"anchor-bad\x07", "linux", "Intel UHD", "UTC"},
  };

  RegisterDummyEngine(store, temp_dir.path, "chromium", "159.0.0");

  // Profile 1: valid anchor + registered engine + snapshot + active relay = 100 (healthy)
  const prismd::ProfileRecord p1 =
      store.CreateProfile("P1-Full", "anchor-win", "chromium");
  Require(snapshots.CreateSnapshot(p1, "p1-snap-1").has_value(),
          "p1-snap-1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "p1-snap-2").has_value(),
          "p1-snap-2 should succeed");
  StartLoopbackRelay(relays, p1.id);

  // Single profile => score 100.0 => grade A.
  const prismd::FleetHealthSummary grade_a =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
  AssertFleetHealthSummaryInvariants(grade_a);
  Require(grade_a.total_profiles == 1U && grade_a.healthy_profiles == 1U &&
              std::fabs(grade_a.average_health_score - 100.0) < 1e-9 &&
              grade_a.fleet_grade == "A",
          "single full profile must yield average 100.0 and grade A");

  // Profile 2: valid anchor + registered engine + relay, no snapshot = 85 (healthy)
  const prismd::ProfileRecord p2 =
      store.CreateProfile("P2-NoSnap", "anchor-mac", "chromium");
  StartLoopbackRelay(relays, p2.id);

  // Profile 3: valid anchor + registered engine + snapshot, no relay = 75 (warning)
  const prismd::ProfileRecord p3 =
      store.CreateProfile("P3-Warn", "anchor-win", "chromium");
  Require(snapshots.CreateSnapshot(p3, "p3-snap-1").has_value(),
          "p3-snap-1 should succeed");

  // Average of (100, 85, 75) = 260 / 3 = 86.666... => grade B.
  const prismd::FleetHealthSummary grade_b =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
  AssertFleetHealthSummaryInvariants(grade_b);
  Require(grade_b.total_profiles == 3U && grade_b.healthy_profiles == 2U &&
              grade_b.warning_profiles == 1U && grade_b.critical_profiles == 0U &&
              std::fabs(grade_b.average_health_score - (260.0 / 3.0)) < 1e-9 &&
              grade_b.fleet_grade == "B",
          "scores 100/85/75 must yield grade B");

  // Profile 4: valid anchor + registered engine, no snapshot, no relay = 60 (warning)
  store.CreateProfile("P4-Warn60", "anchor-mac", "chromium");
  // Profile 5: valid anchor + unregistered engine + snapshot, no relay = 55 (warning)
  const prismd::ProfileRecord p5 =
      store.CreateProfile("P5-Warn55", "anchor-win", "gecko");
  Require(snapshots.CreateSnapshot(p5, "p5-snap-1").has_value(),
          "p5-snap-1 should succeed");

  // Average of (100, 85, 75, 60, 55) = 375 / 5 = 75.0 => grade C.
  const prismd::FleetHealthSummary grade_c =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
  AssertFleetHealthSummaryInvariants(grade_c);
  Require(grade_c.total_profiles == 5U && grade_c.healthy_profiles == 2U &&
              grade_c.warning_profiles == 3U && grade_c.critical_profiles == 0U &&
              std::fabs(grade_c.average_health_score - 75.0) < 1e-9 &&
              grade_c.fleet_grade == "C",
          "scores 100/85/75/60/55 must yield average 75.0 and grade C");

  // Profile 6: control-byte anchor_id rejected as invalid (-40), unregistered (-20),
  // no relay (-25), no snapshot (-15) => 0 (critical).
  store.CreateProfile("P6-CtrlAnchor", "anchor-bad\x07", "gecko");
  // Profile 7: missing anchor (-40), unregistered (-20), no relay (-25), no snapshot (-15) => 0 (critical).
  store.CreateProfile("P7-Missing", "nonexistent-anchor", "gecko");

  // Average of (100, 85, 75, 60, 55, 0, 0) = 375 / 7 = 53.5714... => grade D.
  const prismd::FleetHealthSummary grade_d =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
  AssertFleetHealthSummaryInvariants(grade_d);
  Require(grade_d.total_profiles == 7U && grade_d.healthy_profiles == 2U &&
              grade_d.warning_profiles == 3U && grade_d.critical_profiles == 2U &&
              std::fabs(grade_d.average_health_score - (375.0 / 7.0)) < 1e-9 &&
              grade_d.fleet_grade == "D",
          "7 mixed profiles must yield grade D");
  const std::string grade_d_json = prismd::FleetHealthSummaryToJson(grade_d);
  Require(!HasRawControlChar(grade_d_json),
          "populated FleetHealthSummaryToJson must not contain control bytes");

  // Profile 8 & 9: critical (score 0) to push average below 50 => grade F.
  store.CreateProfile("P8-Crit", "missing-a", "gecko");
  store.CreateProfile("P9-Crit", "missing-b", "gecko");
  // Average of 375 / 9 = 41.666... => grade F.
  const prismd::FleetHealthSummary grade_f =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
  AssertFleetHealthSummaryInvariants(grade_f);
  Require(grade_f.total_profiles == 9U && grade_f.healthy_profiles == 2U &&
              grade_f.warning_profiles == 3U && grade_f.critical_profiles == 4U &&
              std::fabs(grade_f.average_health_score - (375.0 / 9.0)) < 1e-9 &&
              grade_f.fleet_grade == "F",
          "9 profiles averaging 41.67 must yield grade F");

  // VaultKeyStatus reflects 9 profiles and 4 snapshots (2 on p1, 1 on p3, 1 on p5).
  const prismd::VaultKeyStatus vault_status =
      prismd::BuildVaultKeyStatus(store, snapshots, data_dir.string());
  AssertVaultKeyStatusInvariants(vault_status);
  Require(vault_status.profile_count == 9U,
          "vault_status profile_count must be 9");
  Require(vault_status.snapshot_count == 4U,
          "vault_status snapshot_count must be 4");
  Require(vault_status.data_dir_ready,
          "vault_status data_dir_ready must be true for existing directory");

  const std::string expected_vault_json =
      R"({"cipher_suite":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"nonce_bits":96,"tag_bits":128,"profile_count":9,"snapshot_count":4,"data_dir_ready":true,"zero_knowledge_enforced":true})";
  const std::string vault_json = prismd::VaultKeyStatusToJson(vault_status);
  Require(!HasRawControlChar(vault_json),
          "populated VaultKeyStatusToJson must not contain control bytes");
  Require(vault_json == expected_vault_json,
          "populated VaultKeyStatusToJson must match canonical JSON");

  relays.StopAll();
}

void TestJsonEscapingAndNonFiniteSanitization() {
  // 1. FleetHealthSummaryToJson: all control bytes 0x00..0x1F, quotes, backslashes,
  //    and non-finite doubles (NaN, +Inf, -Inf) clamped to 0.00.
  std::string all_controls = "hdr\"\\";
  for (unsigned int b = 0x00U; b < 0x20U; ++b) {
    all_controls.push_back(static_cast<char>(b));
  }

  prismd::FleetHealthSummary custom_summary{};
  custom_summary.total_profiles = 3U;
  custom_summary.healthy_profiles = 1U;
  custom_summary.warning_profiles = 1U;
  custom_summary.critical_profiles = 1U;
  custom_summary.average_health_score =
      std::numeric_limits<double>::quiet_NaN();
  custom_summary.fleet_grade = all_controls;
  custom_summary.status_buckets = {
      prismd::FleetHealthBucket{
          "inj\",\"pct\":999\\z\b\f\n\r\t", 1U,
          std::numeric_limits<double>::quiet_NaN()},
      prismd::FleetHealthBucket{
          all_controls, 1U, std::numeric_limits<double>::infinity()},
      prismd::FleetHealthBucket{
          "neg\"inf\\bucket", 1U, -std::numeric_limits<double>::infinity()},
  };

  const std::string summary_json =
      prismd::FleetHealthSummaryToJson(custom_summary);
  Require(!HasRawControlChar(summary_json),
          "FleetHealthSummaryToJson must not emit any raw control byte < 0x20");
  Require(summary_json.find(R"("average_health_score":0.00)") !=
              std::string::npos,
          "FleetHealthSummaryToJson must clamp NaN average_health_score to 0.00");
  Require(summary_json.find(
              R"("status":"inj\",\"pct\":999\\z\b\f\n\r\t","count":1,"percentage":0.00)") !=
              std::string::npos,
          "FleetHealthSummaryToJson must escape bucket status and clamp NaN");
  Require(summary_json.find(R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r\u000e\u000f\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f)") !=
              std::string::npos,
          "FleetHealthSummaryToJson must escape all 32 ASCII control bytes");
  Require(summary_json.find(
              R"("status":"neg\"inf\\bucket","count":1,"percentage":0.00)") !=
              std::string::npos,
          "FleetHealthSummaryToJson must clamp -Inf percentage to 0.00");

  // 2. VaultKeyStatusToJson: all control bytes 0x00..0x1F, quotes, backslashes,
  //    and boolean serialization combinations.
  prismd::VaultKeyStatus custom_vault{};
  custom_vault.cipher_suite = all_controls;
  custom_vault.kdf = "KDF\",\"zk\":false\\x\b\f\n\r\t";
  custom_vault.kdf.push_back('\0');
  custom_vault.kdf.push_back('\x1b');
  custom_vault.kdf.push_back('\x1f');
  custom_vault.key_bits = 512U;
  custom_vault.nonce_bits = 192U;
  custom_vault.tag_bits = 128U;
  custom_vault.profile_count = 11U;
  custom_vault.snapshot_count = 23U;
  custom_vault.data_dir_ready = true;
  custom_vault.zero_knowledge_enforced = false;

  const std::string vault_json = prismd::VaultKeyStatusToJson(custom_vault);
  Require(!HasRawControlChar(vault_json),
          "VaultKeyStatusToJson must not emit any raw control byte < 0x20");
  Require(vault_json.find(
              R"("cipher_suite":"hdr\"\\\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r\u000e\u000f\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f")") !=
              std::string::npos,
          "VaultKeyStatusToJson must escape all 32 ASCII control bytes in cipher_suite");
  Require(vault_json.find(
              R"("kdf":"KDF\",\"zk\":false\\x\b\f\n\r\t\u0000\u001b\u001f")") !=
              std::string::npos,
          "VaultKeyStatusToJson must escape quotes, backslashes, and control bytes in kdf");
  Require(vault_json.find(
              R"("key_bits":512,"nonce_bits":192,"tag_bits":128,"profile_count":11,"snapshot_count":23,"data_dir_ready":true,"zero_knowledge_enforced":false)") !=
              std::string::npos,
          "VaultKeyStatusToJson must serialize numeric and boolean fields accurately");
}

void TestBoundedRatiosAcrossFleetSizes() {
  const std::vector<prismd::AnchorSummary> catalog = {
      {"a-win", "windows", "RTX 4070", "America/New_York"},
      {"a-mac", "macos", "Apple M3 Pro", "America/Los_Angeles"},
  };

  // 1. 100% critical fleet (0% healthy, 0% warning, 100% critical, avg 0.0, grade F).
  {
    ScopedTempDir temp_dir("bounds_all_critical");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
    prismd::ProxyRelayManager relays;

    for (std::size_t i = 0; i < 5U; ++i) {
      store.CreateProfile("Crit-" + std::to_string(i), "missing-anchor",
                          "gecko");
    }
    const prismd::FleetHealthSummary summary =
        prismd::BuildFleetHealthSummary(store, snapshots, relays, catalog);
    AssertFleetHealthSummaryInvariants(summary);
    Require(summary.total_profiles == 5U && summary.critical_profiles == 5U &&
                std::fabs(summary.average_health_score - 0.0) < 1e-9 &&
                summary.fleet_grade == "F" &&
                std::fabs(summary.status_buckets[2].percentage - 100.0) < 1e-9,
            "all-critical fleet must be 100% critical with average 0.0 and grade F");
  }

  // 2. 100% healthy fleet (100% healthy, avg 100.0, grade A).
  {
    ScopedTempDir temp_dir("bounds_all_healthy");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
    prismd::ProxyRelayManager relays;
    RegisterDummyEngine(store, temp_dir.path, "chromium", "159.0.0");

    for (std::size_t i = 0; i < 4U; ++i) {
      const prismd::ProfileRecord p = store.CreateProfile(
          "Healthy-" + std::to_string(i), "a-win", "chromium");
      Require(snapshots.CreateSnapshot(p, "snap").has_value(),
              "healthy snapshot should succeed");
      StartLoopbackRelay(relays, p.id);
    }
    const prismd::FleetHealthSummary summary =
        prismd::BuildFleetHealthSummary(store, snapshots, relays, catalog);
    AssertFleetHealthSummaryInvariants(summary);
    Require(summary.total_profiles == 4U && summary.healthy_profiles == 4U &&
                std::fabs(summary.average_health_score - 100.0) < 1e-9 &&
                summary.fleet_grade == "A" &&
                std::fabs(summary.status_buckets[0].percentage - 100.0) < 1e-9,
            "all-healthy fleet must be 100% healthy with average 100.0 and grade A");
    relays.StopAll();
  }

  // 3. Prime denominator fleet (13 profiles: 5 healthy, 4 warning, 4 critical).
  {
    ScopedTempDir temp_dir("bounds_prime_13");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
    prismd::ProxyRelayManager relays;
    RegisterDummyEngine(store, temp_dir.path, "chromium", "159.0.0");

    for (std::size_t i = 0; i < 5U; ++i) {
      const prismd::ProfileRecord p = store.CreateProfile(
          "H-" + std::to_string(i), "a-win", "chromium");
      Require(snapshots.CreateSnapshot(p, "s").has_value(),
              "prime healthy snapshot should succeed");
      StartLoopbackRelay(relays, p.id);
    }
    for (std::size_t i = 0; i < 4U; ++i) {
      const prismd::ProfileRecord p = store.CreateProfile(
          "W-" + std::to_string(i), "a-mac", "chromium");
      Require(snapshots.CreateSnapshot(p, "s").has_value(),
              "prime warning snapshot should succeed");
    }
    for (std::size_t i = 0; i < 4U; ++i) {
      store.CreateProfile("C-" + std::to_string(i), "missing-anchor", "gecko");
    }

    const prismd::FleetHealthSummary prime =
        prismd::BuildFleetHealthSummary(store, snapshots, relays, catalog);
    AssertFleetHealthSummaryInvariants(prime);
    Require(prime.total_profiles == 13U && prime.healthy_profiles == 5U &&
                prime.warning_profiles == 4U && prime.critical_profiles == 4U,
            "prime fleet bucket counts mismatch");
    // Total score = 5*100 + 4*75 + 4*0 = 800 => avg = 800 / 13 = 61.5384... => grade D.
    Require(std::fabs(prime.average_health_score - (800.0 / 13.0)) < 1e-9 &&
                prime.fleet_grade == "D",
            "prime fleet average_health_score and grade mismatch");

    const std::string prime_json = prismd::FleetHealthSummaryToJson(prime);
    Require(!HasRawControlChar(prime_json),
            "prime FleetHealthSummaryToJson must not contain control bytes");
    relays.StopAll();
  }
}

void TestDeterminismAcrossRunsAndPermutations() {
  struct ProfileSpec {
    std::string name;
    std::string anchor_id;
    std::string engine;
    std::size_t snapshot_count;
    bool with_relay;
  };

  const std::vector<ProfileSpec> specs = {
      {"Alpha", "a-win", "chromium", 2U, true},
      {"Beta", "a-mac", "chromium", 1U, false},
      {"Gamma", "a-lin", "gecko", 1U, false},
      {"Delta", "missing-1", "gecko", 0U, false},
      {"Epsilon", "a-win", "chromium", 0U, true},
  };

  const std::vector<prismd::AnchorSummary> catalog_a = {
      {"a-win", "windows", "RTX 4070", "America/New_York"},
      {"a-mac", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"a-lin", "linux", "AMD RX 7900", "Europe/Berlin"},
  };
  std::vector<prismd::AnchorSummary> catalog_b(catalog_a.rbegin(),
                                               catalog_a.rend());
  std::vector<prismd::AnchorSummary> catalog_c = catalog_a;
  std::rotate(catalog_c.begin(), catalog_c.begin() + 1, catalog_c.end());

  auto build_fixture = [&](const std::string& tag,
                           const std::vector<ProfileSpec>& ordered_specs,
                           const std::vector<prismd::AnchorSummary>& anchors,
                           std::string& out_health_json,
                           std::string& out_vault_json) {
    ScopedTempDir temp_dir(tag);
    const std::filesystem::path data_dir = temp_dir.path / "vault_data";
    std::filesystem::create_directories(data_dir);

    prismd::ProfileStore store(data_dir / "profiles");
    prismd::SnapshotStore snapshots(data_dir / "snapshots");
    prismd::ProxyRelayManager relays;
    RegisterDummyEngine(store, temp_dir.path, "chromium", "159.0.0");

    for (const auto& spec : ordered_specs) {
      const prismd::ProfileRecord p =
          store.CreateProfile(spec.name, spec.anchor_id, spec.engine);
      for (std::size_t s = 0; s < spec.snapshot_count; ++s) {
        Require(snapshots.CreateSnapshot(p, "snap-" + std::to_string(s))
                    .has_value(),
                "determinism snapshot creation should succeed");
      }
      if (spec.with_relay) {
        StartLoopbackRelay(relays, p.id);
      }
    }

    const prismd::FleetHealthSummary h1 =
        prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
    const prismd::FleetHealthSummary h2 =
        prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
    AssertFleetHealthSummaryInvariants(h1);
    const std::string hj1 = prismd::FleetHealthSummaryToJson(h1);
    const std::string hj2 = prismd::FleetHealthSummaryToJson(h2);
    Require(hj1 == hj2,
            "repeated BuildFleetHealthSummary calls must be byte-for-byte identical");

    const prismd::VaultKeyStatus v1 =
        prismd::BuildVaultKeyStatus(store, snapshots, data_dir.string());
    const prismd::VaultKeyStatus v2 =
        prismd::BuildVaultKeyStatus(store, snapshots, data_dir.string());
    AssertVaultKeyStatusInvariants(v1);
    const std::string vj1 = prismd::VaultKeyStatusToJson(v1);
    const std::string vj2 = prismd::VaultKeyStatusToJson(v2);
    Require(vj1 == vj2,
            "repeated BuildVaultKeyStatus calls must be byte-for-byte identical");

    out_health_json = hj1;
    out_vault_json = vj1;
    relays.StopAll();
  };

  std::vector<ProfileSpec> specs_rev(specs.rbegin(), specs.rend());
  std::vector<ProfileSpec> specs_rot = specs;
  std::rotate(specs_rot.begin(), specs_rot.begin() + 2, specs_rot.end());

  std::string health_a;
  std::string vault_a;
  std::string health_b;
  std::string vault_b;
  std::string health_c;
  std::string vault_c;

  build_fixture("det_a", specs, catalog_a, health_a, vault_a);
  build_fixture("det_b", specs_rev, catalog_b, health_b, vault_b);
  build_fixture("det_c", specs_rot, catalog_c, health_c, vault_c);

  Require(health_a == health_b,
          "reversed profile & catalog order must yield identical FleetHealthSummary JSON");
  Require(health_a == health_c,
          "rotated profile & catalog order must yield identical FleetHealthSummary JSON");
  Require(vault_a == vault_b,
          "reversed profile order must yield identical VaultKeyStatus JSON");
  Require(vault_a == vault_c,
          "rotated profile order must yield identical VaultKeyStatus JSON");

  // Built-in anchor catalog reversal and rotation determinism.
  ScopedTempDir builtin_dir("det_builtin");
  prismd::ProfileStore store(builtin_dir.path / "profiles");
  prismd::SnapshotStore snapshots(builtin_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const std::vector<prismd::AnchorSummary> builtin =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!builtin.empty(),
          "LoadBuiltinAnchors must return non-empty anchors for determinism test");
  store.CreateProfile("BuiltinP1", builtin.front().anchor_id, "chromium");
  store.CreateProfile("BuiltinP2", builtin.back().anchor_id, "gecko");

  std::vector<prismd::AnchorSummary> builtin_rev(builtin.rbegin(),
                                                 builtin.rend());
  std::vector<prismd::AnchorSummary> builtin_rot = builtin;
  if (builtin_rot.size() > 1U) {
    std::rotate(builtin_rot.begin(),
                builtin_rot.begin() +
                    static_cast<std::ptrdiff_t>(builtin_rot.size() / 2U),
                builtin_rot.end());
  }

  const std::string bj_orig = prismd::FleetHealthSummaryToJson(
      prismd::BuildFleetHealthSummary(store, snapshots, relays, builtin));
  const std::string bj_rev = prismd::FleetHealthSummaryToJson(
      prismd::BuildFleetHealthSummary(store, snapshots, relays, builtin_rev));
  const std::string bj_rot = prismd::FleetHealthSummaryToJson(
      prismd::BuildFleetHealthSummary(store, snapshots, relays, builtin_rot));
  Require(bj_orig == bj_rev,
          "built-in catalog reversal must yield identical FleetHealthSummary JSON");
  Require(bj_orig == bj_rot,
          "built-in catalog rotation must yield identical FleetHealthSummary JSON");
}

}  // namespace

int main() {
  TestEmptyStoresAndDeletedOnlyExclusion();
  TestPopulatedProfilesGradesAndVaultKeyStatus();
  TestJsonEscapingAndNonFiniteSanitization();
  TestBoundedRatiosAcrossFleetSizes();
  TestDeterminismAcrossRunsAndPermutations();

  std::cout << R"({"suite":"prismd_health_summary_and_vault_key_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
