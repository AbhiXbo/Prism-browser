// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Proxy Health Evaluator
// and Hardware Anchor CPU Core Count & Memory Summary Aggregator

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "anchor_cpu_summary.h"
#include "fleet_proxy_health.h"
#include "profile_store.h"
#include "proxy_relay.h"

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
           ("prismd_ph_cs_harden_" + suffix + "_" + std::to_string(now));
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

void AssertFleetProxyHealthInvariants(const prismd::FleetProxyHealth& health) {
  Require(health.profiles_with_proxy + health.direct_profiles ==
              health.total_profiles,
          "profiles_with_proxy + direct_profiles must equal total_profiles");
  Require(health.profiles_with_active_relay +
                  health.profiles_with_inactive_relay ==
              health.profiles_with_proxy,
          "active + inactive relays must equal profiles_with_proxy");
  Require(health.profiles.size() == health.total_profiles,
          "profiles vector size must equal total_profiles");
  Require(std::isfinite(health.active_relay_coverage_pct),
          "active_relay_coverage_pct must be finite");
  Require(health.active_relay_coverage_pct >= 0.0 &&
              health.active_relay_coverage_pct <= 100.0,
          "active_relay_coverage_pct must be bounded in [0, 100]");

  if (health.total_profiles == 0) {
    Require(std::fabs(health.active_relay_coverage_pct - 0.0) < 1e-9,
            "zero total_profiles must have 0.0 active_relay_coverage_pct");
  } else {
    const double expected_pct =
        100.0 * static_cast<double>(health.profiles_with_active_relay) /
        static_cast<double>(health.total_profiles);
    Require(std::fabs(health.active_relay_coverage_pct - expected_pct) < 1e-9,
            "active_relay_coverage_pct must equal active / total * 100");
  }

  std::size_t active_entries = 0;
  std::size_t inactive_entries = 0;
  std::size_t direct_entries = 0;
  for (std::size_t i = 0; i < health.profiles.size(); ++i) {
    const auto& entry = health.profiles[i];
    if (entry.status == "active") {
      Require(entry.has_proxy && entry.relay_active,
              "active entry must have has_proxy=true and relay_active=true");
      ++active_entries;
    } else if (entry.status == "inactive") {
      Require(entry.has_proxy && !entry.relay_active,
              "inactive entry must have has_proxy=true and relay_active=false");
      ++inactive_entries;
    } else if (entry.status == "direct") {
      Require(!entry.has_proxy && !entry.relay_active,
              "direct entry must have has_proxy=false and relay_active=false");
      ++direct_entries;
    } else {
      Require(false, "entry status must be active, inactive, or direct");
    }

    if (i > 0) {
      const auto& prev = health.profiles[i - 1];
      Require(prev.profile_id < entry.profile_id ||
                  (prev.profile_id == entry.profile_id &&
                   prev.name <= entry.name),
              "profiles must be sorted by profile_id asc then name asc");
    }
  }

  Require(active_entries == health.profiles_with_active_relay,
          "counted active entries must match profiles_with_active_relay");
  Require(inactive_entries == health.profiles_with_inactive_relay,
          "counted inactive entries must match profiles_with_inactive_relay");
  Require(direct_entries == health.direct_profiles,
          "counted direct entries must match direct_profiles");
}

void AssertAnchorCpuSummaryInvariants(const prismd::AnchorCpuSummary& summary) {
  Require(summary.unique_core_counts == summary.by_cores.size(),
          "unique_core_counts must equal by_cores.size()");
  Require(summary.unique_memory_gb == summary.by_memory_gb.size(),
          "unique_memory_gb must equal by_memory_gb.size()");
  Require(summary.unique_core_counts <= summary.total_anchors,
          "unique_core_counts must not exceed total_anchors");
  Require(summary.unique_memory_gb <= summary.total_anchors,
          "unique_memory_gb must not exceed total_anchors");

  auto check_buckets = [&](const std::vector<prismd::AnchorCpuBucket>& vec) {
    std::size_t count_sum = 0;
    double pct_sum = 0.0;
    for (std::size_t i = 0; i < vec.size(); ++i) {
      const auto& bucket = vec[i];
      Require(!bucket.label.empty(), "CPU/memory bucket label must be non-empty");
      Require(bucket.count >= 1 && bucket.count <= summary.total_anchors,
              "bucket count must be in [1, total_anchors]");
      Require(std::isfinite(bucket.percentage),
              "bucket percentage must be finite");
      Require(bucket.percentage > 0.0 && bucket.percentage <= 100.0,
              "bucket percentage must be bounded in (0, 100]");
      const double expected_pct =
          100.0 * static_cast<double>(bucket.count) /
          static_cast<double>(summary.total_anchors);
      Require(std::fabs(bucket.percentage - expected_pct) < 1e-9,
              "bucket percentage must equal count / total_anchors * 100");
      count_sum += bucket.count;
      pct_sum += bucket.percentage;
      if (i > 0) {
        const auto& prev = vec[i - 1];
        Require(prev.count > bucket.count ||
                    (prev.count == bucket.count && prev.label < bucket.label),
                "buckets must be sorted by count desc then label asc");
      }
    }
    Require(count_sum == summary.total_anchors,
            "sum of bucket counts must equal total_anchors");
    if (summary.total_anchors == 0) {
      Require(std::fabs(pct_sum - 0.0) < 1e-9,
              "empty bucket percentage sum must be 0.0");
    } else {
      Require(std::fabs(pct_sum - 100.0) < 1e-6,
              "non-empty bucket percentage sum must equal 100.0");
    }
  };

  check_buckets(summary.by_cores);
  check_buckets(summary.by_memory_gb);
}

