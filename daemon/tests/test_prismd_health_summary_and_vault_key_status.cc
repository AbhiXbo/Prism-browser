// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Health Summary Aggregator
// and Zero-Knowledge Vault Key Metadata & Status Inspector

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
           ("prismd_health_vault_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetHealthSummaryEmptyStore() {
  ScopedTempDir temp_dir("fleet_health_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");

  const prismd::FleetHealthSummary summary =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);

  Require(summary.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(summary.healthy_profiles == 0,
          "empty store healthy_profiles should be 0");
  Require(summary.warning_profiles == 0,
          "empty store warning_profiles should be 0");
  Require(summary.critical_profiles == 0,
          "empty store critical_profiles should be 0");
  Require(std::fabs(summary.average_health_score - 0.0) < 1e-9,
          "empty store average_health_score should be 0.0");
  Require(summary.fleet_grade == "N/A",
          "empty store fleet_grade should be \"N/A\"");
  Require(summary.status_buckets.size() == 3,
          "empty store status_buckets should have 3 buckets");
  Require(summary.status_buckets[0].status == "healthy" &&
              summary.status_buckets[0].count == 0 &&
              std::fabs(summary.status_buckets[0].percentage - 0.0) < 1e-9,
          "empty store healthy bucket should be 0 / 0.0%");
  Require(summary.status_buckets[1].status == "warning" &&
              summary.status_buckets[1].count == 0 &&
              std::fabs(summary.status_buckets[1].percentage - 0.0) < 1e-9,
          "empty store warning bucket should be 0 / 0.0%");
  Require(summary.status_buckets[2].status == "critical" &&
              summary.status_buckets[2].count == 0 &&
              std::fabs(summary.status_buckets[2].percentage - 0.0) < 1e-9,
          "empty store critical bucket should be 0 / 0.0%");

  const std::string expected_json =
      R"({"total_profiles":0,"healthy_profiles":0,"warning_profiles":0,"critical_profiles":0,"average_health_score":0.00,"fleet_grade":"N/A","status_buckets":[{"status":"healthy","count":0,"percentage":0.00},{"status":"warning","count":0,"percentage":0.00},{"status":"critical","count":0,"percentage":0.00}]})";
  Require(prismd::FleetHealthSummaryToJson(summary) == expected_json,
          "empty FleetHealthSummaryToJson should match canonical JSON");
}

