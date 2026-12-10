// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Storage Partitioning Auditor and
// Per-Profile TLS Partition & QUIC Isolation Status

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "profile_store.h"
#include "proxy_relay.h"
#include "storage_partition_audit.h"
#include "tls_partition_status.h"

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
           ("prismd_storage_tls_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestStoragePartitionAuditEmptyStore() {
  ScopedTempDir temp_dir("storage_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::StoragePartitionAudit audit =
      prismd::BuildStoragePartitionAudit(store);

  Require(audit.fpi_storage_key_enforced,
          "empty store fpi_storage_key_enforced should be true");
  Require(audit.broadcast_channel_isolated,
          "empty store broadcast_channel_isolated should be true");
  Require(audit.shared_worker_isolated,
          "empty store shared_worker_isolated should be true");
  Require(audit.web_locks_isolated,
          "empty store web_locks_isolated should be true");
  Require(audit.quota_gib_bucketing_enabled,
          "empty store quota_gib_bucketing_enabled should be true");
  Require(audit.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(audit.partitioned_profiles == 0,
          "empty store partitioned_profiles should be 0");
  Require(std::fabs(audit.partition_coverage_pct - 100.0) < 1e-9,
          "empty store partition_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"fpi_storage_key_enforced":true,"broadcast_channel_isolated":true,"shared_worker_isolated":true,"web_locks_isolated":true,"quota_gib_bucketing_enabled":true,"total_profiles":0,"partitioned_profiles":0,"partition_coverage_pct":100.00})";
  Require(prismd::StoragePartitionAuditToJson(audit) == expected_json,
          "empty StoragePartitionAuditToJson should match canonical JSON");
}

void TestStoragePartitionAuditPopulatedAndDeletion() {
  ScopedTempDir temp_dir("storage_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "StorageAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "StorageBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "StorageGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::StoragePartitionAudit populated =
      prismd::BuildStoragePartitionAudit(store);
  Require(populated.fpi_storage_key_enforced,
          "populated store fpi_storage_key_enforced should be true");
  Require(populated.broadcast_channel_isolated,
          "populated store broadcast_channel_isolated should be true");
  Require(populated.shared_worker_isolated,
          "populated store shared_worker_isolated should be true");
  Require(populated.web_locks_isolated,
          "populated store web_locks_isolated should be true");
  Require(populated.quota_gib_bucketing_enabled,
          "populated store quota_gib_bucketing_enabled should be true");
  Require(populated.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(populated.partitioned_profiles == 3,
          "populated store partitioned_profiles should be 3");
  Require(std::fabs(populated.partition_coverage_pct - 100.0) < 1e-9,
          "populated store partition_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"fpi_storage_key_enforced":true,"broadcast_channel_isolated":true,"shared_worker_isolated":true,"web_locks_isolated":true,"quota_gib_bucketing_enabled":true,"total_profiles":3,"partitioned_profiles":3,"partition_coverage_pct":100.00})";
  Require(prismd::StoragePartitionAuditToJson(populated) ==
              expected_populated_json,
          "populated StoragePartitionAuditToJson should match canonical JSON");

  // Delete one profile and verify counts and coverage reflect remaining active profiles.
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::StoragePartitionAudit after_delete =
      prismd::BuildStoragePartitionAudit(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.partitioned_profiles == 2,
          "after delete partitioned_profiles should be 2");
  Require(std::fabs(after_delete.partition_coverage_pct - 100.0) < 1e-9,
          "after delete partition_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"fpi_storage_key_enforced":true,"broadcast_channel_isolated":true,"shared_worker_isolated":true,"web_locks_isolated":true,"quota_gib_bucketing_enabled":true,"total_profiles":2,"partitioned_profiles":2,"partition_coverage_pct":100.00})";
  Require(prismd::StoragePartitionAuditToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete StoragePartitionAuditToJson should match canonical JSON");
}

void TestStoragePartitionAuditToJsonCustomAndNonFinite() {
  prismd::StoragePartitionAudit mixed{};
  mixed.fpi_storage_key_enforced = false;
  mixed.broadcast_channel_isolated = true;
  mixed.shared_worker_isolated = false;
  mixed.web_locks_isolated = true;
  mixed.quota_gib_bucketing_enabled = false;
  mixed.total_profiles = 8;
  mixed.partitioned_profiles = 6;
  mixed.partition_coverage_pct = 75.0;

  const std::string expected_mixed =
      R"({"fpi_storage_key_enforced":false,"broadcast_channel_isolated":true,"shared_worker_isolated":false,"web_locks_isolated":true,"quota_gib_bucketing_enabled":false,"total_profiles":8,"partitioned_profiles":6,"partition_coverage_pct":75.00})";
  Require(prismd::StoragePartitionAuditToJson(mixed) == expected_mixed,
          "mixed StoragePartitionAuditToJson should serialize all keys accurately");

  prismd::StoragePartitionAudit all_false{};
  all_false.fpi_storage_key_enforced = false;
  all_false.broadcast_channel_isolated = false;
  all_false.shared_worker_isolated = false;
  all_false.web_locks_isolated = false;
  all_false.quota_gib_bucketing_enabled = false;
  all_false.total_profiles = 4;
  all_false.partitioned_profiles = 1;
  all_false.partition_coverage_pct = 25.5;

  const std::string expected_all_false =
      R"({"fpi_storage_key_enforced":false,"broadcast_channel_isolated":false,"shared_worker_isolated":false,"web_locks_isolated":false,"quota_gib_bucketing_enabled":false,"total_profiles":4,"partitioned_profiles":1,"partition_coverage_pct":25.50})";
  Require(prismd::StoragePartitionAuditToJson(all_false) == expected_all_false,
          "all-false StoragePartitionAuditToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"fpi_storage_key_enforced":false,"broadcast_channel_isolated":false,"shared_worker_isolated":false,"web_locks_isolated":false,"quota_gib_bucketing_enabled":false,"total_profiles":4,"partitioned_profiles":1,"partition_coverage_pct":0.00})";

  all_false.partition_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::StoragePartitionAuditToJson(all_false) == expected_clamped,
          "StoragePartitionAuditToJson must clamp NaN coverage_pct to 0.00");

  all_false.partition_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::StoragePartitionAuditToJson(all_false) == expected_clamped,
          "StoragePartitionAuditToJson must clamp +inf coverage_pct to 0.00");

  all_false.partition_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::StoragePartitionAuditToJson(all_false) == expected_clamped,
          "StoragePartitionAuditToJson must clamp -inf coverage_pct to 0.00");
}

void TestTlsPartitionStatusEmptyStore() {
  ScopedTempDir temp_dir("tls_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::TlsPartitionStatus status =
      prismd::BuildTlsPartitionStatus(store, relays);

  Require(status.session_ticket_fpi_isolated,
          "empty store session_ticket_fpi_isolated should be true");
  Require(status.ocsp_cache_isolated,
          "empty store ocsp_cache_isolated should be true");
  Require(status.client_cert_cache_isolated,
          "empty store client_cert_cache_isolated should be true");
  Require(status.quic_coalescing_isolated,
          "empty store quic_coalescing_isolated should be true");
  Require(status.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(status.active_relays == 0,
          "empty store active_relays should be 0");
  Require(std::fabs(status.tls_isolation_coverage_pct - 100.0) < 1e-9,
          "empty store tls_isolation_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"session_ticket_fpi_isolated":true,"ocsp_cache_isolated":true,"client_cert_cache_isolated":true,"quic_coalescing_isolated":true,"total_profiles":0,"active_relays":0,"tls_isolation_coverage_pct":100.00})";
  Require(prismd::TlsPartitionStatusToJson(status) == expected_json,
          "empty TlsPartitionStatusToJson should match canonical JSON");
}

void TestTlsPartitionStatusPopulatedAndRelays() {
  ScopedTempDir temp_dir("tls_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "TlsAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "TlsBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "TlsGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  // Populated store with no active relays yet.
  const prismd::TlsPartitionStatus no_relays =
      prismd::BuildTlsPartitionStatus(store, relays);
  Require(no_relays.session_ticket_fpi_isolated,
          "populated store session_ticket_fpi_isolated should be true");
  Require(no_relays.ocsp_cache_isolated,
          "populated store ocsp_cache_isolated should be true");
  Require(no_relays.client_cert_cache_isolated,
          "populated store client_cert_cache_isolated should be true");
  Require(no_relays.quic_coalescing_isolated,
          "populated store quic_coalescing_isolated should be true");
  Require(no_relays.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(no_relays.active_relays == 0,
          "populated store without relays active_relays should be 0");
  Require(std::fabs(no_relays.tls_isolation_coverage_pct - 100.0) < 1e-9,
          "populated store tls_isolation_coverage_pct should be 100.0");

  // Start loopback relays for p1 (http), p2 (socks5), and an orphan id.
  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "http";
  cfg1.upstream_host = "tls-alpha.example.com";
  cfg1.upstream_port = 8080;

  prismd::ProxyRelayConfig cfg2{};
  cfg2.profile_id = p2.id;
  cfg2.upstream_scheme = "socks5";
  cfg2.upstream_host = "tls-beta.example.com";
  cfg2.upstream_port = 1080;

  prismd::ProxyRelayConfig cfg_orphan{};
  cfg_orphan.profile_id = "orphan-tls-profile-id";
  cfg_orphan.upstream_scheme = "socks5";
  cfg_orphan.upstream_host = "tls-orphan.example.com";
  cfg_orphan.upstream_port = 1081;

  const std::optional<prismd::ProxyRelayInfo> r1 = relays.StartRelay(cfg1);
  const std::optional<prismd::ProxyRelayInfo> r2 = relays.StartRelay(cfg2);
  const std::optional<prismd::ProxyRelayInfo> r_orphan =
      relays.StartRelay(cfg_orphan);
  Require(r1.has_value() && r1->local_host == "127.0.0.1" && r1->local_port != 0,
          "StartRelay for p1 should bind on loopback");
  Require(r2.has_value() && r2->local_host == "127.0.0.1" && r2->local_port != 0,
          "StartRelay for p2 should bind on loopback");
  Require(r_orphan.has_value() && r_orphan->local_host == "127.0.0.1" &&
              r_orphan->local_port != 0,
          "StartRelay for orphan should bind on loopback");

  const prismd::TlsPartitionStatus with_relays =
      prismd::BuildTlsPartitionStatus(store, relays);
  Require(with_relays.session_ticket_fpi_isolated,
          "with relays session_ticket_fpi_isolated should be true");
  Require(with_relays.ocsp_cache_isolated,
          "with relays ocsp_cache_isolated should be true");
  Require(with_relays.client_cert_cache_isolated,
          "with relays client_cert_cache_isolated should be true");
  Require(with_relays.quic_coalescing_isolated,
          "loopback relays quic_coalescing_isolated should be true");
  Require(with_relays.total_profiles == 3,
          "with relays total_profiles should be 3");
  Require(with_relays.active_relays == 3,
          "all 3 active loopback relays should be counted");
  Require(std::fabs(with_relays.tls_isolation_coverage_pct - 100.0) < 1e-9,
          "with relays tls_isolation_coverage_pct should be 100.0");

  const std::string expected_relays_json =
      R"({"session_ticket_fpi_isolated":true,"ocsp_cache_isolated":true,"client_cert_cache_isolated":true,"quic_coalescing_isolated":true,"total_profiles":3,"active_relays":3,"tls_isolation_coverage_pct":100.00})";
  Require(prismd::TlsPartitionStatusToJson(with_relays) == expected_relays_json,
          "populated TlsPartitionStatusToJson should match canonical JSON");

  // Stop p1's relay and delete p2; verify updated active profile and relay counts.
  Require(relays.StopRelay(p1.id), "StopRelay should succeed for p1");
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");

  const prismd::TlsPartitionStatus after_changes =
      prismd::BuildTlsPartitionStatus(store, relays);
  Require(after_changes.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_changes.active_relays == 2,
          "two relays (p2 and orphan) should remain active");
  Require(after_changes.quic_coalescing_isolated,
          "remaining loopback relays should preserve quic_coalescing_isolated");
  Require(std::fabs(after_changes.tls_isolation_coverage_pct - 100.0) < 1e-9,
          "after delete tls_isolation_coverage_pct should remain 100.0");

  relays.StopAll();
  const prismd::TlsPartitionStatus after_stop_all =
      prismd::BuildTlsPartitionStatus(store, relays);
  Require(after_stop_all.active_relays == 0,
          "StopAll should reduce active_relays to 0");
  Require(after_stop_all.total_profiles == 2,
          "StopAll should leave total_profiles at 2");
  Require(after_stop_all.quic_coalescing_isolated,
          "StopAll should keep quic_coalescing_isolated true");
}

void TestTlsPartitionStatusToJsonCustomAndNonFinite() {
  prismd::TlsPartitionStatus mixed{};
  mixed.session_ticket_fpi_isolated = false;
  mixed.ocsp_cache_isolated = true;
  mixed.client_cert_cache_isolated = false;
  mixed.quic_coalescing_isolated = true;
  mixed.total_profiles = 5;
  mixed.active_relays = 2;
  mixed.tls_isolation_coverage_pct = 60.25;

  const std::string expected_mixed =
      R"({"session_ticket_fpi_isolated":false,"ocsp_cache_isolated":true,"client_cert_cache_isolated":false,"quic_coalescing_isolated":true,"total_profiles":5,"active_relays":2,"tls_isolation_coverage_pct":60.25})";
  Require(prismd::TlsPartitionStatusToJson(mixed) == expected_mixed,
          "mixed TlsPartitionStatusToJson should serialize all keys accurately");

  prismd::TlsPartitionStatus all_false{};
  all_false.session_ticket_fpi_isolated = false;
  all_false.ocsp_cache_isolated = false;
  all_false.client_cert_cache_isolated = false;
  all_false.quic_coalescing_isolated = false;
  all_false.total_profiles = 3;
  all_false.active_relays = 1;
  all_false.tls_isolation_coverage_pct = 33.33;

  const std::string expected_all_false =
      R"({"session_ticket_fpi_isolated":false,"ocsp_cache_isolated":false,"client_cert_cache_isolated":false,"quic_coalescing_isolated":false,"total_profiles":3,"active_relays":1,"tls_isolation_coverage_pct":33.33})";
  Require(prismd::TlsPartitionStatusToJson(all_false) == expected_all_false,
          "all-false TlsPartitionStatusToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"session_ticket_fpi_isolated":false,"ocsp_cache_isolated":false,"client_cert_cache_isolated":false,"quic_coalescing_isolated":false,"total_profiles":3,"active_relays":1,"tls_isolation_coverage_pct":0.00})";

  all_false.tls_isolation_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::TlsPartitionStatusToJson(all_false) == expected_clamped,
          "TlsPartitionStatusToJson must clamp NaN coverage_pct to 0.00");

  all_false.tls_isolation_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::TlsPartitionStatusToJson(all_false) == expected_clamped,
          "TlsPartitionStatusToJson must clamp +inf coverage_pct to 0.00");

  all_false.tls_isolation_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::TlsPartitionStatusToJson(all_false) == expected_clamped,
          "TlsPartitionStatusToJson must clamp -inf coverage_pct to 0.00");
}

}  // namespace

int main() {
  TestStoragePartitionAuditEmptyStore();
  TestStoragePartitionAuditPopulatedAndDeletion();
  TestStoragePartitionAuditToJsonCustomAndNonFinite();

  TestTlsPartitionStatusEmptyStore();
  TestTlsPartitionStatusPopulatedAndRelays();
  TestTlsPartitionStatusToJsonCustomAndNonFinite();

  std::cout << R"({"suite":"prismd_storage_and_tls_partition","status":"PASS"})"
            << "\n";
  return 0;
}