void TestEmptyStoresAndDeletedOnlyFleet() {
  ScopedTempDir temp_dir("empty_stores");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const std::string expected_empty_health_json =
      R"({"total_profiles":0,"profiles_with_proxy":0,"profiles_with_active_relay":0,"profiles_with_inactive_relay":0,"direct_profiles":0,"active_relay_coverage_pct":0.00,"profiles":[]})";

  // 1. Empty store + empty relay manager.
  const prismd::FleetProxyHealth empty_health =
      prismd::BuildFleetProxyHealth(store, relays);
  AssertFleetProxyHealthInvariants(empty_health);
  Require(empty_health.total_profiles == 0,
          "empty store must have total_profiles == 0");
  Require(prismd::FleetProxyHealthToJson(empty_health) ==
              expected_empty_health_json,
          "empty FleetProxyHealthToJson must match canonical JSON");

  // 2. Empty store + orphan active relay for nonexistent profile.
  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = "orphan-profile-id";
  orphan_cfg.upstream_scheme = "socks5";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 1080;
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "starting orphan relay should succeed");

  const prismd::FleetProxyHealth orphan_health =
      prismd::BuildFleetProxyHealth(store, relays);
  AssertFleetProxyHealthInvariants(orphan_health);
  Require(orphan_health.total_profiles == 0 &&
              orphan_health.profiles_with_active_relay == 0,
          "orphan relays must not inflate empty store totals");
  Require(prismd::FleetProxyHealthToJson(orphan_health) ==
              expected_empty_health_json,
          "empty store with orphan relay must serialize as empty JSON");

  // 3. Store containing only deleted profiles (with and without active relays).
  const prismd::ProfileRecord ghost_relayed = store.CreateProfile(
      "GhostRelayed", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord ghost_direct =
      store.CreateProfile("GhostDirect", "real-macos15-m3pro-us", "gecko");
  prismd::ProxyRelayConfig ghost_cfg{};
  ghost_cfg.profile_id = ghost_relayed.id;
  ghost_cfg.upstream_scheme = "http";
  ghost_cfg.upstream_host = "127.0.0.1";
  ghost_cfg.upstream_port = 8080;
  Require(relays.StartRelay(ghost_cfg).has_value(),
          "starting relay on ghost profile should succeed");
  Require(store.DeleteProfile(ghost_relayed.id) &&
              store.DeleteProfile(ghost_direct.id),
          "deleting ghost profiles must succeed");

  const prismd::FleetProxyHealth all_deleted_health =
      prismd::BuildFleetProxyHealth(store, relays);
  AssertFleetProxyHealthInvariants(all_deleted_health);
  Require(all_deleted_health.total_profiles == 0 &&
              all_deleted_health.profiles.empty(),
          "store with only deleted profiles must report 0 active profiles");
  Require(prismd::FleetProxyHealthToJson(all_deleted_health) ==
              expected_empty_health_json,
          "deleted-only store must serialize identically to empty store");

  relays.StopAll();

  // 4. Empty anchor vector -> zeroed CPU summary.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::AnchorCpuSummary empty_cpu =
      prismd::BuildAnchorCpuSummary(empty_anchors);
  AssertAnchorCpuSummaryInvariants(empty_cpu);
  Require(empty_cpu.total_anchors == 0 && empty_cpu.unique_core_counts == 0 &&
              empty_cpu.unique_memory_gb == 0,
          "empty anchor list must yield zero CPU summary");
  const std::string expected_empty_cpu_json =
      R"({"total_anchors":0,"unique_core_counts":0,"unique_memory_gb":0,"by_cores":[],"by_memory_gb":[]})";
  Require(prismd::AnchorCpuSummaryToJson(empty_cpu) == expected_empty_cpu_json,
          "empty AnchorCpuSummaryToJson must match canonical JSON");
}