void TestFleetHealthSummaryPopulatedRealAnchorWithSnapshot() {
  ScopedTempDir temp_dir("fleet_health_real_snap");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors should return non-empty anchors");

  bool found_real_anchor = false;
  for (const auto& anchor : anchors) {
    if (anchor.anchor_id == "real-windows11-rtx4070-us") {
      found_real_anchor = true;
      break;
    }
  }
  Require(found_real_anchor,
          "real-windows11-rtx4070-us should exist in built-in samples");

  const prismd::ProfileRecord profile = store.CreateProfile(
      "WinWorkstation", "real-windows11-rtx4070-us", "chromium");
  Require(!profile.id.empty(), "created profile id should be non-empty");

  const std::optional<prismd::SnapshotRecord> snap =
      snapshots.CreateSnapshot(profile, "baseline-snap");
  Require(snap.has_value(), "CreateSnapshot should succeed");

  // Score: 100 - 25 (NO_PROXY_RELAY) - 20 (ENGINE_UNREGISTERED) = 55
  // Bucket: warning (50 <= 55 < 80), Fleet grade: D (50.0 <= 55.0 < 70.0)
  const prismd::FleetHealthSummary summary =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);

  Require(summary.total_profiles == 1,
          "populated single profile total_profiles should be 1");
  Require(summary.healthy_profiles == 0,
          "populated single profile healthy_profiles should be 0");
  Require(summary.warning_profiles == 1,
          "populated single profile warning_profiles should be 1");
  Require(summary.critical_profiles == 0,
          "populated single profile critical_profiles should be 0");
  Require(std::fabs(summary.average_health_score - 55.0) < 1e-9,
          "populated single profile average_health_score should be 55.0");
  Require(summary.fleet_grade == "D",
          "populated single profile fleet_grade should be \"D\"");
  Require(summary.status_buckets.size() == 3,
          "populated single profile status_buckets should have 3 buckets");
  Require(summary.status_buckets[0].status == "healthy" &&
              summary.status_buckets[0].count == 0 &&
              std::fabs(summary.status_buckets[0].percentage - 0.0) < 1e-9,
          "populated healthy bucket should be 0 / 0.0%");
  Require(summary.status_buckets[1].status == "warning" &&
              summary.status_buckets[1].count == 1 &&
              std::fabs(summary.status_buckets[1].percentage - 100.0) < 1e-9,
          "populated warning bucket should be 1 / 100.0%");
  Require(summary.status_buckets[2].status == "critical" &&
              summary.status_buckets[2].count == 0 &&
              std::fabs(summary.status_buckets[2].percentage - 0.0) < 1e-9,
          "populated critical bucket should be 0 / 0.0%");

  const std::string expected_json =
      R"({"total_profiles":1,"healthy_profiles":0,"warning_profiles":1,"critical_profiles":0,"average_health_score":55.00,"fleet_grade":"D","status_buckets":[{"status":"healthy","count":0,"percentage":0.00},{"status":"warning","count":1,"percentage":100.00},{"status":"critical","count":0,"percentage":0.00}]})";
  Require(prismd::FleetHealthSummaryToJson(summary) == expected_json,
          "populated FleetHealthSummaryToJson should match canonical JSON");
}

