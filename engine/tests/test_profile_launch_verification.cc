// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
//
// Milestone M2 — End-to-End Native C++20 Engine Launch & Zero-Leak Verification:
//   --prism-profile=<path> -> PrismProfileLoader -> 35-module C++20 overlay
//   (64-symbol C-ABI) + WebRTC SDP/ICE leak scrubbing + SOCKS5 remote DNS
//   policy + cross-profile isolation + malformed profile error paths.

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "prism_cabi.h"
#include "prism/profile_loader/prism_profile_loader.h"
#include "prism/webrtc/prism_webrtc_sdp.h"

namespace {

int g_failures = 0;

void Check(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "[FAIL] line " << line << ": " << expr << "\n";
    ++g_failures;
  }
}

#define CHECK(expr) Check((expr), #expr, __LINE__)

struct ProfileFixture {
  const char* id;
  const char* os_family;
  const char* platform;
  const char* ua;
  const char* webgl_vendor;
  const char* webgl_renderer;
  const char* timezone;
  const char* locale;
  uint32_t width;
  uint32_t height;
  double dpr;
  uint64_t seed;
};

std::string MakeProfileJson(const ProfileFixture& f) {
  return std::string("{\n") +
         "  \"profile_id\": \"" + f.id + "\",\n" +
         "  \"anchor_id\": \"anchor_" + f.os_family + "_01\",\n" +
         "  \"os_family\": \"" + f.os_family + "\",\n" +
         "  \"platform\": \"" + f.platform + "\",\n" +
         "  \"user_agent\": \"" + f.ua + "\",\n" +
         "  \"webgl_vendor\": \"" + f.webgl_vendor + "\",\n" +
         "  \"webgl_renderer\": \"" + f.webgl_renderer + "\",\n" +
         "  \"cpu_cores\": 8,\n" +
         "  \"device_memory_gb\": 8,\n" +
         "  \"screen_width\": " + std::to_string(f.width) + ",\n" +
         "  \"screen_height\": " + std::to_string(f.height) + ",\n" +
         "  \"dpr\": " + std::to_string(f.dpr) + ",\n" +
         "  \"timezone\": \"" + f.timezone + "\",\n" +
         "  \"locale\": \"" + f.locale + "\",\n" +
         "  \"webrtc_policy\": \"disable_non_proxied_udp\",\n" +
         "  \"canvas_seed\": " + std::to_string(f.seed) + ",\n" +
         "  \"audio_seed\": " + std::to_string(f.seed + 101ULL) + ",\n" +
         "  \"rects_seed\": " + std::to_string(f.seed + 202ULL) + ",\n" +
         "  \"socks5_auth\": {\n" +
         "    \"enabled\": true,\n" +
         "    \"host\": \"127.0.0.1\",\n" +
         "    \"port\": 10805,\n" +
         "    \"username\": \"prism_user\",\n" +
         "    \"password\": \"prism_ephemeral_token\",\n" +
         "    \"remote_dns\": true\n" +
         "  }\n" +
         "}\n";
}