void TestPopulatedProfilesAndRelaysLifecycle() {
  ScopedTempDir temp_dir("populated_relays");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p_socks = store.CreateProfile(
      "AlphaSocks", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_http_auth = store.CreateProfile(
      "BetaHttpAuth", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p_restarted = store.CreateProfile(
      "GammaRestarted", "real-linux-rtx4080-de", "chromium");
  const prismd::ProfileRecord p_stopped = store.CreateProfile(
      "DeltaStopped", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_direct = store.CreateProfile(
      "EpsilonDirect", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "ZetaDeleted", "real-linux-rtx4080-de", "chromium");

  // Active SOCKS5 relay.
  prismd::ProxyRelayConfig socks_cfg{};
  socks_cfg.profile_id = p_socks.id;
  socks_cfg.upstream_scheme = "socks5";
  socks_cfg.upstream_host = "127.0.0.1";
  socks_cfg.upstream_port = 1080;
  Require(relays.StartRelay(socks_cfg).has_value(),
          "starting socks5 relay must succeed");

  // Active authenticated HTTP relay.
  prismd::ProxyRelayConfig http_auth_cfg{};
  http_auth_cfg.profile_id = p_http_auth.id;
  http_auth_cfg.upstream_scheme = "http";
  http_auth_cfg.upstream_host = "127.0.0.1";
  http_auth_cfg.upstream_port = 8080;
  http_auth_cfg.username = "user1";
  http_auth_cfg.password = "pass1";
  Require(relays.StartRelay(http_auth_cfg).has_value(),
          "starting authenticated http relay must succeed");

  // Start, stop, then restart relay on p_restarted.
  prismd::ProxyRelayConfig restart_cfg{};
  restart_cfg.profile_id = p_restarted.id;
  restart_cfg.upstream_scheme = "http";
  restart_cfg.upstream_host = "127.0.0.1";
  restart_cfg.upstream_port = 8082;
  Require(relays.StartRelay(restart_cfg).has_value(),
          "initial start on p_restarted must succeed");
  Require(relays.StopRelay(p_restarted.id),
          "stopping relay on p_restarted must succeed");
  restart_cfg.upstream_scheme = "socks5";
  restart_cfg.upstream_port = 1085;
  Require(relays.StartRelay(restart_cfg).has_value(),
          "restarting relay on p_restarted must succeed");

  // Start and stop relay on p_stopped -> reverts to direct.
  prismd::ProxyRelayConfig stop_cfg{};
  stop_cfg.profile_id = p_stopped.id;
  stop_cfg.upstream_scheme = "http";
  stop_cfg.upstream_host = "127.0.0.1";
  stop_cfg.upstream_port = 8083;
  Require(relays.StartRelay(stop_cfg).has_value(),
          "starting relay on p_stopped must succeed");
  Require(relays.StopRelay(p_stopped.id),
          "stopping relay on p_stopped must succeed");

  // Active relay on deleted profile + orphan relay on unknown ID.
  prismd::ProxyRelayConfig deleted_cfg{};
  deleted_cfg.profile_id = p_deleted.id;
  deleted_cfg.upstream_scheme = "socks5";
  deleted_cfg.upstream_host = "127.0.0.1";
  deleted_cfg.upstream_port = 1089;
  Require(relays.StartRelay(deleted_cfg).has_value(),
          "starting relay on p_deleted must succeed");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted must succeed");

  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = "nonexistent-profile-999";
  orphan_cfg.upstream_scheme = "http";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 8099;
  Require(relays.StartRelay(orphan_cfg).has_value(),
          "starting orphan relay must succeed");

  const prismd::FleetProxyHealth health =
      prismd::BuildFleetProxyHealth(store, relays);
  AssertFleetProxyHealthInvariants(health);

  Require(health.total_profiles == 5, "total_profiles should be 5");
  Require(health.profiles_with_proxy == 3, "profiles_with_proxy should be 3");
  Require(health.profiles_with_active_relay == 3,
          "profiles_with_active_relay should be 3");
  Require(health.profiles_with_inactive_relay == 0,
          "profiles_with_inactive_relay should be 0");
  Require(health.direct_profiles == 2, "direct_profiles should be 2");
  Require(std::fabs(health.active_relay_coverage_pct - 60.0) < 1e-9,
          "active_relay_coverage_pct should be 60.0 (3 / 5)");

  for (const auto& entry : health.profiles) {
    Require(entry.profile_id != p_deleted.id &&
                entry.profile_id != "nonexistent-profile-999",
            "deleted and orphan IDs must be excluded from health.profiles");
    if (entry.profile_id == p_socks.id || entry.profile_id == p_http_auth.id ||
        entry.profile_id == p_restarted.id) {
      Require(entry.has_proxy && entry.relay_active && entry.status == "active",
              "relayed profile must report active status");
    } else {
      Require(entry.profile_id == p_stopped.id ||
                  entry.profile_id == p_direct.id,
              "remaining entries must be stopped or direct profiles");
      Require(!entry.has_proxy && !entry.relay_active &&
                  entry.status == "direct",
              "stopped/direct profile must report direct status");
    }
  }

  const std::string json = prismd::FleetProxyHealthToJson(health);
  Require(!HasRawControlChar(json),
          "populated FleetProxyHealthToJson must not contain control chars");
  Require(json.find("\"active_relay_coverage_pct\":60.00") != std::string::npos,
          "populated JSON must contain 60.00 coverage");
  Require(json.find(p_deleted.id) == std::string::npos &&
              json.find("nonexistent-profile-999") == std::string::npos,
          "deleted and orphan profile IDs must not appear in JSON");

  relays.StopAll();

  // After StopAll(), all 5 profiles become direct with 0% coverage.
  const prismd::FleetProxyHealth after_stop =
      prismd::BuildFleetProxyHealth(store, relays);
  AssertFleetProxyHealthInvariants(after_stop);
  Require(after_stop.total_profiles == 5 &&
              after_stop.profiles_with_proxy == 0 &&
              after_stop.profiles_with_active_relay == 0 &&
              after_stop.direct_profiles == 5 &&
              std::fabs(after_stop.active_relay_coverage_pct - 0.0) < 1e-9,
          "StopAll must transition all profiles to direct with 0% coverage");
}

void TestPopulatedCpuSummaryBranchesAndBuiltinCatalog() {
  // Exercise every OS alias, hardware tier branch, whitespace trimming,
  // case-insensitivity, and fallback to "unknown".
  const std::vector<prismd::AnchorSummary> anchors = {
      // macOS / Darwin / OSX tiers
      {"mac-studio-ultra", "  MaCoS \t", "Apple M2 Ultra", "America/Los_Angeles"},
      {"mac-mbp-max", "darwin", "Apple M3 Max", "America/New_York"},
      {"mac-mbp-pro", "OSX", "Apple M3 Pro", "Europe/London"},
      {"mac-air-m3", "macos", "Apple M3", "Asia/Tokyo"},
      // Windows / Win32 / Win64 tiers
      {"win-rtx4090-us", "  WIN64\n", "NVIDIA GeForce RTX 4090", "America/New_York"},
      {"win-gaming-qhd", "win32", "AMD Radeon RX 5700", "America/Chicago"},
      {"win-office-laptop", "windows", "Intel Iris Xe", "Europe/Berlin"},
      // Linux / Ubuntu / Fedora / Debian tiers
      {"linux-workstation-de", "  UBUNTU ", "AMD RX 7900 XTX", "Europe/Berlin"},
      {"fedora-laptop-fr", "fedora", "Intel UHD Graphics", "Europe/Paris"},
      {"debian-server-nl", "debian", "llvmpipe", "Europe/Amsterdam"},
      // Android tablet/pro vs phone
      {"android-pixel-pro", "Android", "Mali-G715", "America/New_York"},
      {"android-phone-base", "android", "Adreno 740", "Asia/Kolkata"},
      // iOS / iPadOS / ChromeOS
      {"iphone-15", "iPhone", "Apple GPU", "America/Los_Angeles"},
      {"ipad-air", "iPadOS", "Apple M2", "Europe/London"},
      {"chromebook-us", "cros", "Intel UHD", "America/New_York"},
      // Unknown / blank OS
      {"custom-box", "freebsd", "VirtIO GPU", "UTC"},
      {"blank-os", "   \t  ", "", "UTC"},
  };

  // Expected derivations (17 anchors total):
  // Cores:
  //   24 cores: 1 (mac-studio-ultra)
  //   16 cores: 3 (win-rtx4090-us, linux-workstation-de, debian-server-nl)
  //   14 cores: 1 (mac-mbp-max)
  //   12 cores: 2 (mac-mbp-pro, win-gaming-qhd)
  //   8 cores:  6 (mac-air-m3, win-office-laptop, fedora-laptop-fr,
  //                android-pixel-pro, android-phone-base, ipad-air)
  //   6 cores:  1 (iphone-15)
  //   4 cores:  1 (chromebook-us)
  //   unknown:  2 (custom-box, blank-os)
  // Memory:
  //   64 GB:    1 (mac-studio-ultra)
  //   32 GB:    4 (mac-mbp-max, win-rtx4090-us, linux-workstation-de,
  //                debian-server-nl)
  //   16 GB:    4 (mac-mbp-pro, win-gaming-qhd, win-office-laptop,
  //                fedora-laptop-fr)
  //   8 GB:     4 (mac-air-m3, android-pixel-pro, ipad-air, chromebook-us)
  //   6 GB:     2 (android-phone-base, iphone-15)
  //   unknown:  2 (custom-box, blank-os)
  const prismd::AnchorCpuSummary summary =
      prismd::BuildAnchorCpuSummary(anchors);
  AssertAnchorCpuSummaryInvariants(summary);

  Require(summary.total_anchors == 17, "total_anchors should be 17");
  Require(summary.unique_core_counts == 8, "unique_core_counts should be 8");
  Require(summary.unique_memory_gb == 6, "unique_memory_gb should be 6");

  // Core bucket ordering: count desc, then ASCII label asc.
  Require(summary.by_cores[0].label == "8 cores" &&
              summary.by_cores[0].count == 6,
          "by_cores[0] must be 8 cores (6)");
  Require(summary.by_cores[1].label == "16 cores" &&
              summary.by_cores[1].count == 3,
          "by_cores[1] must be 16 cores (3)");
  Require(summary.by_cores[2].label == "12 cores" &&
              summary.by_cores[2].count == 2 &&
              summary.by_cores[3].label == "unknown" &&
              summary.by_cores[3].count == 2,
          "count-2 core buckets must tie-break: 12 cores < unknown");
  Require(summary.by_cores[4].label == "14 cores" &&
              summary.by_cores[5].label == "24 cores" &&
              summary.by_cores[6].label == "4 cores" &&
              summary.by_cores[7].label == "6 cores",
          "count-1 core buckets must tie-break in strict ASCII order");

  // Memory bucket ordering: count-4 tie-break ("16 GB" < "32 GB" < "8 GB"),
  // then count-2 ("6 GB" < "unknown"), then count-1 ("64 GB").
  Require(summary.by_memory_gb[0].label == "16 GB" &&
              summary.by_memory_gb[0].count == 4 &&
              summary.by_memory_gb[1].label == "32 GB" &&
              summary.by_memory_gb[1].count == 4 &&
              summary.by_memory_gb[2].label == "8 GB" &&
              summary.by_memory_gb[2].count == 4,
          "count-4 memory buckets must tie-break: 16 GB < 32 GB < 8 GB");
  Require(summary.by_memory_gb[3].label == "6 GB" &&
              summary.by_memory_gb[3].count == 2 &&
              summary.by_memory_gb[4].label == "unknown" &&
              summary.by_memory_gb[4].count == 2,
          "count-2 memory buckets must tie-break: 6 GB < unknown");
  Require(summary.by_memory_gb[5].label == "64 GB" &&
              summary.by_memory_gb[5].count == 1,
          "by_memory_gb[5] must be 64 GB (1)");

  const std::string json = prismd::AnchorCpuSummaryToJson(summary);
  Require(!HasRawControlChar(json),
          "populated AnchorCpuSummaryToJson must not contain control chars");

  // Real built-in catalog check.
  const std::vector<prismd::AnchorSummary> builtin =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!builtin.empty(), "builtin anchors catalog must be non-empty");
  const prismd::AnchorCpuSummary builtin_summary =
      prismd::BuildAnchorCpuSummary(builtin);
  AssertAnchorCpuSummaryInvariants(builtin_summary);
  const std::string builtin_json =
      prismd::AnchorCpuSummaryToJson(builtin_summary);
  Require(!HasRawControlChar(builtin_json),
          "builtin AnchorCpuSummaryToJson must not contain control chars");
}

void TestJsonEscapingAndNonFiniteClamping() {
  // 1. FleetProxyHealthToJson: quotes, backslashes, control chars incl. NUL,
  //    JSON injection payloads, inactive status, and NaN / +Inf / -Inf.
  prismd::FleetProxyHealth health{};
  health.total_profiles = 3;
  health.profiles_with_proxy = 2;
  health.profiles_with_active_relay = 1;
  health.profiles_with_inactive_relay = 1;
  health.direct_profiles = 1;
  health.active_relay_coverage_pct = -std::numeric_limits<double>::infinity();

  prismd::ProfileProxyHealthEntry e1{};
  e1.profile_id = "id\",\"evil\":true\\x";
  e1.name = "n\b\f\n\r\t";
  e1.name.push_back('\0');
  e1.name.push_back('\x01');
  e1.name.push_back('\x1f');
  e1.has_proxy = true;
  e1.relay_active = false;
  e1.status = "inactive\"\\\x07";

  prismd::ProfileProxyHealthEntry e2{};
  e2.profile_id = "prof-2";
  e2.name = "Active";
  e2.has_proxy = true;
  e2.relay_active = true;
  e2.status = "active";

  prismd::ProfileProxyHealthEntry e3{};
  e3.profile_id = "prof-3";
  e3.name = "Direct";
  e3.has_proxy = false;
  e3.relay_active = false;
  e3.status = "direct";

  health.profiles = {e1, e2, e3};

  const std::string h_json = prismd::FleetProxyHealthToJson(health);
  Require(!HasRawControlChar(h_json),
          "FleetProxyHealthToJson must escape all control chars < 0x20");
  const std::string expected_h_json =
      R"({"total_profiles":3,"profiles_with_proxy":2,"profiles_with_active_relay":1,"profiles_with_inactive_relay":1,"direct_profiles":1,"active_relay_coverage_pct":0.00,"profiles":[{"profile_id":"id\",\"evil\":true\\x","name":"n\b\f\n\r\t\u0000\u0001\u001f","has_proxy":true,"relay_active":false,"status":"inactive\"\\\u0007"},{"profile_id":"prof-2","name":"Active","has_proxy":true,"relay_active":true,"status":"active"},{"profile_id":"prof-3","name":"Direct","has_proxy":false,"relay_active":false,"status":"direct"}]})";
  Require(h_json == expected_h_json,
          "FleetProxyHealthToJson escaping and -Inf clamping mismatch");

  // Also verify +Inf and NaN clamp to 0.00.
  health.active_relay_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::FleetProxyHealthToJson(health) == expected_h_json,
          "FleetProxyHealthToJson must clamp +Inf to 0.00");
  health.active_relay_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::FleetProxyHealthToJson(health) == expected_h_json,
          "FleetProxyHealthToJson must clamp NaN to 0.00");

  // End-to-end ProfileStore escaping with special characters in profile name.
  {
    ScopedTempDir temp_dir("e2e_profile_escape");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::ProxyRelayManager relays;
    const prismd::ProfileRecord rec = store.CreateProfile(
        "Quote\"Back\\Tab\tLine\nCtrl", "real-windows11-rtx4070-us", "chromium");
    Require(!rec.id.empty(), "creating profile with special name must succeed");

    const prismd::FleetProxyHealth e2e_health =
        prismd::BuildFleetProxyHealth(store, relays);
    AssertFleetProxyHealthInvariants(e2e_health);
    const std::string e2e_json = prismd::FleetProxyHealthToJson(e2e_health);
    Require(!HasRawControlChar(e2e_json),
            "e2e FleetProxyHealthToJson must not contain raw control chars");
    Require(e2e_json.find(R"(Quote\"Back\\)") != std::string::npos && e2e_json.find("Ctrl") != std::string::npos,
            "e2e FleetProxyHealthToJson must escape special chars in profile name");
  }

  // 2. AnchorCpuSummaryToJson: full escaping + NaN / +Inf / -Inf clamping.
  prismd::AnchorCpuSummary cpu{};
  cpu.total_anchors = 3;
  cpu.unique_core_counts = 3;
  cpu.unique_memory_gb = 2;

  prismd::AnchorCpuBucket cb1{};
  cb1.label = "c\",\"inj\":1\\k\b\f\n\r\t";
  cb1.label.push_back('\0');
  cb1.label.push_back('\x07');
  cb1.label.push_back('\x1b');
  cb1.count = 1;
  cb1.percentage = std::numeric_limits<double>::quiet_NaN();

  prismd::AnchorCpuBucket cb2{};
  cb2.label = "pos-inf";
  cb2.count = 1;
  cb2.percentage = std::numeric_limits<double>::infinity();

  prismd::AnchorCpuBucket cb3{};
  cb3.label = "neg-inf";
  cb3.count = 1;
  cb3.percentage = -std::numeric_limits<double>::infinity();

  prismd::AnchorCpuBucket mb1{};
  mb1.label = "mem\"\\x";
  mb1.label.push_back('\x02');
  mb1.label.push_back('\x1f');
  mb1.count = 2;
  mb1.percentage = 200.0 / 3.0;

  prismd::AnchorCpuBucket mb2{};
  mb2.label = "32 GB";
  mb2.count = 1;
  mb2.percentage = -std::numeric_limits<double>::infinity();

  cpu.by_cores = {cb1, cb2, cb3};
  cpu.by_memory_gb = {mb1, mb2};

  const std::string cpu_json = prismd::AnchorCpuSummaryToJson(cpu);
  Require(!HasRawControlChar(cpu_json),
          "AnchorCpuSummaryToJson must escape all control chars < 0x20");
  const std::string expected_cpu_json =
      R"({"total_anchors":3,"unique_core_counts":3,"unique_memory_gb":2,"by_cores":[{"label":"c\",\"inj\":1\\k\b\f\n\r\t\u0000\u0007\u001b","count":1,"percentage":0.00},{"label":"pos-inf","count":1,"percentage":0.00},{"label":"neg-inf","count":1,"percentage":0.00}],"by_memory_gb":[{"label":"mem\"\\x\u0002\u001f","count":2,"percentage":66.67},{"label":"32 GB","count":1,"percentage":0.00}]})";
  Require(cpu_json == expected_cpu_json,
          "AnchorCpuSummaryToJson escaping and non-finite clamping mismatch");
}