void TestFleetHealthSummaryMultiBucketGradesAndDeletedExclusion() {
  ScopedTempDir temp_dir("fleet_health_multi");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors should return non-empty anchors");

  const std::filesystem::path dummy_engine = temp_dir.path / "chromium_bin";
  {
    std::ofstream ofs(dummy_engine, std::ios::binary);
    ofs << "prism-engine-test-binary";
  }
  Require(store.RegisterEngine("chromium", "159.0.0", dummy_engine.string()),
          "RegisterEngine for chromium should succeed");

  // Profile 1: valid anchor + registered engine + snapshot + active relay = 100 (healthy)
  const prismd::ProfileRecord p_healthy = store.CreateProfile(
      "HealthyWin", "real-windows11-rtx4070-us", "chromium");
  Require(snapshots.CreateSnapshot(p_healthy, "snap-1").has_value(),
          "snapshot for p_healthy should succeed");
  prismd::ProxyRelayConfig relay_cfg;
  relay_cfg.profile_id = p_healthy.id;
  relay_cfg.upstream_scheme = "http";
  relay_cfg.upstream_host = "127.0.0.1";
  relay_cfg.upstream_port = 8080;
  Require(relays.StartRelay(relay_cfg).has_value(),
          "StartRelay for p_healthy should succeed");

  // Check single healthy profile => score 100.0, grade A
  const prismd::FleetHealthSummary single_a =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
  Require(single_a.total_profiles == 1 && single_a.healthy_profiles == 1 &&
              std::fabs(single_a.average_health_score - 100.0) < 1e-9 &&
              single_a.fleet_grade == "A",
          "fully healthy profile should produce average 100.0 and grade A");

  // Profile 2: valid anchor + registered engine + snapshot, no relay = 75 (warning)
  const prismd::ProfileRecord p_warning = store.CreateProfile(
      "WarningWin", "real-windows11-rtx4070-us", "chromium");
  Require(snapshots.CreateSnapshot(p_warning, "snap-2").has_value(),
          "snapshot for p_warning should succeed");

  // Check 2 profiles (100 + 75) / 2 = 87.5 => grade B
  const prismd::FleetHealthSummary two_b =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);
  Require(two_b.total_profiles == 2 && two_b.healthy_profiles == 1 &&
              two_b.warning_profiles == 1 &&
              std::fabs(two_b.average_health_score - 87.5) < 1e-9 &&
              two_b.fleet_grade == "B",
          "scores 100 and 75 should produce average 87.5 and grade B");

  // Profile 3: invalid anchor + unregistered engine + no snapshot + no relay = 0 (critical)
  const prismd::ProfileRecord p_critical = store.CreateProfile(
      "CriticalMissing", "nonexistent-anchor-404", "gecko");
  Require(!p_critical.id.empty(), "p_critical id should be non-empty");

  // Profile 4: deleted profile should be excluded from fleet health summary
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedWin", "real-windows11-rtx4070-us", "chromium");
  Require(store.DeleteProfile(p_deleted.id),
          "DeleteProfile should succeed");

  // Active scores: 100, 75, 0 => average = 175 / 3 = 58.3333... => grade D
  const prismd::FleetHealthSummary mixed =
      prismd::BuildFleetHealthSummary(store, snapshots, relays, anchors);

  Require(mixed.total_profiles == 3,
          "mixed total_profiles should be 3 (excluding deleted)");
  Require(mixed.healthy_profiles == 1,
          "mixed healthy_profiles should be 1");
  Require(mixed.warning_profiles == 1,
          "mixed warning_profiles should be 1");
  Require(mixed.critical_profiles == 1,
          "mixed critical_profiles should be 1");
  Require(std::fabs(mixed.average_health_score - (175.0 / 3.0)) < 1e-9,
          "mixed average_health_score should be 175.0 / 3.0");
  Require(mixed.fleet_grade == "D",
          "mixed fleet_grade should be \"D\"");
  Require(mixed.status_buckets.size() == 3,
          "mixed status_buckets should have 3 buckets");

  std::size_t bucket_count_sum = 0;
  double bucket_pct_sum = 0.0;
  for (const auto& b : mixed.status_buckets) {
    Require(b.count == 1, "each mixed bucket should have count 1");
    Require(std::fabs(b.percentage - (100.0 / 3.0)) < 1e-9,
            "each mixed bucket should have percentage 33.333...");
    bucket_count_sum += b.count;
    bucket_pct_sum += b.percentage;
  }
  Require(bucket_count_sum == mixed.total_profiles,
          "sum of status_buckets counts must equal total_profiles");
  Require(std::fabs(bucket_pct_sum - 100.0) < 1e-6,
          "sum of status_buckets percentages must equal 100.0");

  const std::string expected_json =
      R"({"total_profiles":3,"healthy_profiles":1,"warning_profiles":1,"critical_profiles":1,"average_health_score":58.33,"fleet_grade":"D","status_buckets":[{"status":"healthy","count":1,"percentage":33.33},{"status":"warning","count":1,"percentage":33.33},{"status":"critical","count":1,"percentage":33.33}]})";
  Require(prismd::FleetHealthSummaryToJson(mixed) == expected_json,
          "mixed FleetHealthSummaryToJson should match canonical JSON");

  relays.StopAll();
}

void TestFleetHealthSummaryToJsonEscapingAndNonFinite() {
  prismd::FleetHealthSummary custom{};
  custom.total_profiles = 2;
  custom.healthy_profiles = 1;
  custom.warning_profiles = 1;
  custom.critical_profiles = 0;
  custom.average_health_score = std::numeric_limits<double>::quiet_NaN();
  custom.fleet_grade = "G\"\\\b\f\n\r\t";
  custom.fleet_grade.push_back('\x07');
  custom.status_buckets = {
      prismd::FleetHealthBucket{
          custom.fleet_grade, 1, std::numeric_limits<double>::infinity()},
      prismd::FleetHealthBucket{
          "neg\"inf\\x", 1, -std::numeric_limits<double>::infinity()},
  };

  const std::string expected_json =
      R"({"total_profiles":2,"healthy_profiles":1,"warning_profiles":1,"critical_profiles":0,"average_health_score":0.00,"fleet_grade":"G\"\\\b\f\n\r\t\u0007","status_buckets":[{"status":"G\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00},{"status":"neg\"inf\\x","count":1,"percentage":0.00}]})";
  Require(prismd::FleetHealthSummaryToJson(custom) == expected_json,
          "FleetHealthSummaryToJson must escape special chars and clamp non-finite doubles to 0.00");
}

