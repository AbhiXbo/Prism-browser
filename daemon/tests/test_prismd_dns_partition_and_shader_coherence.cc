// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile DNS Partition Auditor and
// Shader, Canvas & WebAudio Coherence Status Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "dns_partition_audit.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "shader_coherence_status.h"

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
           ("prismd_dns_shader_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestDnsPartitionAuditEmptyStore() {
  ScopedTempDir temp_dir("dns_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::DnsPartitionAudit audit =
      prismd::BuildDnsPartitionAudit(store, relays);

  Require(audit.per_profile_dns_cache_isolated,
          "empty store per_profile_dns_cache_isolated should be true");
  Require(audit.proxy_tunnel_dns_enforced,
          "empty store proxy_tunnel_dns_enforced should be true");
  Require(audit.host_os_dns_fallback_disabled,
          "empty store host_os_dns_fallback_disabled should be true");
  Require(audit.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(audit.proxy_tunneled_profiles == 0,
          "empty store proxy_tunneled_profiles should be 0");
  Require(audit.active_relays == 0,
          "empty store active_relays should be 0");
  Require(std::fabs(audit.dns_isolation_coverage_pct - 100.0) < 1e-9,
          "empty store dns_isolation_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"per_profile_dns_cache_isolated":true,"proxy_tunnel_dns_enforced":true,"host_os_dns_fallback_disabled":true,"total_profiles":0,"proxy_tunneled_profiles":0,"active_relays":0,"dns_isolation_coverage_pct":100.00})";
  Require(prismd::DnsPartitionAuditToJson(audit) == expected_json,
          "empty DnsPartitionAuditToJson should match canonical JSON");
}

void TestDnsPartitionAuditPopulatedAndProxyTunnels() {
  ScopedTempDir temp_dir("dns_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DnsAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DnsBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DnsGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  // Populated store with no active relays yet.
  const prismd::DnsPartitionAudit no_relays =
      prismd::BuildDnsPartitionAudit(store, relays);
  Require(no_relays.per_profile_dns_cache_isolated,
          "populated store per_profile_dns_cache_isolated should be true");
  Require(no_relays.proxy_tunnel_dns_enforced,
          "populated store proxy_tunnel_dns_enforced should be true");
  Require(no_relays.host_os_dns_fallback_disabled,
          "populated store host_os_dns_fallback_disabled should be true");
  Require(no_relays.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(no_relays.proxy_tunneled_profiles == 0,
          "populated store without relays proxy_tunneled_profiles should be 0");
  Require(no_relays.active_relays == 0,
          "populated store without relays active_relays should be 0");
  Require(std::fabs(no_relays.dns_isolation_coverage_pct - 100.0) < 1e-9,
          "populated store dns_isolation_coverage_pct should be 100.0");

  // Start loopback proxy relays for p1 (http), p2 (socks5), and an orphan id.
  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "http";
  cfg1.upstream_host = "proxy-alpha.example.com";
  cfg1.upstream_port = 8080;

  prismd::ProxyRelayConfig cfg2{};
  cfg2.profile_id = p2.id;
  cfg2.upstream_scheme = "socks5";
  cfg2.upstream_host = "proxy-beta.example.com";
  cfg2.upstream_port = 1080;

  prismd::ProxyRelayConfig cfg_orphan{};
  cfg_orphan.profile_id = "orphan-profile-id";
  cfg_orphan.upstream_scheme = "socks5";
  cfg_orphan.upstream_host = "proxy-orphan.example.com";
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

  const prismd::DnsPartitionAudit with_relays =
      prismd::BuildDnsPartitionAudit(store, relays);
  Require(with_relays.per_profile_dns_cache_isolated,
          "with relays per_profile_dns_cache_isolated should be true");
  Require(with_relays.proxy_tunnel_dns_enforced,
          "loopback relays proxy_tunnel_dns_enforced should be true");
  Require(with_relays.host_os_dns_fallback_disabled,
          "with relays host_os_dns_fallback_disabled should be true");
  Require(with_relays.total_profiles == 3,
          "with relays total_profiles should be 3");
  Require(with_relays.proxy_tunneled_profiles == 2,
          "only existing profiles with active relays should be counted as tunneled");
  Require(with_relays.active_relays == 3,
          "all 3 active relays should be counted");
  Require(std::fabs(with_relays.dns_isolation_coverage_pct - 100.0) < 1e-9,
          "with relays dns_isolation_coverage_pct should be 100.0");

  const std::string expected_relays_json =
      R"({"per_profile_dns_cache_isolated":true,"proxy_tunnel_dns_enforced":true,"host_os_dns_fallback_disabled":true,"total_profiles":3,"proxy_tunneled_profiles":2,"active_relays":3,"dns_isolation_coverage_pct":100.00})";
  Require(prismd::DnsPartitionAuditToJson(with_relays) == expected_relays_json,
          "populated DnsPartitionAuditToJson should match canonical JSON");

  // Stop p1's relay and delete p2; neither remaining profile (p1, p3) is tunneled.
  Require(relays.StopRelay(p1.id), "StopRelay should succeed for p1");
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");

  const prismd::DnsPartitionAudit after_changes =
      prismd::BuildDnsPartitionAudit(store, relays);
  Require(after_changes.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_changes.proxy_tunneled_profiles == 0,
          "deleted profile relay should not count toward proxy_tunneled_profiles");
  Require(after_changes.active_relays == 2,
          "two relays (p2 and orphan) should remain active");
  Require(std::fabs(after_changes.dns_isolation_coverage_pct - 100.0) < 1e-9,
          "after delete dns_isolation_coverage_pct should remain 100.0");

  relays.StopAll();
  const prismd::DnsPartitionAudit after_stop_all =
      prismd::BuildDnsPartitionAudit(store, relays);
  Require(after_stop_all.active_relays == 0,
          "StopAll should reduce active_relays to 0");
  Require(after_stop_all.proxy_tunneled_profiles == 0,
          "StopAll should leave proxy_tunneled_profiles at 0");
}

void TestDnsPartitionAuditToJsonCustomAndNonFinite() {
  prismd::DnsPartitionAudit custom{};
  custom.per_profile_dns_cache_isolated = false;
  custom.proxy_tunnel_dns_enforced = false;
  custom.host_os_dns_fallback_disabled = false;
  custom.total_profiles = 5;
  custom.proxy_tunneled_profiles = 3;
  custom.active_relays = 4;
  custom.dns_isolation_coverage_pct = 80.5;

  const std::string expected_custom =
      R"({"per_profile_dns_cache_isolated":false,"proxy_tunnel_dns_enforced":false,"host_os_dns_fallback_disabled":false,"total_profiles":5,"proxy_tunneled_profiles":3,"active_relays":4,"dns_isolation_coverage_pct":80.50})";
  Require(prismd::DnsPartitionAuditToJson(custom) == expected_custom,
          "custom DnsPartitionAuditToJson should serialize all fields accurately");

  const std::string expected_clamped =
      R"({"per_profile_dns_cache_isolated":false,"proxy_tunnel_dns_enforced":false,"host_os_dns_fallback_disabled":false,"total_profiles":5,"proxy_tunneled_profiles":3,"active_relays":4,"dns_isolation_coverage_pct":0.00})";

  custom.dns_isolation_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::DnsPartitionAuditToJson(custom) == expected_clamped,
          "DnsPartitionAuditToJson must clamp NaN coverage_pct to 0.00");

  custom.dns_isolation_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::DnsPartitionAuditToJson(custom) == expected_clamped,
          "DnsPartitionAuditToJson must clamp +inf coverage_pct to 0.00");

  custom.dns_isolation_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::DnsPartitionAuditToJson(custom) == expected_clamped,
          "DnsPartitionAuditToJson must clamp -inf coverage_pct to 0.00");
}

void TestShaderCoherenceStatusEmpty() {
  ScopedTempDir temp_dir("shader_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  const std::vector<prismd::AnchorSummary> empty_anchors;

  const prismd::ShaderCoherenceStatus status =
      prismd::BuildShaderCoherenceStatus(store, empty_anchors);

  Require(status.webgl2_precision_anchored,
          "empty status webgl2_precision_anchored should be true");
  Require(status.canvas_warmup_deterministic,
          "empty status canvas_warmup_deterministic should be true");
  Require(status.webaudio_fft_floor_enforced,
          "empty status webaudio_fft_floor_enforced should be true");
  Require(status.total_anchors == 0,
          "empty status total_anchors should be 0");
  Require(status.d3d11_anchors == 0,
          "empty status d3d11_anchors should be 0");
  Require(status.metal_anchors == 0,
          "empty status metal_anchors should be 0");
  Require(status.vulkan_anchors == 0,
          "empty status vulkan_anchors should be 0");
  Require(status.opengl_anchors == 0,
          "empty status opengl_anchors should be 0");
  Require(status.total_profiles == 0,
          "empty status total_profiles should be 0");

  const std::string expected_json =
      R"({"webgl2_precision_anchored":true,"canvas_warmup_deterministic":true,"webaudio_fft_floor_enforced":true,"total_anchors":0,"d3d11_anchors":0,"metal_anchors":0,"vulkan_anchors":0,"opengl_anchors":0,"total_profiles":0})";
  Require(prismd::ShaderCoherenceStatusToJson(status) == expected_json,
          "empty ShaderCoherenceStatusToJson should match canonical JSON");
}

void TestShaderCoherenceStatusPopulatedAcrossBackends() {
  ScopedTempDir temp_dir("shader_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "ShaderWin", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "ShaderMac", "real-macos15-m3pro-us", "gecko");
  Require(!p1.id.empty() && !p2.id.empty(),
          "created profile ids should be non-empty");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"win-rtx4070", "windows",
       "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0)",
       "America/New_York"},
      {"win-rx7800", "windows",
       "ANGLE (AMD, Radeon RX 7800 XT D3D11)",
       "America/Chicago"},
      {"mac-m3pro", "macos",
       "ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)",
       "America/Los_Angeles"},
      {"linux-vulkan", "linux",
       "ANGLE (NVIDIA, Vulkan 1.3.277 (NVIDIA GeForce RTX 4060))",
       "Europe/Berlin"},
      {"linux-opengl", "linux",
       "ANGLE (Mesa, Intel Iris Xe OpenGL 4.6)",
       "Europe/London"},
      {"android-gles", "android",
       "ANGLE (Qualcomm, Adreno 750 GLES 3.2)",
       "Asia/Tokyo"},
      {"empty-gpu", "linux", "", "UTC"},
      {"false-gles-substr", "linux", "Custom AnglesRenderer 1.0", "UTC"},
      {"unknown-gpu", "linux", "Software Rasterizer", "UTC"},
  };

  const prismd::ShaderCoherenceStatus status =
      prismd::BuildShaderCoherenceStatus(store, anchors);

  Require(status.webgl2_precision_anchored,
          "populated status webgl2_precision_anchored should be true");
  Require(status.canvas_warmup_deterministic,
          "populated status canvas_warmup_deterministic should be true");
  Require(status.webaudio_fft_floor_enforced,
          "populated status webaudio_fft_floor_enforced should be true");
  Require(status.total_anchors == 9,
          "populated status total_anchors should be 9");
  Require(status.d3d11_anchors == 2,
          "populated status d3d11_anchors should be 2 (Direct3D11 + D3D11)");
  Require(status.metal_anchors == 1,
          "populated status metal_anchors should be 1");
  Require(status.vulkan_anchors == 1,
          "populated status vulkan_anchors should be 1");
  Require(status.opengl_anchors == 2,
          "populated status opengl_anchors should be 2 (OpenGL + GLES word)");
  Require(status.total_profiles == 2,
          "populated status total_profiles should be 2");

  const std::string expected_json =
      R"({"webgl2_precision_anchored":true,"canvas_warmup_deterministic":true,"webaudio_fft_floor_enforced":true,"total_anchors":9,"d3d11_anchors":2,"metal_anchors":1,"vulkan_anchors":1,"opengl_anchors":2,"total_profiles":2})";
  Require(prismd::ShaderCoherenceStatusToJson(status) == expected_json,
          "populated ShaderCoherenceStatusToJson should match canonical JSON");

  // Delete one profile and verify total_profiles reflects active profiles.
  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::ShaderCoherenceStatus after_delete =
      prismd::BuildShaderCoherenceStatus(store, anchors);
  Require(after_delete.total_profiles == 1,
          "after delete total_profiles should be 1");
  Require(after_delete.total_anchors == 9,
          "after delete total_anchors should remain 9");
}

void TestShaderCoherenceStatusToJsonCustomFlags() {
  prismd::ShaderCoherenceStatus mixed{};
  mixed.webgl2_precision_anchored = false;
  mixed.canvas_warmup_deterministic = true;
  mixed.webaudio_fft_floor_enforced = false;
  mixed.total_anchors = 12;
  mixed.d3d11_anchors = 4;
  mixed.metal_anchors = 3;
  mixed.vulkan_anchors = 2;
  mixed.opengl_anchors = 3;
  mixed.total_profiles = 7;

  const std::string expected_mixed =
      R"({"webgl2_precision_anchored":false,"canvas_warmup_deterministic":true,"webaudio_fft_floor_enforced":false,"total_anchors":12,"d3d11_anchors":4,"metal_anchors":3,"vulkan_anchors":2,"opengl_anchors":3,"total_profiles":7})";
  Require(prismd::ShaderCoherenceStatusToJson(mixed) == expected_mixed,
          "mixed ShaderCoherenceStatusToJson should serialize all keys accurately");

  prismd::ShaderCoherenceStatus all_false{};
  all_false.webgl2_precision_anchored = false;
  all_false.canvas_warmup_deterministic = false;
  all_false.webaudio_fft_floor_enforced = false;
  all_false.total_anchors = 1;
  all_false.d3d11_anchors = 0;
  all_false.metal_anchors = 1;
  all_false.vulkan_anchors = 0;
  all_false.opengl_anchors = 0;
  all_false.total_profiles = 0;

  const std::string expected_all_false =
      R"({"webgl2_precision_anchored":false,"canvas_warmup_deterministic":false,"webaudio_fft_floor_enforced":false,"total_anchors":1,"d3d11_anchors":0,"metal_anchors":1,"vulkan_anchors":0,"opengl_anchors":0,"total_profiles":0})";
  Require(prismd::ShaderCoherenceStatusToJson(all_false) == expected_all_false,
          "all-false ShaderCoherenceStatusToJson should serialize false flags");
}

}  // namespace

int main() {
  TestDnsPartitionAuditEmptyStore();
  TestDnsPartitionAuditPopulatedAndProxyTunnels();
  TestDnsPartitionAuditToJsonCustomAndNonFinite();

  TestShaderCoherenceStatusEmpty();
  TestShaderCoherenceStatusPopulatedAcrossBackends();
  TestShaderCoherenceStatusToJsonCustomFlags();

  std::cout << R"({"suite":"prismd_dns_partition_and_shader_coherence","status":"PASS"})"
            << "\n";
  return 0;
}
