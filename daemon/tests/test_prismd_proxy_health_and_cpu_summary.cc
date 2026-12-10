// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Proxy Health Evaluator
// and Hardware Anchor CPU Core Count & Memory Summary Aggregator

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
           ("prismd_ph_cs_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetProxyHealthEmptyStore() {
  ScopedTempDir temp_dir("proxy_health_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::FleetProxyHealth health =
      prismd::BuildFleetProxyHealth(store, relays);

  Require(health.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(health.profiles_with_proxy == 0,
          "empty store profiles_with_proxy should be 0");
  Require(health.profiles_with_active_relay == 0,
          "empty store profiles_with_active_relay should be 0");
  Require(health.profiles_with_inactive_relay == 0,
          "empty store profiles_with_inactive_relay should be 0");
  Require(health.direct_profiles == 0,
          "empty store direct_profiles should be 0");
  Require(std::fabs(health.active_relay_coverage_pct - 0.0) < 1e-9,
          "empty store active_relay_coverage_pct should be 0.0");
  Require(health.profiles.empty(),
          "empty store profiles list should be empty");

  const std::string expected_json =
      R"({"total_profiles":0,"profiles_with_proxy":0,"profiles_with_active_relay":0,"profiles_with_inactive_relay":0,"direct_profiles":0,"active_relay_coverage_pct":0.00,"profiles":[]})";
  Require(prismd::FleetProxyHealthToJson(health) == expected_json,
          "empty FleetProxyHealthToJson should match canonical JSON");
}

void TestFleetProxyHealthDirectProfile() {
  ScopedTempDir temp_dir("proxy_health_direct");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord direct = store.CreateProfile(
      "DirectProfile", "real-windows11-rtx4070-us", "chromium");
  Require(!direct.id.empty(), "created direct profile id should be non-empty");

  const prismd::FleetProxyHealth health =
      prismd::BuildFleetProxyHealth(store, relays);

  Require(health.total_profiles == 1,
          "direct-only total_profiles should be 1");
  Require(health.profiles_with_proxy == 0,
          "direct-only profiles_with_proxy should be 0");
  Require(health.profiles_with_active_relay == 0,
          "direct-only profiles_with_active_relay should be 0");
  Require(health.profiles_with_inactive_relay == 0,
          "direct-only profiles_with_inactive_relay should be 0");
  Require(health.direct_profiles == 1,
          "direct-only direct_profiles should be 1");
  Require(std::fabs(health.active_relay_coverage_pct - 0.0) < 1e-9,
          "direct-only active_relay_coverage_pct should be 0.0");
  Require(health.profiles.size() == 1,
          "direct-only profiles vector should have 1 entry");

  const prismd::ProfileProxyHealthEntry& entry = health.profiles[0];
  Require(entry.profile_id == direct.id,
          "direct entry profile_id should match created profile");
  Require(entry.name == "DirectProfile",
          "direct entry name should match created profile");
  Require(!entry.has_proxy, "direct entry has_proxy should be false");
  Require(!entry.relay_active, "direct entry relay_active should be false");
  Require(entry.status == "direct", "direct entry status should be \"direct\"");

  const std::string expected_json =
      "{\"total_profiles\":1,\"profiles_with_proxy\":0,"
      "\"profiles_with_active_relay\":0,\"profiles_with_inactive_relay\":0,"
      "\"direct_profiles\":1,\"active_relay_coverage_pct\":0.00,"
      "\"profiles\":[{\"profile_id\":\"" +
      direct.id +
      "\",\"name\":\"DirectProfile\",\"has_proxy\":false,"
      "\"relay_active\":false,\"status\":\"direct\"}]}";
  Require(prismd::FleetProxyHealthToJson(health) == expected_json,
          "direct-only FleetProxyHealthToJson should match canonical JSON");
}

void TestFleetProxyHealthActiveDirectStoppedAndDeleted() {
  ScopedTempDir temp_dir("proxy_health_mixed");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p_active_socks = store.CreateProfile(
      "ActiveSocks", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_active_http = store.CreateProfile(
      "ActiveHttp", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p_stopped = store.CreateProfile(
      "StoppedProxy", "real-linux-rtx4080-de", "chromium");
  const prismd::ProfileRecord p_direct = store.CreateProfile(
      "PlainDirect", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p_deleted = store.CreateProfile(
      "DeletedProfile", "real-windows11-rtx4070-us", "chromium");

  Require(!p_active_socks.id.empty() && !p_active_http.id.empty() &&
              !p_stopped.id.empty() && !p_direct.id.empty() &&
              !p_deleted.id.empty(),
          "all created profiles should have non-empty ids");

  prismd::ProxyRelayConfig socks_cfg{};
  socks_cfg.profile_id = p_active_socks.id;
  socks_cfg.upstream_scheme = "socks5";
  socks_cfg.upstream_host = "127.0.0.1";
  socks_cfg.upstream_port = 1080;
  Require(relays.StartRelay(socks_cfg).has_value(),
          "starting socks5 relay should succeed");

  prismd::ProxyRelayConfig http_cfg{};
  http_cfg.profile_id = p_active_http.id;
  http_cfg.upstream_scheme = "http";
  http_cfg.upstream_host = "127.0.0.1";
  http_cfg.upstream_port = 8080;
  Require(relays.StartRelay(http_cfg).has_value(),
          "starting http relay should succeed");

  // Start and then stop a relay on p_stopped so it has no active relay.
  prismd::ProxyRelayConfig stopped_cfg{};
  stopped_cfg.profile_id = p_stopped.id;
  stopped_cfg.upstream_scheme = "http";
  stopped_cfg.upstream_host = "127.0.0.1";
  stopped_cfg.upstream_port = 8081;
  Require(relays.StartRelay(stopped_cfg).has_value(),
          "starting temporary relay on p_stopped should succeed");
  Require(relays.StopRelay(p_stopped.id),
          "stopping relay on p_stopped should succeed");

  // Start a relay for a profile that is then deleted; deleted profiles must be
  // excluded from FleetProxyHealth totals and entries.
  prismd::ProxyRelayConfig deleted_cfg{};
  deleted_cfg.profile_id = p_deleted.id;
  deleted_cfg.upstream_scheme = "socks5";
  deleted_cfg.upstream_host = "127.0.0.1";
  deleted_cfg.upstream_port = 1082;
  Require(relays.StartRelay(deleted_cfg).has_value(),
          "starting relay on p_deleted should succeed");
  Require(store.DeleteProfile(p_deleted.id),
          "deleting p_deleted should succeed");

  const prismd::FleetProxyHealth health =
      prismd::BuildFleetProxyHealth(store, relays);

  Require(health.total_profiles == 4,
          "mixed total_profiles should be 4 (excluding deleted profile)");
  Require(health.profiles_with_proxy == 2,
          "mixed profiles_with_proxy should be 2");
  Require(health.profiles_with_active_relay == 2,
          "mixed profiles_with_active_relay should be 2");
  Require(health.profiles_with_inactive_relay == 0,
          "mixed profiles_with_inactive_relay should be 0");
  Require(health.direct_profiles == 2,
          "mixed direct_profiles should be 2 (stopped + direct)");
  Require(health.profiles_with_proxy + health.direct_profiles ==
              health.total_profiles,
          "profiles_with_proxy + direct_profiles must equal total_profiles");
  Require(health.profiles_with_active_relay +
                  health.profiles_with_inactive_relay ==
              health.profiles_with_proxy,
          "active + inactive relays must equal profiles_with_proxy");
  Require(std::fabs(health.active_relay_coverage_pct - 50.0) < 1e-9,
          "mixed active_relay_coverage_pct should be 50.0 (2 / 4)");

  Require(health.profiles.size() == 4,
          "mixed profiles vector should contain 4 entries");
  for (std::size_t i = 1; i < health.profiles.size(); ++i) {
    Require(health.profiles[i - 1].profile_id <= health.profiles[i].profile_id,
            "health.profiles must be sorted by profile_id ascending");
  }

  std::size_t active_seen = 0;
  std::size_t direct_seen = 0;
  for (const auto& entry : health.profiles) {
    Require(entry.profile_id != p_deleted.id,
            "deleted profile must not appear in health.profiles");
    if (entry.profile_id == p_active_socks.id ||
        entry.profile_id == p_active_http.id) {
      Require(entry.has_proxy && entry.relay_active && entry.status == "active",
              "active relay profile must report has_proxy=true, relay_active=true, status=\"active\"");
      ++active_seen;
    } else {
      Require(!entry.has_proxy && !entry.relay_active &&
                  entry.status == "direct",
              "non-relayed profile must report has_proxy=false, relay_active=false, status=\"direct\"");
      ++direct_seen;
    }
  }
  Require(active_seen == 2 && direct_seen == 2,
          "mixed fleet should have 2 active and 2 direct entries");

  const std::string json = prismd::FleetProxyHealthToJson(health);
  Require(json.find("\"total_profiles\":4") != std::string::npos,
          "mixed JSON should include total_profiles:4");
  Require(json.find("\"profiles_with_proxy\":2") != std::string::npos,
          "mixed JSON should include profiles_with_proxy:2");
  Require(json.find("\"profiles_with_active_relay\":2") != std::string::npos,
          "mixed JSON should include profiles_with_active_relay:2");
  Require(json.find("\"profiles_with_inactive_relay\":0") != std::string::npos,
          "mixed JSON should include profiles_with_inactive_relay:0");
  Require(json.find("\"direct_profiles\":2") != std::string::npos,
          "mixed JSON should include direct_profiles:2");
  Require(json.find("\"active_relay_coverage_pct\":50.00") != std::string::npos,
          "mixed JSON should include active_relay_coverage_pct:50.00");
  Require(json.find("\"status\":\"active\"") != std::string::npos,
          "mixed JSON should include status active");
  Require(json.find("\"status\":\"direct\"") != std::string::npos,
          "mixed JSON should include status direct");

  relays.StopAll();
}

void TestFleetProxyHealthInactiveStatusAndJsonSerialization() {
  // Verify FleetProxyHealthToJson with an inactive proxied profile
  // (has_proxy=true, relay_active=false, status="inactive") alongside active
  // and direct profiles, plus JSON escaping and non-finite double clamping.
  prismd::FleetProxyHealth health{};
  health.total_profiles = 3;
  health.profiles_with_proxy = 2;
  health.profiles_with_active_relay = 1;
  health.profiles_with_inactive_relay = 1;
  health.direct_profiles = 1;
  health.active_relay_coverage_pct = 100.0 / 3.0;

  health.profiles = {
      {"prof-01", "ActiveOne", true, true, "active"},
      {"prof-02", "InactiveProxied", true, false, "inactive"},
      {"prof-03", "DirectOne", false, false, "direct"},
  };

  Require(health.profiles[1].has_proxy && !health.profiles[1].relay_active &&
              health.profiles[1].status == "inactive",
          "inactive proxied entry must have has_proxy=true, relay_active=false, status=\"inactive\"");

  const std::string expected_json =
      R"({"total_profiles":3,"profiles_with_proxy":2,"profiles_with_active_relay":1,"profiles_with_inactive_relay":1,"direct_profiles":1,"active_relay_coverage_pct":33.33,"profiles":[{"profile_id":"prof-01","name":"ActiveOne","has_proxy":true,"relay_active":true,"status":"active"},{"profile_id":"prof-02","name":"InactiveProxied","has_proxy":true,"relay_active":false,"status":"inactive"},{"profile_id":"prof-03","name":"DirectOne","has_proxy":false,"relay_active":false,"status":"direct"}]})";
  Require(prismd::FleetProxyHealthToJson(health) == expected_json,
          "inactive/mixed FleetProxyHealthToJson should match canonical JSON");

  // Escaping and non-finite double clamping.
  prismd::FleetProxyHealth edge{};
  edge.total_profiles = 1;
  edge.profiles_with_proxy = 1;
  edge.profiles_with_active_relay = 0;
  edge.profiles_with_inactive_relay = 1;
  edge.direct_profiles = 0;
  edge.active_relay_coverage_pct = std::numeric_limits<double>::quiet_NaN();

  prismd::ProfileProxyHealthEntry escaped{};
  escaped.profile_id = "id\"\\1";
  escaped.name = "n\b\f\n\r\t";
  escaped.name.push_back('\x07');
  escaped.has_proxy = true;
  escaped.relay_active = false;
  escaped.status = "inactive";
  edge.profiles.push_back(escaped);

  const std::string expected_edge_json =
      R"({"total_profiles":1,"profiles_with_proxy":1,"profiles_with_active_relay":0,"profiles_with_inactive_relay":1,"direct_profiles":0,"active_relay_coverage_pct":0.00,"profiles":[{"profile_id":"id\"\\1","name":"n\b\f\n\r\t\u0007","has_proxy":true,"relay_active":false,"status":"inactive"}]})";
  Require(prismd::FleetProxyHealthToJson(edge) == expected_edge_json,
          "FleetProxyHealthToJson must escape special chars and clamp NaN to 0.00");
}

void TestAnchorCpuSummaryEmptyAnchors() {
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::AnchorCpuSummary summary =
      prismd::BuildAnchorCpuSummary(empty_anchors);

  Require(summary.total_anchors == 0,
          "empty anchors total_anchors should be 0");
  Require(summary.unique_core_counts == 0,
          "empty anchors unique_core_counts should be 0");
  Require(summary.unique_memory_gb == 0,
          "empty anchors unique_memory_gb should be 0");
  Require(summary.by_cores.empty(),
          "empty anchors by_cores should be empty");
  Require(summary.by_memory_gb.empty(),
          "empty anchors by_memory_gb should be empty");

  const std::string expected_json =
      R"({"total_anchors":0,"unique_core_counts":0,"unique_memory_gb":0,"by_cores":[],"by_memory_gb":[]})";
  Require(prismd::AnchorCpuSummaryToJson(summary) == expected_json,
          "empty AnchorCpuSummaryToJson should match canonical JSON");
}

void TestAnchorCpuSummaryRealBuiltinAnchors() {
  const std::vector<prismd::AnchorSummary> real_anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!real_anchors.empty(),
          "LoadBuiltinAnchors(\"../../tools/capture/samples\") should return non-empty anchors");

  const prismd::AnchorCpuSummary summary =
      prismd::BuildAnchorCpuSummary(real_anchors);

  Require(summary.total_anchors == real_anchors.size(),
          "real anchors total_anchors must equal loaded anchor count");
  Require(summary.unique_core_counts > 0,
          "real anchors unique_core_counts must be > 0");
  Require(summary.unique_memory_gb > 0,
          "real anchors unique_memory_gb must be > 0");
  Require(summary.by_cores.size() == summary.unique_core_counts,
          "by_cores size must equal unique_core_counts");
  Require(summary.by_memory_gb.size() == summary.unique_memory_gb,
          "by_memory_gb size must equal unique_memory_gb");

  std::size_t core_count_sum = 0;
  double core_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_cores.size(); ++i) {
    const auto& bucket = summary.by_cores[i];
    Require(!bucket.label.empty(), "by_cores bucket label must be non-empty");
    Require(bucket.count > 0, "by_cores bucket count must be > 0");
    core_count_sum += bucket.count;
    core_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_cores[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.label < bucket.label),
              "by_cores must be sorted by count desc then label asc");
    }
  }
  Require(core_count_sum == summary.total_anchors,
          "sum of by_cores bucket counts must equal total_anchors");
  Require(std::fabs(core_pct_sum - 100.0) < 1e-6,
          "sum of by_cores bucket percentages must equal 100.0");

  std::size_t mem_count_sum = 0;
  double mem_pct_sum = 0.0;
  for (std::size_t i = 0; i < summary.by_memory_gb.size(); ++i) {
    const auto& bucket = summary.by_memory_gb[i];
    Require(!bucket.label.empty(),
            "by_memory_gb bucket label must be non-empty");
    Require(bucket.count > 0, "by_memory_gb bucket count must be > 0");
    mem_count_sum += bucket.count;
    mem_pct_sum += bucket.percentage;
    if (i > 0) {
      const auto& prev = summary.by_memory_gb[i - 1];
      Require(prev.count > bucket.count ||
                  (prev.count == bucket.count && prev.label < bucket.label),
              "by_memory_gb must be sorted by count desc then label asc");
    }
  }
  Require(mem_count_sum == summary.total_anchors,
          "sum of by_memory_gb bucket counts must equal total_anchors");
  Require(std::fabs(mem_pct_sum - 100.0) < 1e-6,
          "sum of by_memory_gb bucket percentages must equal 100.0");

  const std::string json = prismd::AnchorCpuSummaryToJson(summary);
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "real AnchorCpuSummaryToJson must return a JSON object");
  Require(json.find("\"total_anchors\":" +
                    std::to_string(summary.total_anchors)) != std::string::npos,
          "real JSON must contain total_anchors");
  Require(json.find("\"unique_core_counts\":" +
                    std::to_string(summary.unique_core_counts)) !=
              std::string::npos,
          "real JSON must contain unique_core_counts");
  Require(json.find("\"unique_memory_gb\":" +
                    std::to_string(summary.unique_memory_gb)) !=
              std::string::npos,
          "real JSON must contain unique_memory_gb");
  Require(json.find("\"by_cores\":[") != std::string::npos,
          "real JSON must contain by_cores array");
  Require(json.find("\"by_memory_gb\":[") != std::string::npos,
          "real JSON must contain by_memory_gb array");
  Require(json.find("\"label\":\"" + summary.by_cores[0].label + "\"") !=
              std::string::npos,
          "real JSON must contain top by_cores label");
  Require(json.find("\"label\":\"" + summary.by_memory_gb[0].label + "\"") !=
              std::string::npos,
          "real JSON must contain top by_memory_gb label");
}