void TestVaultKeyStatusEmptyAndPopulatedDataDirReady() {
  ScopedTempDir temp_dir("vault_key_ready");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(data_dir / "profiles");
  prismd::SnapshotStore snapshots(data_dir / "snapshots");

  // Empty store with ready data_dir
  const prismd::VaultKeyStatus empty_status =
      prismd::BuildVaultKeyStatus(store, snapshots, data_dir.string());

  Require(empty_status.cipher_suite == "AES-256-GCM",
          "cipher_suite should be \"AES-256-GCM\"");
  Require(empty_status.kdf == "PBKDF2-HMAC-SHA256",
          "kdf should be \"PBKDF2-HMAC-SHA256\"");
  Require(empty_status.key_bits == 256, "key_bits should be 256");
  Require(empty_status.nonce_bits == 96, "nonce_bits should be 96");
  Require(empty_status.tag_bits == 128, "tag_bits should be 128");
  Require(empty_status.profile_count == 0,
          "empty store profile_count should be 0");
  Require(empty_status.snapshot_count == 0,
          "empty store snapshot_count should be 0");
  Require(empty_status.data_dir_ready,
          "existing directory data_dir_ready should be true");
  Require(empty_status.zero_knowledge_enforced,
          "zero_knowledge_enforced should be true");

  const std::string expected_empty_json =
      R"({"cipher_suite":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"nonce_bits":96,"tag_bits":128,"profile_count":0,"snapshot_count":0,"data_dir_ready":true,"zero_knowledge_enforced":true})";
  Require(prismd::VaultKeyStatusToJson(empty_status) == expected_empty_json,
          "empty VaultKeyStatusToJson should match canonical JSON");

  // Populated store with 2 profiles and 3 total snapshots
  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultWin1", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "VaultWin2", "real-windows11-rtx4070-us", "gecko");
  Require(snapshots.CreateSnapshot(p1, "snap-a").has_value(),
          "p1 snap-a should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-b").has_value(),
          "p1 snap-b should succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-c").has_value(),
          "p2 snap-c should succeed");

  const prismd::VaultKeyStatus pop_status =
      prismd::BuildVaultKeyStatus(store, snapshots, data_dir.string());

  Require(pop_status.cipher_suite == "AES-256-GCM",
          "populated cipher_suite should be \"AES-256-GCM\"");
  Require(pop_status.kdf == "PBKDF2-HMAC-SHA256",
          "populated kdf should be \"PBKDF2-HMAC-SHA256\"");
  Require(pop_status.key_bits == 256, "populated key_bits should be 256");
  Require(pop_status.nonce_bits == 96, "populated nonce_bits should be 96");
  Require(pop_status.tag_bits == 128, "populated tag_bits should be 128");
  Require(pop_status.profile_count == 2,
          "populated profile_count should be 2");
  Require(pop_status.snapshot_count == 3,
          "populated snapshot_count should be 3");
  Require(pop_status.data_dir_ready,
          "populated data_dir_ready should be true");
  Require(pop_status.zero_knowledge_enforced,
          "populated zero_knowledge_enforced should be true");

  const std::string expected_pop_json =
      R"({"cipher_suite":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"nonce_bits":96,"tag_bits":128,"profile_count":2,"snapshot_count":3,"data_dir_ready":true,"zero_knowledge_enforced":true})";
  Require(prismd::VaultKeyStatusToJson(pop_status) == expected_pop_json,
          "populated VaultKeyStatusToJson should match canonical JSON");
}