void TestCliSwitchAndProfileLifecycle() {
  using prism::PrismProfileLoader;

  const std::filesystem::path tmp_dir =
      std::filesystem::temp_directory_path() / "prism_m2_launch_verify";
  std::filesystem::create_directories(tmp_dir);

  const std::vector<ProfileFixture> fixtures = {
      {"prof-linux-01", "linux", "Linux x86_64",
       "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Safari/537.36",
       "Google Inc. (AMD)", "ANGLE (AMD, AMD Radeon RX 6800 XT, OpenGL 4.6)",
       "Europe/Berlin", "de-DE", 1920, 1080, 1.0, 0x1122334455667788ULL},
      {"prof-win-02", "windows", "Win32",
       "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Safari/537.36",
       "Google Inc. (NVIDIA)", "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0)",
       "America/New_York", "en-US", 2560, 1440, 1.25, 0x2233445566778899ULL},
      {"prof-mac-03", "macos", "MacIntel",
       "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Safari/537.36",
       "Google Inc. (Apple)", "ANGLE (Apple, Apple M3 Pro, OpenGL 4.1)",
       "America/Los_Angeles", "en-US", 1728, 1117, 2.0, 0x33445566778899AAULL},
      {"prof-android-04", "android", "Linux armv8l",
       "Mozilla/5.0 (Linux; Android 15; Pixel 9) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/159.0.0.0 Mobile Safari/537.36",
       "Google Inc. (ARM)", "ANGLE (ARM, Mali-G715, OpenGL ES 3.2)",
       "Asia/Kolkata", "en-IN", 412, 915, 2.625, 0x445566778899AABBULL},
  };

  CHECK(prism_engine_module_count() == 35);
  CHECK(prism_engine_version() != nullptr);

  uint64_t prev_canvas_derived = 0;
  for (const auto& fx : fixtures) {
    const std::filesystem::path profile_path =
        tmp_dir / (std::string(fx.id) + ".json");
    {
      std::ofstream out(profile_path, std::ios::binary | std::ios::trunc);
      out << MakeProfileJson(fx);
    }

    const std::string cli_switch =
        PrismProfileLoader::BuildChildProcessSwitch(profile_path.string());
    const char* argv[] = {"prism-browser", "--no-first-run", cli_switch.c_str()};
    const auto resolved = PrismProfileLoader::ResolveProfilePath(3, argv);
    CHECK(resolved.has_value());
    CHECK(*resolved == profile_path.string());

    const auto loaded = PrismProfileLoader::InitializeFromFile(*resolved);
    CHECK(loaded.ok);
    CHECK(loaded.profile != nullptr);

    const auto active = PrismProfileLoader::GetActive();
    CHECK(active != nullptr);
    CHECK(active->profile_id == fx.id);
    CHECK(active->os_family == fx.os_family);
    CHECK(active->webrtc_policy_enum == prism::WebRtcPolicy::kDisableNonProxiedUdp);
    CHECK(active->socks5_auth.enabled);
    CHECK(active->socks5_auth.host == "127.0.0.1");
    CHECK(active->socks5_auth.port == 10805);
    CHECK(active->socks5_auth.username == "prism_user");
    CHECK(active->socks5_auth.password == "prism_ephemeral_token");
    CHECK(active->socks5_auth.remote_dns);

    // Subsystem seed domain separation & cross-profile uniqueness.
    const uint64_t s_canvas = PrismProfileLoader::DeriveSubsystemSeed(
        active->canvas_seed, prism::seed_domain::kCanvas2D);
    const uint64_t s_webgl = PrismProfileLoader::DeriveSubsystemSeed(
        active->canvas_seed, prism::seed_domain::kWebGL);
    const uint64_t s_audio = PrismProfileLoader::DeriveSubsystemSeed(
        active->audio_seed, prism::seed_domain::kWebAudio);
    const uint64_t s_rects = PrismProfileLoader::DeriveSubsystemSeed(
        active->rects_seed, prism::seed_domain::kClientRects);
    CHECK(s_canvas != s_webgl);
    CHECK(s_canvas != s_audio);
    CHECK(s_canvas != s_rects);
    if (prev_canvas_derived != 0) {
      CHECK(s_canvas != prev_canvas_derived);
    }
    prev_canvas_derived = s_canvas;

    // Validate loaded profile fields through the 64-symbol C-ABI surface
    // (boolean predicate C-ABI functions return 1 on valid/isolated, 0 on false).
    CHECK(prism_canvas_verify_determinism(
              s_canvas, static_cast<int32_t>(active->screen_width),
              static_cast<int32_t>(active->screen_height)) == 1);
    CHECK(prism_audio_verify_determinism(s_audio, 48000) == 1);
    CHECK(prism_rects_verify_determinism(
              s_rects, static_cast<double>(active->screen_width),
              static_cast<double>(active->screen_height)) == 1);
    CHECK(prism_webrtc_check_policy(active->webrtc_policy.c_str()) == 1);
    CHECK(prism_timezone_validate_iana(active->timezone.c_str()) == 1);
    CHECK(prism_screen_validate_geometry(
              static_cast<int32_t>(active->screen_width),
              static_cast<int32_t>(active->screen_height),
              active->dpr) == 1);
    CHECK(prism_tls_validate_ja4_profile(active->os_family.c_str()) == 1);
    CHECK(prism_intl_validate_locale_coherence(
              active->locale.c_str(), active->timezone.c_str()) == 1);
  }

  // Cross-profile isolation checks.
  CHECK(prism_autofill_check_scope("prof-linux-01", "https://example.com",
                                   "prof-win-02", "https://example.com") == 0);
  CHECK(prism_autofill_check_scope("prof-linux-01", "https://example.com",
                                   "prof-linux-01", "https://example.com") == 1);
  CHECK(prism_webauthn_test_isolation("prof-linux-01", "example.com",
                                      "prof-win-02") == 1);
  CHECK(prism_tls_verify_ticket_partition("prof-linux-01", "https://example.com",
                                          "prof-win-02", "https://example.com") == PRISM_OK);
  CHECK(prism_storage_verify_broadcast_scope("prof-linux-01", "https://example.com",
                                             "prof-win-02", "https://example.com") == PRISM_OK);
  CHECK(prism_hardware_bus_is_blocked("webusb") == 1);
  CHECK(prism_hardware_bus_is_blocked("webserial") == 1);
  CHECK(prism_hardware_bus_is_blocked("webhid") == 1);

  PrismProfileLoader::ResetForTesting();
  CHECK(PrismProfileLoader::GetActive() == nullptr);
  std::filesystem::remove_all(tmp_dir);
}