void TestAnchorCpuSummaryControlledBucketsAndJson() {
  // 5 anchors exercising distinct OS/tier derivation branches and tie-breaking:
  //   1. windows rtx40     -> 16 cores, 32 GB
  //   2. macos pro         -> 12 cores, 16 GB
  //   3. linux desktop     -> 8 cores,  16 GB
  //   4. ios iphone        -> 6 cores,  6 GB
  //   5. unknown os        -> unknown,  unknown
  const std::vector<prismd::AnchorSummary> anchors = {
      {"win-rtx4070-us", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"mac-m3-pro-us", "macos", "Apple M3 Pro", "America/Los_Angeles"},
      {"linux-desktop-de", "linux", "Intel UHD Graphics", "Europe/Berlin"},
      {"ios-iphone15-us", "ios", "Apple GPU", "America/New_York"},
      {"mystery-device", "plan9", "Custom GPU", "UTC"},
  };

  const prismd::AnchorCpuSummary summary =
      prismd::BuildAnchorCpuSummary(anchors);

  Require(summary.total_anchors == 5,
          "controlled total_anchors should be 5");
  Require(summary.unique_core_counts == 5,
          "controlled unique_core_counts should be 5");
  Require(summary.unique_memory_gb == 4,
          "controlled unique_memory_gb should be 4");

  // All 5 core buckets have count 1 -> sorted alphabetically by label.
  Require(summary.by_cores.size() == 5, "controlled by_cores size should be 5");
  Require(summary.by_cores[0].label == "12 cores" &&
              summary.by_cores[0].count == 1 &&
              std::fabs(summary.by_cores[0].percentage - 20.0) < 1e-9,
          "controlled by_cores[0] should be 12 cores (1, 20%)");
  Require(summary.by_cores[1].label == "16 cores" &&
              summary.by_cores[1].count == 1,
          "controlled by_cores[1] should be 16 cores");
  Require(summary.by_cores[2].label == "6 cores" &&
              summary.by_cores[2].count == 1,
          "controlled by_cores[2] should be 6 cores");
  Require(summary.by_cores[3].label == "8 cores" &&
              summary.by_cores[3].count == 1,
          "controlled by_cores[3] should be 8 cores");
  Require(summary.by_cores[4].label == "unknown" &&
              summary.by_cores[4].count == 1,
          "controlled by_cores[4] should be unknown");

  // Memory buckets: 16 GB (2, 40%), then 32 GB, 6 GB, unknown (1 each, 20%).
  Require(summary.by_memory_gb.size() == 4,
          "controlled by_memory_gb size should be 4");
  Require(summary.by_memory_gb[0].label == "16 GB" &&
              summary.by_memory_gb[0].count == 2 &&
              std::fabs(summary.by_memory_gb[0].percentage - 40.0) < 1e-9,
          "controlled by_memory_gb[0] should be 16 GB (2, 40%)");
  Require(summary.by_memory_gb[1].label == "32 GB" &&
              summary.by_memory_gb[1].count == 1,
          "controlled by_memory_gb[1] should be 32 GB");
  Require(summary.by_memory_gb[2].label == "6 GB" &&
              summary.by_memory_gb[2].count == 1,
          "controlled by_memory_gb[2] should be 6 GB");
  Require(summary.by_memory_gb[3].label == "unknown" &&
              summary.by_memory_gb[3].count == 1,
          "controlled by_memory_gb[3] should be unknown");

  const std::string expected_json =
      R"({"total_anchors":5,"unique_core_counts":5,"unique_memory_gb":4,"by_cores":[{"label":"12 cores","count":1,"percentage":20.00},{"label":"16 cores","count":1,"percentage":20.00},{"label":"6 cores","count":1,"percentage":20.00},{"label":"8 cores","count":1,"percentage":20.00},{"label":"unknown","count":1,"percentage":20.00}],"by_memory_gb":[{"label":"16 GB","count":2,"percentage":40.00},{"label":"32 GB","count":1,"percentage":20.00},{"label":"6 GB","count":1,"percentage":20.00},{"label":"unknown","count":1,"percentage":20.00}]})";
  Require(prismd::AnchorCpuSummaryToJson(summary) == expected_json,
          "controlled AnchorCpuSummaryToJson should match canonical JSON");
}