void TestVaultKeyStatusDataDirNotReadyEdgeCases() {
  ScopedTempDir temp_dir("vault_key_not_ready");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  // 1. Empty data_dir string
  const prismd::VaultKeyStatus empty_path_status =
      prismd::BuildVaultKeyStatus(store, snapshots, "");
  Require(!empty_path_status.data_dir_ready,
          "empty data_dir string should yield data_dir_ready == false");
  Require(empty_path_status.zero_knowledge_enforced,
          "zero_knowledge_enforced must remain true when data_dir is empty");

  // 2. Non-existent directory
  const std::filesystem::path missing_dir = temp_dir.path / "does_not_exist";
  const prismd::VaultKeyStatus missing_status =
      prismd::BuildVaultKeyStatus(store, snapshots, missing_dir.string());
  Require(!missing_status.data_dir_ready,
          "non-existent data_dir should yield data_dir_ready == false");
  Require(missing_status.zero_knowledge_enforced,
          "zero_knowledge_enforced must remain true for missing data_dir");

  const std::string expected_missing_json =
      R"({"cipher_suite":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","key_bits":256,"nonce_bits":96,"tag_bits":128,"profile_count":0,"snapshot_count":0,"data_dir_ready":false,"zero_knowledge_enforced":true})";
  Require(prismd::VaultKeyStatusToJson(missing_status) == expected_missing_json,
          "missing data_dir VaultKeyStatusToJson should match canonical JSON");

  // 3. Regular file instead of directory
  const std::filesystem::path file_path = temp_dir.path / "not_a_dir.txt";
  {
    std::ofstream ofs(file_path);
    ofs << "regular-file";
  }
  const prismd::VaultKeyStatus file_status =
      prismd::BuildVaultKeyStatus(store, snapshots, file_path.string());
  Require(!file_status.data_dir_ready,
          "regular file path should yield data_dir_ready == false");
  Require(file_status.zero_knowledge_enforced,
          "zero_knowledge_enforced must remain true for regular file path");
}

void TestVaultKeyStatusToJsonEscaping() {
  prismd::VaultKeyStatus custom{};
  custom.cipher_suite = "AES\"\\\b\f\n\r\t";
  custom.cipher_suite.push_back('\x07');
  custom.kdf = "KDF\"\\x";
  custom.key_bits = 256;
  custom.nonce_bits = 96;
  custom.tag_bits = 128;
  custom.profile_count = 4;
  custom.snapshot_count = 9;
  custom.data_dir_ready = false;
  custom.zero_knowledge_enforced = false;

  const std::string expected_json =
      R"({"cipher_suite":"AES\"\\\b\f\n\r\t\u0007","kdf":"KDF\"\\x","key_bits":256,"nonce_bits":96,"tag_bits":128,"profile_count":4,"snapshot_count":9,"data_dir_ready":false,"zero_knowledge_enforced":false})";
  Require(prismd::VaultKeyStatusToJson(custom) == expected_json,
          "VaultKeyStatusToJson must escape special chars and serialize booleans");
}

}  // namespace

int main() {
  TestFleetHealthSummaryEmptyStore();
  TestFleetHealthSummaryPopulatedRealAnchorWithSnapshot();
  TestFleetHealthSummaryMultiBucketGradesAndDeletedExclusion();
  TestFleetHealthSummaryToJsonEscapingAndNonFinite();

  TestVaultKeyStatusEmptyAndPopulatedDataDirReady();
  TestVaultKeyStatusDataDirNotReadyEdgeCases();
  TestVaultKeyStatusToJsonEscaping();

  std::cout << R"({"suite":"prismd_health_summary_and_vault_key_status","status":"PASS"})"
            << "\n";
  return 0;
}