void TestBoundedRatiosAcrossFleetAndCpuSizes() {
  // 1. FleetProxyHealth: 0% -> monotonic ramp -> 100% -> ramp back down on a
  //    prime-sized fleet (7 profiles).
  {
    ScopedTempDir temp_dir("bounds_prime_fleet");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::ProxyRelayManager relays;

    std::vector<prismd::ProfileRecord> profiles;
    profiles.reserve(7);
    for (std::size_t i = 0; i < 7; ++i) {
      profiles.push_back(store.CreateProfile(
          "Fleet-" + std::to_string(i), "real-windows11-rtx4070-us", "chromium"));
    }

    // 0 / 7 -> 0.00%
    double prev_pct = -1.0;
    const prismd::FleetProxyHealth h0 =
        prismd::BuildFleetProxyHealth(store, relays);
    AssertFleetProxyHealthInvariants(h0);
    Require(std::fabs(h0.active_relay_coverage_pct - 0.0) < 1e-9,
            "0/7 active relays must yield 0.0% coverage");
    prev_pct = h0.active_relay_coverage_pct;

    // Start relays 1..7 and verify monotonic increase within [0, 100].
    for (std::size_t i = 0; i < profiles.size(); ++i) {
      prismd::ProxyRelayConfig cfg{};
      cfg.profile_id = profiles[i].id;
      cfg.upstream_scheme = (i % 2 == 0) ? "socks5" : "http";
      cfg.upstream_host = "127.0.0.1";
      cfg.upstream_port = static_cast<uint16_t>(1080 + i);
      Require(relays.StartRelay(cfg).has_value(),
              "starting relay during ramp-up must succeed");

      const prismd::FleetProxyHealth step =
          prismd::BuildFleetProxyHealth(store, relays);
      AssertFleetProxyHealthInvariants(step);
      Require(step.active_relay_coverage_pct > prev_pct,
              "active_relay_coverage_pct must strictly increase as relays start");
      prev_pct = step.active_relay_coverage_pct;

      if (i == 2) {
        // 3 / 7 = 42.857142... -> "42.86"
        const std::string j = prismd::FleetProxyHealthToJson(step);
        Require(j.find("\"active_relay_coverage_pct\":42.86") !=
                    std::string::npos,
                "3/7 active relays must format as 42.86");
      }
    }

    Require(std::fabs(prev_pct - 100.0) < 1e-9,
            "7/7 active relays must yield 100.0% coverage");

    // Stop 4 relays -> 3 / 7 remaining.
    for (std::size_t i = 0; i < 4; ++i) {
      Require(relays.StopRelay(profiles[i].id),
              "stopping relay during ramp-down must succeed");
    }
    const prismd::FleetProxyHealth h3 =
        prismd::BuildFleetProxyHealth(store, relays);
    AssertFleetProxyHealthInvariants(h3);
    Require(h3.profiles_with_active_relay == 3 && h3.direct_profiles == 4,
            "stopping 4 of 7 relays must leave 3 active and 4 direct");

    relays.StopAll();
  }

  // 2. Single-profile 100% coverage boundary.
  {
    ScopedTempDir temp_dir("bounds_single_profile");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    prismd::ProxyRelayManager relays;
    const prismd::ProfileRecord solo =
        store.CreateProfile("Solo", "real-macos15-m3pro-us", "gecko");
    prismd::ProxyRelayConfig cfg{};
    cfg.profile_id = solo.id;
    cfg.upstream_scheme = "http";
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = 8080;
    Require(relays.StartRelay(cfg).has_value(),
            "starting solo relay must succeed");

    const prismd::FleetProxyHealth solo_health =
        prismd::BuildFleetProxyHealth(store, relays);
    AssertFleetProxyHealthInvariants(solo_health);
    Require(std::fabs(solo_health.active_relay_coverage_pct - 100.0) < 1e-9,
            "solo active profile must yield 100.0% coverage");
    relays.StopAll();
  }

  // 3. AnchorCpuSummary: single anchor (100%) and prime denominator (13 anchors).
  {
    const std::vector<prismd::AnchorSummary> single = {
        {"solo-win", "windows", "NVIDIA RTX 4070", "America/New_York"},
    };
    const prismd::AnchorCpuSummary single_sum =
        prismd::BuildAnchorCpuSummary(single);
    AssertAnchorCpuSummaryInvariants(single_sum);
    Require(single_sum.by_cores.size() == 1 &&
                std::fabs(single_sum.by_cores[0].percentage - 100.0) < 1e-9 &&
                single_sum.by_memory_gb.size() == 1 &&
                std::fabs(single_sum.by_memory_gb[0].percentage - 100.0) < 1e-9,
            "single anchor must yield 100% in one core and one memory bucket");

    const std::vector<prismd::AnchorSummary> prime13 = {
        {"a1", "windows", "RTX 4080", "UTC"},
        {"a2", "windows", "RTX 4070", "UTC"},
        {"a3", "windows", "RTX 3060", "UTC"},
        {"a4", "windows", "Intel UHD", "UTC"},
        {"a5", "macos", "Apple M3 Ultra", "UTC"},
        {"a6", "macos", "Apple M3 Max", "UTC"},
        {"a7", "macos", "Apple M3 Pro", "UTC"},
        {"a8", "macos", "Apple M3", "UTC"},
        {"a9", "linux", "AMD RX 7900", "UTC"},
        {"a10", "linux", "Intel UHD", "UTC"},
        {"a11", "android", "Adreno", "UTC"},
        {"a12", "ios", "Apple GPU", "UTC"},
        {"a13", "chromeos", "Intel UHD", "UTC"},
    };
    const prismd::AnchorCpuSummary prime_sum =
        prismd::BuildAnchorCpuSummary(prime13);
    AssertAnchorCpuSummaryInvariants(prime_sum);
    Require(prime_sum.total_anchors == 13,
            "prime13 summary must report 13 anchors");
  }
}