void TestAnchorCpuSummaryToJsonEscapingAndNonFinite() {
  prismd::AnchorCpuSummary custom{};
  custom.total_anchors = 1;
  custom.unique_core_counts = 1;
  custom.unique_memory_gb = 1;

  prismd::AnchorCpuBucket core_bucket{};
  core_bucket.label = "c\"\\\b\f\n\r\t";
  core_bucket.label.push_back('\x07');
  core_bucket.count = 1;
  core_bucket.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.by_cores.push_back(core_bucket);

  prismd::AnchorCpuBucket mem_bucket{};
  mem_bucket.label = "16\"GB\\x";
  mem_bucket.count = 1;
  mem_bucket.percentage = std::numeric_limits<double>::infinity();
  custom.by_memory_gb.push_back(mem_bucket);

  const std::string expected_json =
      R"({"total_anchors":1,"unique_core_counts":1,"unique_memory_gb":1,"by_cores":[{"label":"c\"\\\b\f\n\r\t\u0007","count":1,"percentage":0.00}],"by_memory_gb":[{"label":"16\"GB\\x","count":1,"percentage":0.00}]})";
  Require(prismd::AnchorCpuSummaryToJson(custom) == expected_json,
          "AnchorCpuSummaryToJson must escape special chars and clamp non-finite doubles to 0.00");
}

}  // namespace

int main() {
  TestFleetProxyHealthEmptyStore();
  TestFleetProxyHealthDirectProfile();
  TestFleetProxyHealthActiveDirectStoppedAndDeleted();
  TestFleetProxyHealthInactiveStatusAndJsonSerialization();

  TestAnchorCpuSummaryEmptyAnchors();
  TestAnchorCpuSummaryRealBuiltinAnchors();
  TestAnchorCpuSummaryControlledBucketsAndJson();
  TestAnchorCpuSummaryToJsonEscapingAndNonFinite();

  std::cout << R"({"suite":"prismd_proxy_health_and_cpu_summary","status":"PASS"})"
            << "\n";
  return 0;
}