void TestWebRtcZeroLeakScrubbing() {
  using namespace prism::webrtc_sdp;

  const std::string raw_sdp =
      "v=0\r\n"
      "o=- 4611731400430051336 2 IN IP4 192.168.1.42\r\n"
      "s=-\r\n"
      "c=IN IP4 192.168.1.42\r\n"
      "t=0 0\r\n"
      "m=audio 54321 UDP/TLS/RTP/SAVPF 111\r\n"
      "c=IN IP4 10.0.0.15\r\n"
      "a=candidate:1 1 udp 2122260223 192.168.1.42 54321 typ host generation 0 network-id 3 network-cost 10\r\n"
      "a=candidate:2 1 udp 1686052607 198.51.100.77 61000 typ srflx raddr 192.168.1.42 rport 54321 generation 0 network-id 3\r\n"
      "a=candidate:3 1 udp 1686052606 2001:db8::dead:beef 61001 typ srflx raddr fe80::1 rport 54322 generation 0\r\n";

  // Mode 1: mDNS local rewrite + proxy exit IPv4 enforcement.
  WebRtcSdpConfig cfg;
  cfg.enabled = true;
  cfg.proxy_exit_ipv4 = "203.0.113.50";
  cfg.host_mode = HostRewriteMode::kMdnsLocal;
  cfg.drop_unmatched_ipv6_srflx = true;
  cfg.sanitize_raddr = true;
  cfg.strip_network_id = true;
  cfg.strip_network_cost = true;
  cfg.rewrite_sdp_connection_lines = true;

  RewriteStats stats{};
  const std::string scrubbed = RewriteSdp(raw_sdp, cfg, &stats);

  CHECK(scrubbed.find("192.168.1.42") == std::string::npos);
  CHECK(scrubbed.find("10.0.0.15") == std::string::npos);
  CHECK(scrubbed.find("198.51.100.77") == std::string::npos);
  CHECK(scrubbed.find("2001:db8::dead:beef") == std::string::npos);
  CHECK(scrubbed.find("fe80::1") == std::string::npos);
  CHECK(scrubbed.find("network-id") == std::string::npos);
  CHECK(scrubbed.find("network-cost") == std::string::npos);
  CHECK(scrubbed.find("203.0.113.50") != std::string::npos);
  CHECK(stats.candidates_seen == 3);
  CHECK(stats.candidates_rewritten >= 2);
  CHECK(stats.candidates_dropped >= 1);
  CHECK(stats.network_id_stripped >= 2);
  CHECK(stats.network_cost_stripped >= 1);
  CHECK(stats.raddr_sanitized >= 1);

  // Mode 2: Strict kDropHost (proxy-only, zero host candidates).
  WebRtcSdpConfig drop_cfg = cfg;
  drop_cfg.host_mode = HostRewriteMode::kDropHost;
  RewriteStats drop_stats{};
  const std::string dropped = RewriteSdp(raw_sdp, drop_cfg, &drop_stats);
  CHECK(dropped.find("typ host") == std::string::npos);
  CHECK(dropped.find("192.168.1.42") == std::string::npos);
  CHECK(drop_stats.candidates_dropped >= 2);

  // Private LAN classifier + jitter coarsening checks (2.0 ms floor buckets).
  CHECK(IsIceCandidatePrivateLanIp("192.168.1.42"));
  CHECK(IsIceCandidatePrivateLanIp("10.0.0.15"));
  CHECK(IsIceCandidatePrivateLanIp("172.16.5.9"));
  CHECK(!IsIceCandidatePrivateLanIp("203.0.113.50"));
  CHECK(ShouldStripMdnsLocalHost(true));

  double coarse_jitter = -1.0;
  CHECK(prism_webrtc_coarsen_ice_pair_jitter_ms(3.73, &coarse_jitter) == PRISM_OK);
  CHECK(std::fabs(coarse_jitter - 2.0) < 1e-6);
}