void TestDeterminismAcrossRunsAndPermutations() {
  // 1. FleetProxyHealth determinism: repeated runs and reversed relay start
  //    order on the same store yield byte-for-byte identical JSON.
  {
    ScopedTempDir temp_dir("det_proxy_health");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const prismd::ProfileRecord p1 =
        store.CreateProfile("P1", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord p2 =
        store.CreateProfile("P2", "real-macos15-m3pro-us", "gecko");
    const prismd::ProfileRecord p3 =
        store.CreateProfile("P3", "real-linux-rtx4080-de", "chromium");
    const prismd::ProfileRecord p4 =
        store.CreateProfile("P4", "real-windows11-rtx4070-us", "chromium");
    (void)p4;  // intentionally direct

    prismd::ProxyRelayManager relays_fwd;
    prismd::ProxyRelayConfig c1{p1.id, "socks5", "127.0.0.1", 1080, "", ""};
    prismd::ProxyRelayConfig c2{p2.id, "http", "127.0.0.1", 8080, "", ""};
    prismd::ProxyRelayConfig c3{p3.id, "socks5", "127.0.0.1", 1081, "", ""};
    Require(relays_fwd.StartRelay(c1).has_value() &&
                relays_fwd.StartRelay(c2).has_value() &&
                relays_fwd.StartRelay(c3).has_value(),
            "starting forward relays must succeed");

    const std::string json_fwd1 = prismd::FleetProxyHealthToJson(
        prismd::BuildFleetProxyHealth(store, relays_fwd));
    const std::string json_fwd2 = prismd::FleetProxyHealthToJson(
        prismd::BuildFleetProxyHealth(store, relays_fwd));
    Require(json_fwd1 == json_fwd2,
            "repeated FleetProxyHealth builds must be byte-for-byte identical");
    relays_fwd.StopAll();

    prismd::ProxyRelayManager relays_rev;
    Require(relays_rev.StartRelay(c3).has_value() &&
                relays_rev.StartRelay(c2).has_value() &&
                relays_rev.StartRelay(c1).has_value(),
            "starting reversed relays must succeed");
    const std::string json_rev = prismd::FleetProxyHealthToJson(
        prismd::BuildFleetProxyHealth(store, relays_rev));
    Require(json_fwd1 == json_rev,
            "reversed relay start order must yield identical FleetProxyHealth JSON");
    relays_rev.StopAll();
  }

  // 2. AnchorCpuSummary determinism: repeated runs, reversed vector, and
  //    rotated vector (both synthetic with ties and real builtin catalog).
  {
    const std::vector<prismd::AnchorSummary> anchors = {
        {"w1", "windows", "RTX 4070", "America/New_York"},
        {"m1", "macos", "Apple M3 Pro", "America/Los_Angeles"},
        {"l1", "linux", "Intel UHD", "Europe/Berlin"},
        {"i1", "ios", "Apple GPU", "America/New_York"},
        {"a1", "android", "Adreno", "Asia/Tokyo"},
        {"c1", "chromeos", "Intel UHD", "UTC"},
        {"u1", "plan9", "Custom", "UTC"},
        {"w2", "windows", "Intel UHD", "America/Chicago"},
    };

    std::vector<prismd::AnchorSummary> reversed(anchors.rbegin(),
                                                anchors.rend());
    std::vector<prismd::AnchorSummary> rotated = anchors;
    std::rotate(rotated.begin(), rotated.begin() + 3, rotated.end());

    const std::string cpu_a1 =
        prismd::AnchorCpuSummaryToJson(prismd::BuildAnchorCpuSummary(anchors));
    const std::string cpu_a2 =
        prismd::AnchorCpuSummaryToJson(prismd::BuildAnchorCpuSummary(anchors));
    const std::string cpu_rev =
        prismd::AnchorCpuSummaryToJson(prismd::BuildAnchorCpuSummary(reversed));
    const std::string cpu_rot =
        prismd::AnchorCpuSummaryToJson(prismd::BuildAnchorCpuSummary(rotated));

    Require(cpu_a1 == cpu_a2,
            "repeated AnchorCpuSummary builds must be byte-for-byte identical");
    Require(cpu_a1 == cpu_rev,
            "reversed anchor order must yield identical AnchorCpuSummary JSON");
    Require(cpu_a1 == cpu_rot,
            "rotated anchor order must yield identical AnchorCpuSummary JSON");

    const std::vector<prismd::AnchorSummary> builtin =
        prismd::LoadBuiltinAnchors("../../tools/capture/samples");
    Require(!builtin.empty(), "builtin anchors must be non-empty");
    std::vector<prismd::AnchorSummary> builtin_rev(builtin.rbegin(),
                                                   builtin.rend());
    Require(prismd::AnchorCpuSummaryToJson(
                prismd::BuildAnchorCpuSummary(builtin)) ==
                prismd::AnchorCpuSummaryToJson(
                    prismd::BuildAnchorCpuSummary(builtin_rev)),
            "builtin catalog reversal must yield identical AnchorCpuSummary JSON");
  }
}

}  // namespace

int main() {
  TestEmptyStoresAndDeletedOnlyFleet();
  TestPopulatedProfilesAndRelaysLifecycle();
  TestPopulatedCpuSummaryBranchesAndBuiltinCatalog();
  TestJsonEscapingAndNonFiniteClamping();
  TestBoundedRatiosAcrossFleetAndCpuSizes();
  TestDeterminismAcrossRunsAndPermutations();

  std::cout << R"({"suite":"prismd_proxy_health_and_cpu_summary_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