void TestMalformedProfileErrorPaths() {
  using prism::PrismProfileLoader;

  PrismProfileLoader::ResetForTesting();

  // Missing file must fail cleanly.
  const auto missing =
      PrismProfileLoader::LoadFromFile("/tmp/prism_nonexistent_profile_m2.json");
  CHECK(!missing.ok);
  CHECK(!missing.error_message.empty());
  CHECK(PrismProfileLoader::GetActive() == nullptr);

  // Truncated / unbalanced JSON must fail cleanly (security-critical).
  const auto truncated = PrismProfileLoader::ParseJson("{\"profile_id\": \"bad\"");
  CHECK(!truncated.ok);
  CHECK(!truncated.error_message.empty());

  // Unterminated string literal inside JSON must fail cleanly.
  const auto bad_str = PrismProfileLoader::ParseJson("{\"profile_id\": \"unterminated}");
  CHECK(!bad_str.ok);

  // Empty string must fail cleanly.
  const auto empty = PrismProfileLoader::ParseJson("");
  CHECK(!empty.ok);

  // Null / invalid C-ABI arguments must return PRISM_ERR_INVALID_ARG.
  CHECK(prism_webrtc_check_policy(nullptr) == PRISM_ERR_INVALID_ARG);
  CHECK(prism_timezone_validate_iana(nullptr) == PRISM_ERR_INVALID_ARG);
  CHECK(prism_tls_validate_ja4_profile(nullptr) == PRISM_ERR_INVALID_ARG);
  CHECK(prism_webrtc_coarsen_ice_pair_jitter_ms(5.0, nullptr) == PRISM_ERR_INVALID_ARG);
}

}  // namespace

int main() {
  TestCliSwitchAndProfileLifecycle();
  TestWebRtcZeroLeakScrubbing();
  TestMalformedProfileErrorPaths();

  if (g_failures != 0) {
    std::cerr << "CPP20_M2_PROFILE_LAUNCH_FAIL (" << g_failures
              << " failures)\n";
    return 1;
  }
  std::cout << "CPP20_M2_PROFILE_LAUNCH_VERIFICATION_PASS "
            << "(4 OS profiles, 35 modules, 64-symbol C-ABI, zero WebRTC/LAN leaks)\n";
  return 0;
}
