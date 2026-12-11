// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.89 — C++20 Overlay Module Functional Test Suite
//
// Exercises the full 64-symbol C-ABI surface of libprism_engine: deterministic
// farbling/detection kernels, OS-coherence validators, wire-order validators,
// every clamping/quantizing primitive, null/empty string handling, out-of-range
// clamping boundaries, and multi-seed determinism. Every assertion is a hard
// invariant — no randomness, no tolerance for "sometimes green".

#include "prism_cabi.h"
#if __has_include("prism/webgl/prism_webgl_limits.h")
#include "prism/webgl/prism_webgl_limits.h"
#else
#include "../src_overlay/prism/webgl/prism_webgl_limits.h"
#endif

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
  if (!condition) {
    std::cerr << "FAIL: " << what << "\n";
    ++g_failures;
  }
}

void Expect(int32_t actual, int32_t expected, const char* what) {
  if (actual != expected) {
    std::cerr << "FAIL: " << what << " expected=" << expected
              << " actual=" << actual << "\n";
    ++g_failures;
  }
}

void ExpectNear(double actual, double expected, const char* what) {
  if (!(std::fabs(actual - expected) <= 1e-9)) {
    std::cerr << "FAIL: " << what << " expected=" << expected
              << " actual=" << actual << "\n";
    ++g_failures;
  }
}

void TestAbiSurface() {
  const char* version = prism_engine_version();
  Check(version != nullptr && version[0] != '\0',
        "prism_engine_version must be non-empty");
  Expect(prism_engine_module_count(), 35, "prism_engine_module_count");
}

void TestDeterministicKernels() {
  constexpr uint64_t kSeed = 0x505249534D000001ULL;

  // Canvas farbling: deterministic for one seed, perturbed vs base, and
  // unlinkable for a distinct seed.
  Expect(prism_canvas_verify_determinism(kSeed, 64, 64), 1,
         "canvas determinism 64x64");
  Expect(prism_canvas_verify_determinism(kSeed, 64, 64), 1,
         "canvas determinism is repeatable");
  Expect(prism_canvas_verify_determinism(kSeed, 0, 64),
         PRISM_ERR_INVALID_ARG, "canvas rejects zero width");
  Expect(prism_canvas_verify_determinism(kSeed, 4097, 64),
         PRISM_ERR_INVALID_ARG, "canvas rejects oversized width");

  // Audio farbling: bounded epsilon, deterministic, seed-divergent.
  Expect(prism_audio_verify_determinism(kSeed, 48000), 1,
         "audio determinism 48kHz");
  Expect(prism_audio_verify_determinism(kSeed, 44100), 1,
         "audio determinism 44.1kHz");
  Expect(prism_audio_verify_determinism(kSeed, 0), PRISM_ERR_INVALID_ARG,
         "audio rejects zero sample rate");

  // DOM rect farbling: deterministic, perturbed, seed-divergent, invariants.
  Expect(prism_rects_verify_determinism(kSeed, 640.0, 480.0), 1,
         "rects determinism 640x480");
  Expect(prism_rects_verify_determinism(kSeed, 640.0, 480.0), 1,
         "rects determinism is repeatable");
  Expect(prism_rects_verify_determinism(kSeed, -1.0, 480.0),
         PRISM_ERR_INVALID_ARG, "rects rejects negative width");
  Expect(prism_rects_verify_determinism(
             kSeed, std::numeric_limits<double>::quiet_NaN(), 480.0),
         PRISM_ERR_INVALID_ARG, "rects rejects NaN width");

  // Mouse trajectory generation: deterministic JSON for a fixed seed.
  char first[16384];
  char second[16384];
  const int32_t len_a = prism_biometrics_generate_trajectory(
      kSeed, 0.0, 0.0, 320.0, 240.0, 120.0, first, sizeof(first));
  const int32_t len_b = prism_biometrics_generate_trajectory(
      kSeed, 0.0, 0.0, 320.0, 240.0, 120.0, second, sizeof(second));
  Check(len_a > 0, "biometrics trajectory must produce JSON");
  Check(len_a == len_b, "biometrics trajectory length is deterministic");
  Check(len_a > 0 && static_cast<std::size_t>(len_a) <= sizeof(first) &&
            std::memcmp(first, second, static_cast<std::size_t>(len_a)) == 0,
        "biometrics trajectory bytes are deterministic");

  char too_small[8];
  Expect(prism_biometrics_generate_trajectory(
             kSeed, 0.0, 0.0, 320.0, 240.0, 120.0, too_small,
             sizeof(too_small)),
         PRISM_ERR_BUFFER_TOO_SMALL, "biometrics reports buffer too small");
  Expect(prism_biometrics_generate_trajectory(
             kSeed, 0.0, 0.0, 320.0, 240.0, 0.0, first, sizeof(first)),
         PRISM_ERR_INVALID_ARG, "biometrics rejects non-positive target width");
}

void TestMultiSeedDeterminism() {
  constexpr std::array<uint64_t, 5> kSeeds = {
      0ULL,
      1ULL,
      0x505249534D000001ULL,
      0xDEADBEEFCAFEBABEULL,
      std::numeric_limits<uint64_t>::max(),
  };

  // Canvas multi-seed determinism + boundary dimensions.
  for (const uint64_t seed : kSeeds) {
    Expect(prism_canvas_verify_determinism(seed, 32, 32), 1,
           "canvas multi-seed determinism 32x32");
    Expect(prism_canvas_verify_determinism(seed, 32, 32), 1,
           "canvas multi-seed repeat 32x32");
    Expect(prism_canvas_verify_determinism(seed, 128, 16), 1,
           "canvas multi-seed determinism 128x16");
  }
  Expect(prism_canvas_verify_determinism(kSeeds[2], 16, 16), 1,
         "canvas small 16x16");
  Expect(prism_canvas_verify_determinism(kSeeds[2], 4096, 1), 1,
         "canvas max width 4096x1");
  Expect(prism_canvas_verify_determinism(kSeeds[2], 1, 4096), 1,
         "canvas max height 1x4096");
  Expect(prism_canvas_verify_determinism(kSeeds[2], 64, 0),
         PRISM_ERR_INVALID_ARG, "canvas rejects zero height");
  Expect(prism_canvas_verify_determinism(kSeeds[2], 64, 4097),
         PRISM_ERR_INVALID_ARG, "canvas rejects oversized height");
  Expect(prism_canvas_verify_determinism(kSeeds[2], -8, 64),
         PRISM_ERR_INVALID_ARG, "canvas rejects negative width");
  Expect(prism_canvas_verify_determinism(kSeeds[2], 64, -8),
         PRISM_ERR_INVALID_ARG, "canvas rejects negative height");
  Expect(prism_canvas_verify_determinism(
             kSeeds[2], std::numeric_limits<int32_t>::min(), 64),
         PRISM_ERR_INVALID_ARG, "canvas rejects INT32_MIN width");
  Expect(prism_canvas_verify_determinism(
             kSeeds[2], 64, std::numeric_limits<int32_t>::max()),
         PRISM_ERR_INVALID_ARG, "canvas rejects INT32_MAX height");

  // Audio multi-seed determinism across standard sample rates + invalid rates.
  constexpr std::array<int32_t, 4> kRates = {8000, 44100, 48000, 96000};
  for (const uint64_t seed : kSeeds) {
    for (const int32_t rate : kRates) {
      Expect(prism_audio_verify_determinism(seed, rate), 1,
             "audio multi-seed determinism");
    }
  }
  Expect(prism_audio_verify_determinism(kSeeds[0], -1), PRISM_ERR_INVALID_ARG,
         "audio rejects negative sample rate");
  Expect(prism_audio_verify_determinism(kSeeds[0],
                                        std::numeric_limits<int32_t>::min()),
         PRISM_ERR_INVALID_ARG, "audio rejects INT32_MIN sample rate");

  // DOM rects multi-seed determinism + invalid dimensions.
  for (const uint64_t seed : kSeeds) {
    Expect(prism_rects_verify_determinism(seed, 1.0, 1.0), 1,
           "rects multi-seed 1x1");
    Expect(prism_rects_verify_determinism(seed, 1920.5, 1080.25), 1,
           "rects multi-seed 1920.5x1080.25");
  }
  Expect(prism_rects_verify_determinism(kSeeds[1], 640.0, 0.0),
         PRISM_ERR_INVALID_ARG, "rects rejects zero height");
  Expect(prism_rects_verify_determinism(kSeeds[1], 640.0, -0.0),
         PRISM_ERR_INVALID_ARG, "rects rejects negative-zero height");
  Expect(prism_rects_verify_determinism(kSeeds[1], 640.0, -5.0),
         PRISM_ERR_INVALID_ARG, "rects rejects negative height");
  Expect(prism_rects_verify_determinism(
             kSeeds[1], std::numeric_limits<double>::infinity(), 480.0),
         PRISM_ERR_INVALID_ARG, "rects rejects +Inf width");
  Expect(prism_rects_verify_determinism(
             kSeeds[1], 640.0, -std::numeric_limits<double>::infinity()),
         PRISM_ERR_INVALID_ARG, "rects rejects -Inf height");
  Expect(prism_rects_verify_determinism(
             kSeeds[1], 640.0, std::numeric_limits<double>::quiet_NaN()),
         PRISM_ERR_INVALID_ARG, "rects rejects NaN height");

  // Biometrics trajectory multi-seed determinism, exact-fit buffer, and
  // pairwise seed divergence.
  std::array<std::string, kSeeds.size()> trajectories;
  for (std::size_t idx = 0; idx < kSeeds.size(); ++idx) {
    const uint64_t seed = kSeeds[idx];
    const int32_t needed = prism_biometrics_generate_trajectory(
        seed, 10.0, 20.0, 410.0, 290.0, 48.0, nullptr, 0);
    Check(needed > 2, "biometrics size query must exceed empty JSON array");

    std::string exact_buf(static_cast<std::size_t>(needed), '\x5A');
    const int32_t written_a = prism_biometrics_generate_trajectory(
        seed, 10.0, 20.0, 410.0, 290.0, 48.0, exact_buf.data(),
        exact_buf.size());
    Expect(written_a, needed - 1,
           "biometrics exact-fit buffer returns needed - 1");
    Check(exact_buf[static_cast<std::size_t>(written_a)] == '\0',
          "biometrics output is NUL-terminated");
    Check(exact_buf.front() == '[' &&
              exact_buf[static_cast<std::size_t>(written_a - 1)] == ']',
          "biometrics output is a JSON array");

    // Off-by-one smaller buffer must report PRISM_ERR_BUFFER_TOO_SMALL.
    std::string short_buf(static_cast<std::size_t>(needed - 1), '\0');
    Expect(prism_biometrics_generate_trajectory(
               seed, 10.0, 20.0, 410.0, 290.0, 48.0, short_buf.data(),
               short_buf.size()),
           PRISM_ERR_BUFFER_TOO_SMALL,
           "biometrics off-by-one buffer is too small");

    // Second call with the same seed must match byte-for-byte.
    std::string repeat_buf(static_cast<std::size_t>(needed), '\0');
    const int32_t written_b = prism_biometrics_generate_trajectory(
        seed, 10.0, 20.0, 410.0, 290.0, 48.0, repeat_buf.data(),
        repeat_buf.size());
    Expect(written_b, written_a, "biometrics multi-seed repeat length");
    Check(std::memcmp(exact_buf.data(), repeat_buf.data(),
                      static_cast<std::size_t>(needed)) == 0,
          "biometrics multi-seed repeat bytes");

    trajectories[idx] =
        exact_buf.substr(0, static_cast<std::size_t>(written_a));
  }

  for (std::size_t a = 0; a < trajectories.size(); ++a) {
    for (std::size_t b = a + 1; b < trajectories.size(); ++b) {
      Check(trajectories[a] != trajectories[b],
            "biometrics distinct seeds produce distinct trajectories");
    }
  }

  // Non-finite coordinates and negative target width must be rejected.
  char bio_buf[64];
  const double kNan = std::numeric_limits<double>::quiet_NaN();
  const double kInf = std::numeric_limits<double>::infinity();
  Expect(prism_biometrics_generate_trajectory(1, kNan, 0, 10, 10, 10, bio_buf,
                                              sizeof(bio_buf)),
         PRISM_ERR_INVALID_ARG, "biometrics rejects NaN x0");
  Expect(prism_biometrics_generate_trajectory(1, 0, kInf, 10, 10, 10, bio_buf,
                                              sizeof(bio_buf)),
         PRISM_ERR_INVALID_ARG, "biometrics rejects +Inf y0");
  Expect(prism_biometrics_generate_trajectory(1, 0, 0, -kInf, 10, 10, bio_buf,
                                              sizeof(bio_buf)),
         PRISM_ERR_INVALID_ARG, "biometrics rejects -Inf x1");
  Expect(prism_biometrics_generate_trajectory(1, 0, 0, 10, kNan, 10, bio_buf,
                                              sizeof(bio_buf)),
         PRISM_ERR_INVALID_ARG, "biometrics rejects NaN y1");
  Expect(prism_biometrics_generate_trajectory(1, 0, 0, 10, 10, kInf, bio_buf,
                                              sizeof(bio_buf)),
         PRISM_ERR_INVALID_ARG, "biometrics rejects +Inf target_w");
  Expect(prism_biometrics_generate_trajectory(1, 0, 0, 10, 10, -5.0, bio_buf,
                                              sizeof(bio_buf)),
         PRISM_ERR_INVALID_ARG, "biometrics rejects negative target_w");
}

void TestCoherenceValidators() {
  // WebGL unmasked-renderer / OS pairs.
  Expect(prism_webgl_validate_pair("windows", "ANGLE (NVIDIA, Direct3D11)"), 1,
         "windows + D3D11 renderer");
  Expect(prism_webgl_validate_pair("windows",
                                   "ANGLE Metal Renderer: Apple M3"),
         0, "windows + Metal renderer must be rejected");
  Expect(prism_webgl_validate_pair("windows",
                                   "ANGLE (Qualcomm, Adreno (TM) 750)"),
         0, "windows + Adreno renderer must be rejected");
  Expect(prism_webgl_validate_pair("windows", "Mesa Intel(R) UHD Graphics"), 0,
         "windows + Mesa renderer must be rejected");
  Expect(prism_webgl_validate_pair("macos",
                                   "ANGLE Metal Renderer: Apple M3"),
         1, "macos + Metal renderer");
  Expect(prism_webgl_validate_pair("macos", "ANGLE (NVIDIA, Direct3D11)"), 0,
         "macos + D3D11 renderer must be rejected");
  Expect(prism_webgl_validate_pair("linux", "ANGLE (NVIDIA, Direct3D11)"), 0,
         "linux + D3D11 renderer must be rejected");
  Expect(prism_webgl_validate_pair("linux", "ANGLE Metal Renderer: Apple M3"),
         0, "linux + Metal renderer must be rejected");
  Expect(prism_webgl_validate_pair(
             "android",
             "ANGLE (Qualcomm, Adreno (TM) 750, OpenGL ES 3.2)"),
         1, "android + Adreno renderer");
  Expect(prism_webgl_validate_pair("android", "ANGLE (NVIDIA, Direct3D11)"), 0,
         "android + D3D11 renderer must be rejected");
  Expect(prism_webgl_validate_pair("android", "ANGLE Metal Renderer: Apple M3"),
         0, "android + Metal renderer must be rejected");
  Expect(prism_webgl_validate_pair("solaris", "ANGLE (NVIDIA, Direct3D11)"), 0,
         "unknown OS is rejected");

  // User-Agent / Client-Hint OS coherence.
  const char* kWindowsUa =
      "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/159.0.0.0 Safari/537.36";
  const char* kMacUa =
      "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/159.0.0.0 Safari/537.36";
  const char* kLinuxUa =
      "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/159.0.0.0 Safari/537.36";
  const char* kAndroidUa =
      "Mozilla/5.0 (Linux; Android 15; Pixel 9) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/159.0.0.0 Mobile Safari/537.36";
  Expect(prism_ua_validate_coherence("windows", kWindowsUa), 1,
         "windows UA coherence");
  Expect(prism_ua_validate_coherence("macos", kMacUa), 1,
         "macos UA coherence");
  Expect(prism_ua_validate_coherence("linux", kLinuxUa), 1,
         "linux UA coherence");
  Expect(prism_ua_validate_coherence("android", kAndroidUa), 1,
         "android UA coherence");
  Expect(prism_ua_validate_coherence("windows", kLinuxUa), 0,
         "linux UA must not pass windows coherence");
  Expect(prism_ua_validate_coherence("macos", kWindowsUa), 0,
         "windows UA must not pass macos coherence");
  Expect(prism_ua_validate_coherence("linux", kAndroidUa), 0,
         "android UA must not pass linux coherence");
  Expect(prism_ua_validate_coherence("android", kWindowsUa), 0,
         "windows UA must not pass android coherence");
  Expect(prism_ua_validate_coherence("solaris", kWindowsUa), 0,
         "unknown OS UA coherence must be rejected");

  // TLS JA4 synthesis for every supported target OS.
  Expect(prism_tls_validate_ja4_profile("windows"), 1, "JA4 windows");
  Expect(prism_tls_validate_ja4_profile("macos"), 1, "JA4 macos");
  Expect(prism_tls_validate_ja4_profile("linux"), 1, "JA4 linux");
  Expect(prism_tls_validate_ja4_profile("android"), 1, "JA4 android");
  Expect(prism_tls_validate_ja4_profile("solaris"), 0, "JA4 unknown OS");
  Expect(prism_tls_validate_ja4_profile("WINDOWS"), 1,
         "JA4 is case-insensitive");
  Expect(prism_tls_validate_ja4_profile("MacOS"), 1,
         "JA4 macOS mixed-case");
  Expect(prism_tls_validate_ja4_profile("   "), 0,
         "JA4 whitespace-only OS rejected");

  // Timezone IANA validation.
  Expect(prism_timezone_validate_iana("Asia/Kolkata"), 1, "Asia/Kolkata");
  Expect(prism_timezone_validate_iana("America/New_York"), 1,
         "America/New_York");
  Expect(prism_timezone_validate_iana("Europe/Berlin"), 1, "Europe/Berlin");
  Expect(prism_timezone_validate_iana("UTC"), 1, "UTC is a valid IANA zone");
  Expect(prism_timezone_validate_iana("Europe/Berlinn"), 0,
         "unknown timezone must be rejected");
  Expect(prism_timezone_validate_iana("NotATimezone"), 0,
         "syntactically invalid zone must be rejected");
  Expect(prism_timezone_validate_iana("   "), 0,
         "whitespace-only timezone must be rejected");

  // WebRTC non-proxied-UDP leak policy.
  Expect(prism_webrtc_check_policy("disable_non_proxied_udp"), 1,
         "disable_non_proxied_udp policy");
  Expect(prism_webrtc_check_policy("DISABLE_NON_PROXIED_UDP"), 1,
         "disable_non_proxied_udp policy case-insensitive");
  Expect(prism_webrtc_check_policy("proxy_only"), 1, "proxy_only policy");
  Expect(prism_webrtc_check_policy("PROXY_ONLY"), 1,
         "proxy_only policy case-insensitive");
  Expect(prism_webrtc_check_policy("all"), 0, "'all' policy must be rejected");
  Expect(prism_webrtc_check_policy("default"), 0,
         "'default' policy must be rejected");

  // Fonts allow-list + bundle visibility.
  Expect(prism_fonts_verify_os_allowlist("windows", "Segoe UI"), 1,
         "Segoe UI allowed on windows");
  Expect(prism_fonts_verify_os_allowlist("windows", "NotARealFontXYZ"), 0,
         "unknown font must be rejected");
  Expect(prism_fonts_verify_os_allowlist("solaris", "Segoe UI"), 0,
         "unknown OS allowlist must be rejected");
  Expect(prism_fonts_verify_bundled_visibility("windows", "Segoe UI"), 1,
         "Segoe UI is visible in windows bundle");
  Expect(prism_fonts_verify_bundled_visibility("solaris", "Segoe UI"), 0,
         "unknown OS bundle is rejected");

  // Canvas color-space coherence.
  Expect(prism_canvas_validate_color_space("windows", "srgb"), 1,
         "windows srgb");
  Expect(prism_canvas_validate_color_space("WINDOWS", "SRGB"), 1,
         "windows srgb case-insensitive");
  Expect(prism_canvas_validate_color_space("windows", "display-p3"), 1,
         "windows display-p3");
  Expect(prism_canvas_validate_color_space("ios", "display-p3"), 1,
         "ios display-p3");
  Expect(prism_canvas_validate_color_space("linux", "display-p3"), 0,
         "linux display-p3 must be rejected");
  Expect(prism_canvas_validate_color_space("windows", "adobe-rgb"), 0,
         "unknown color space must be rejected");

  // Locale / timezone coherence.
  Expect(prism_intl_validate_locale_coherence("en-US", "America/New_York"), 1,
         "en-US + America/New_York");
  Expect(prism_intl_validate_locale_coherence("en-US", "NotATimezone"), 0,
         "invalid timezone in locale coherence");

  // WebGPU shader subgroup tier.
  Expect(prism_webgpu_validate_shader_tier("nvidia", 32), 1,
         "nvidia subgroup 32");
  Expect(prism_webgpu_validate_shader_tier("intel", 16), 1,
         "intel subgroup 16");
  Expect(prism_webgpu_validate_shader_tier("nvidia", 16), 0,
         "nvidia subgroup 16 must be rejected");
  Expect(prism_webgpu_validate_shader_tier("unknown-vendor", 32), 0,
         "unknown GPU vendor must be rejected");
  Expect(prism_webgpu_validate_shader_tier("nvidia", 0), PRISM_ERR_INVALID_ARG,
         "webgpu zero subgroup size rejected");
  Expect(prism_webgpu_validate_shader_tier("nvidia", -32),
         PRISM_ERR_INVALID_ARG, "webgpu negative subgroup size rejected");
  Expect(prism_webgpu_validate_shader_tier("nvidia", 1024), 0,
         "webgpu out-of-range subgroup size rejected");

  // Autofill origin-scope exact-match.
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example", "prof-a",
                                    "https://bank.example"),
         1, "identical autofill scope");
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example:443/login",
                                    "prof-a", "https://bank.example/settings"),
         1, "autofill default port and path normalization");
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example:8443",
                                    "prof-a", "https://bank.example"),
         0, "different autofill port");
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example", "prof-a",
                                    "https://evil.example"),
         0, "different autofill origin");
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example", "prof-b",
                                    "https://bank.example"),
         0, "different autofill profile");
  Expect(prism_autofill_check_scope("prof-a", "not-a-url", "prof-a",
                                    "not-a-url"),
         0, "malformed autofill origin without scheme");

  // WebAuthn cross-profile isolation.
  Expect(prism_webauthn_test_isolation("prof-a", "bank.example", "prof-b"), 1,
         "WebAuthn credential must be denied cross-profile");
  Expect(prism_webauthn_test_isolation("prof-a", "bank.example", "prof-a"), 0,
         "WebAuthn same-profile assertion is not cross-profile denied");

  // Hardware bus surfaces are blocked under kBlockAll.
  Expect(prism_hardware_bus_is_blocked("webserial"), 1, "webserial blocked");
  Expect(prism_hardware_bus_is_blocked("webmidi"), 1, "webmidi blocked");
  Expect(prism_hardware_bus_is_blocked("webnfc"), 1, "webnfc blocked");
  Expect(prism_hardware_bus_is_blocked("webxr"), 1, "webxr blocked");
  Expect(prism_hardware_bus_is_blocked("webusb"), 1,
         "unknown hardware surface defaults to blocked");

  // SCTP data-channel coherence.
  Expect(prism_webrtc_validate_sctp_profile(65536, 1024), 1,
         "valid SCTP profile");
  Expect(prism_webrtc_validate_sctp_profile(1024, 1024), 0,
         "SCTP message size below RFC floor");
  Expect(prism_webrtc_validate_sctp_profile(65536, 0), PRISM_ERR_INVALID_ARG,
         "SCTP rejects zero channels");
  Expect(prism_webrtc_validate_sctp_profile(-1, 1024), PRISM_ERR_INVALID_ARG,
         "SCTP rejects negative message size");
  Expect(prism_webrtc_validate_sctp_profile(65536, -1), PRISM_ERR_INVALID_ARG,
         "SCTP rejects negative channels");

  // TLS session-ticket / BroadcastChannel FPI partitioning.
  Expect(prism_tls_verify_ticket_partition("prof-a", "https://a.example",
                                           "prof-a", "https://a.example"),
         1, "same-profile same-site ticket partition");
  Expect(prism_tls_verify_ticket_partition("prof-a", "https://a.example",
                                           "prof-b", "https://a.example"),
         0, "cross-profile ticket partition must be rejected");
  Expect(prism_tls_verify_ticket_partition("prof-a", "https://a.example",
                                           "prof-a", "https://b.example"),
         0, "cross-site ticket partition must be rejected");
  Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                              "prof-a", "https://a.example"),
         1, "same-profile same-site broadcast scope");
  Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                              "prof-a", "https://b.example"),
         0, "same-profile cross-site broadcast scope must be rejected");
  Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                              "prof-b", "https://a.example"),
         0, "cross-profile same-site broadcast scope must be rejected");
  Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                              "prof-b", "https://b.example"),
         0, "cross-profile broadcast scope must be rejected");

  // Screen geometry coherence + exact boundary checks.
  Expect(prism_screen_validate_geometry(1920, 1080, 1.25), 1,
         "1920x1080@1.25 screen geometry");
  Expect(prism_screen_validate_geometry(320, 480, 1.0), 1,
         "min valid screen geometry 320x480@1.0");
  Expect(prism_screen_validate_geometry(7680, 4320, 4.0), 1,
         "max valid screen geometry 7680x4320@4.0");
  Expect(prism_screen_validate_geometry(319, 480, 1.0), 0,
         "width below 320 rejected");
  Expect(prism_screen_validate_geometry(7681, 480, 1.0), 0,
         "width above 7680 rejected");
  Expect(prism_screen_validate_geometry(320, 479, 1.0), 0,
         "height below 480 rejected");
  Expect(prism_screen_validate_geometry(320, 4321, 1.0), 0,
         "height above 4320 rejected");
  Expect(prism_screen_validate_geometry(1920, 1080, 0.99), 0,
         "DPR below 1.0 rejected");
  Expect(prism_screen_validate_geometry(1920, 1080, 4.01), 0,
         "DPR above 4.0 rejected");
  Expect(prism_screen_validate_geometry(1920, 1080, 9.0), 0,
         "out-of-range DPR must be rejected");
  Expect(prism_screen_validate_geometry(1920, 0, 1.0), PRISM_ERR_INVALID_ARG,
         "screen zero height invalid");
  Expect(prism_screen_validate_geometry(-1, 1080, 1.0), PRISM_ERR_INVALID_ARG,
         "screen negative width invalid");
  Expect(prism_screen_validate_geometry(1920, 1080, 0.0), PRISM_ERR_INVALID_ARG,
         "screen zero DPR invalid");
  Expect(prism_screen_validate_geometry(
             1920, 1080, std::numeric_limits<double>::quiet_NaN()),
         PRISM_ERR_INVALID_ARG, "screen NaN DPR invalid");
  Expect(prism_screen_validate_geometry(
             1920, 1080, std::numeric_limits<double>::infinity()),
         PRISM_ERR_INVALID_ARG, "screen +Inf DPR invalid");

  // Storage quota tier + exact boundary checks.
  Expect(prism_storage_validate_quota_tier(16, 2147483648ULL), 1,
         "16 GB / 2 GiB quota");
  Expect(prism_storage_validate_quota_tier(4, 268435456ULL), 1,
         "min valid quota tier 4GB / 256MiB");
  Expect(prism_storage_validate_quota_tier(128, 274877906944ULL), 1,
         "max valid quota tier 128GB / 256GiB");
  Expect(prism_storage_validate_quota_tier(3, 268435456ULL), 0,
         "memory below 4GB rejected");
  Expect(prism_storage_validate_quota_tier(129, 268435456ULL), 0,
         "memory above 128GB rejected");
  Expect(prism_storage_validate_quota_tier(4, 268435455ULL), 0,
         "quota below 256MiB rejected");
  Expect(prism_storage_validate_quota_tier(4, 274877906945ULL), 0,
         "quota above 256GiB rejected");
  Expect(prism_storage_validate_quota_tier(16, 0ULL), 0,
         "zero quota rejected");
  Expect(prism_storage_validate_quota_tier(
             16, std::numeric_limits<uint64_t>::max()),
         0, "UINT64_MAX quota rejected");
  Expect(prism_storage_validate_quota_tier(16, 1024ULL), 0,
         "tiny quota must be rejected");
  Expect(prism_storage_validate_quota_tier(0, 2147483648ULL),
         PRISM_ERR_INVALID_ARG, "zero device memory is invalid");
  Expect(prism_storage_validate_quota_tier(-4, 2147483648ULL),
         PRISM_ERR_INVALID_ARG, "negative device memory is invalid");
}

void TestWireOrderValidators() {
  // ALPN must be strictly h3 > h2 > http/1.1.
  Expect(prism_tls_validate_alpn_order("h3,h2,http/1.1"), 1,
         "canonical ALPN order");
  Expect(prism_tls_validate_alpn_order("h3, h2"), 1,
         "ALPN whitespace is trimmed");
  Expect(prism_tls_validate_alpn_order("h3,http/1.1"), 1,
         "two-entry ALPN order");
  Expect(prism_tls_validate_alpn_order("h3"), 1, "single h3 ALPN");
  Expect(prism_tls_validate_alpn_order("h2"), 1, "single h2 ALPN");
  Expect(prism_tls_validate_alpn_order("http/1.1"), 1, "single http/1.1 ALPN");
  Expect(prism_tls_validate_alpn_order("h2,h3"), 0,
         "descending ALPN order must be rejected");
  Expect(prism_tls_validate_alpn_order("http/1.1,h2"), 0,
         "inverted http/1.1,h2 ALPN must be rejected");
  Expect(prism_tls_validate_alpn_order("h3,h3"), 0,
         "duplicate ALPN must be rejected");
  Expect(prism_tls_validate_alpn_order("h3,spdy/3"), 0,
         "unknown ALPN must be rejected");
  Expect(prism_tls_validate_alpn_order(",h3"), 0,
         "leading comma ALPN must be rejected");
  Expect(prism_tls_validate_alpn_order("h3,"), 0,
         "trailing comma ALPN must be rejected");
  Expect(prism_tls_validate_alpn_order("h3,,h2"), 0,
         "empty middle ALPN token must be rejected");
  Expect(prism_tls_validate_alpn_order("   "), 0,
         "whitespace-only ALPN must be rejected");

  // HTTP/2 SETTINGS ids must be strictly ascending in 1..6.
  Expect(prism_http2_validate_settings_order("1,2,3,4,5,6"), 1,
         "ascending SETTINGS order");
  Expect(prism_http2_validate_settings_order(" 1 , 3 , 6 "), 1,
         "sparse ascending SETTINGS order with whitespace");
  Expect(prism_http2_validate_settings_order("2,1"), 0,
         "descending SETTINGS order must be rejected");
  Expect(prism_http2_validate_settings_order("1,1"), 0,
         "duplicate SETTINGS id must be rejected");
  Expect(prism_http2_validate_settings_order("0"), 0,
         "zero SETTINGS id must be rejected");
  Expect(prism_http2_validate_settings_order("7"), 0,
         "out-of-range SETTINGS id must be rejected");
  Expect(prism_http2_validate_settings_order("10"), 0,
         "multi-digit SETTINGS id must be rejected");
  Expect(prism_http2_validate_settings_order("1,"), 0,
         "trailing comma SETTINGS must be rejected");
  Expect(prism_http2_validate_settings_order("   "), 0,
         "whitespace-only SETTINGS must be rejected");

  // TLS key-share groups: only the canonical Chromium sets are accepted.
  Expect(prism_tls_validate_key_share_groups("x25519"), 1,
         "single x25519 group");
  Expect(prism_tls_validate_key_share_groups("X25519MLKEM768,x25519"), 1,
         "post-quantum group set");
  Expect(prism_tls_validate_key_share_groups("x25519,secp256r1"), 1,
         "x25519+secp256r1 group set");
  Expect(prism_tls_validate_key_share_groups("X25519, SECP256R1"), 1,
         "key-share groups case-insensitive with whitespace");
  Expect(
      prism_tls_validate_key_share_groups("x25519,secp256r1,secp384r1"), 1,
      "x25519+secp256r1+secp384r1 group set");
  Expect(prism_tls_validate_key_share_groups("secp256r1"), 0,
         "non-canonical single group must be rejected");
  Expect(prism_tls_validate_key_share_groups("x25519,X25519MLKEM768"), 0,
         "reversed PQ group set must be rejected");
  Expect(prism_tls_validate_key_share_groups("secp256r1,x25519"), 0,
         "reversed classical group set must be rejected");
  Expect(prism_tls_validate_key_share_groups("x25519,x25519"), 0,
         "duplicate key-share group must be rejected");
  Expect(prism_tls_validate_key_share_groups("x25519,p256"), 0,
         "unknown key-share group must be rejected");
  Expect(prism_tls_validate_key_share_groups("x25519-mlkem768"), 0,
         "non-alphanumeric key-share group must be rejected");
  Expect(prism_tls_validate_key_share_groups("x25519,"), 0,
         "trailing comma key-share group must be rejected");

  // Signature algorithms must follow the canonical rank order.
  Expect(prism_tls_validate_sigalgs_order(
             "ecdsa_secp256r1_sha256,rsa_pss_rsae_sha256,rsa_pkcs1_sha256"),
         1, "canonical sigalgs order");
  Expect(prism_tls_validate_sigalgs_order(
             "ECDSA_SECP256R1_SHA256,rsa_pss_rsae_sha256,rsa_pkcs1_sha256,"
             "ecdsa_secp384r1_sha384,rsa_pss_rsae_sha384,rsa_pkcs1_sha384,"
             "rsa_pss_rsae_sha512,rsa_pkcs1_sha512"),
         1, "full 8-entry canonical sigalgs order");
  Expect(prism_tls_validate_sigalgs_order(
             "rsa_pkcs1_sha256,ecdsa_secp256r1_sha256"),
         0, "descending sigalgs order must be rejected");
  Expect(prism_tls_validate_sigalgs_order(
             "ecdsa_secp256r1_sha256,ecdsa_secp256r1_sha256"),
         0, "duplicate sigalg must be rejected");
  Expect(prism_tls_validate_sigalgs_order("ed25519"), 0,
         "unknown sigalg must be rejected");
  Expect(prism_tls_validate_sigalgs_order("ecdsa_secp256r1_sha256,"), 0,
         "trailing comma sigalgs must be rejected");

  // Certificate-compression algorithm lists.
  Expect(prism_tls_validate_cert_compression_algs("brotli,zlib,zstd"), 1,
         "canonical cert-compression list");
  Expect(prism_tls_validate_cert_compression_algs("BROTLI, ZLIB, ZSTD"), 1,
         "cert-compression case-insensitive with spaces");
  Expect(prism_tls_validate_cert_compression_algs("zstd"), 1,
         "single cert-compression algorithm");
  Expect(prism_tls_validate_cert_compression_algs("brotli,brotli"), 0,
         "duplicate cert-compression algorithm must be rejected");
  Expect(prism_tls_validate_cert_compression_algs("gzip"), 0,
         "unknown cert-compression algorithm must be rejected");
  Expect(prism_tls_validate_cert_compression_algs("brotli,"), 0,
         "trailing comma cert-compression must be rejected");

  // QUIC transport parameters.
  Expect(prism_quic_validate_transport_params_order(
             "initial_max_data,max_idle_timeout"),
         1, "canonical QUIC transport params");
  Expect(prism_quic_validate_transport_params_order(
             "INITIAL_MAX_DATA,initial_max_stream_data_bidi_local,"
             "initial_max_stream_data_bidi_remote,initial_max_stream_data_uni,"
             "initial_max_streams_bidi,initial_max_streams_uni,"
             "max_idle_timeout,max_udp_payload_size,"
             "active_connection_id_limit,max_datagram_frame_size"),
         1, "all 10 QUIC transport params");
  Expect(prism_quic_validate_transport_params_order(
             "initial_max_data,initial_max_data"),
         0, "duplicate QUIC transport param must be rejected");
  Expect(prism_quic_validate_transport_params_order("bogus_param"), 0,
         "unknown QUIC transport param must be rejected");
  Expect(prism_quic_validate_transport_params_order("initial_max_data,"), 0,
         "trailing comma QUIC transport params must be rejected");
}

void TestClampsAndQuantizers() {
  int32_t i32 = 0;
  uint32_t u32 = 0;
  double dbl = 0.0;
  float flt = 0.0f;

  // Screen letterbox quantization.
  Expect(prism_screen_quantize_letterbox(1920, 1080, &i32, nullptr),
         PRISM_ERR_INVALID_ARG, "letterbox out_height is nullptr");
  Expect(prism_screen_quantize_letterbox(0, 1080, &i32, &i32),
         PRISM_ERR_INVALID_ARG, "letterbox rejects zero width");
  Expect(prism_screen_quantize_letterbox(1920, 0, &i32, &i32),
         PRISM_ERR_INVALID_ARG, "letterbox rejects zero height");
  Expect(prism_screen_quantize_letterbox(-100, 1080, &i32, &i32),
         PRISM_ERR_INVALID_ARG, "letterbox rejects negative width");
  {
    int32_t out_w = 0;
    int32_t out_h = 0;
    Expect(prism_screen_quantize_letterbox(1920, 1080, &out_w, &out_h), 1,
           "letterbox quantize 1920x1080");
    Expect(out_w, 1800, "letterbox width bucket");
    Expect(out_h, 1000, "letterbox height bucket");
    Expect(prism_screen_quantize_letterbox(1, 1, &out_w, &out_h), 1,
           "letterbox 1x1 clamps to floor");
    Expect(out_w, 200, "letterbox 1x1 width floor");
    Expect(out_h, 100, "letterbox 1x1 height floor");
    Expect(prism_screen_quantize_letterbox(199, 99, &out_w, &out_h), 1,
           "letterbox minimum bucket");
    Expect(out_w, 200, "letterbox minimum width bucket");
    Expect(out_h, 100, "letterbox minimum height bucket");
    Expect(prism_screen_quantize_letterbox(400, 200, &out_w, &out_h), 1,
           "letterbox exact multiple 400x200");
    Expect(out_w, 400, "letterbox exact width");
    Expect(out_h, 200, "letterbox exact height");
    Expect(prism_screen_quantize_letterbox(
               std::numeric_limits<int32_t>::max(),
               std::numeric_limits<int32_t>::max(), &out_w, &out_h),
           1, "letterbox INT32_MAX");
    Check(out_w % 200 == 0 && out_h % 100 == 0 && out_w >= 200 && out_h >= 100,
          "letterbox INT32_MAX stays aligned");
  }

  // WebTransport MTU clamp [1200, 1452].
  Expect(prism_webtransport_clamp_mtu(1, &i32), 1,
         "webtransport clamps MTU=1");
  Expect(i32, 1200, "webtransport MTU=1 bucket");
  Expect(prism_webtransport_clamp_mtu(1000, &i32), 1,
         "webtransport clamps low MTU");
  Expect(i32, 1200, "webtransport low MTU bucket");
  Expect(prism_webtransport_clamp_mtu(1350, &i32), 1,
         "webtransport mid MTU passes through");
  Expect(i32, 1350, "webtransport mid MTU value");
  Expect(prism_webtransport_clamp_mtu(2000, &i32), 1,
         "webtransport clamps high MTU");
  Expect(i32, 1452, "webtransport high MTU bucket");
  Expect(prism_webtransport_clamp_mtu(std::numeric_limits<int32_t>::max(),
                                      &i32),
         1, "webtransport clamps INT32_MAX MTU");
  Expect(i32, 1452, "webtransport INT32_MAX MTU bucket");
  Expect(prism_webtransport_clamp_mtu(0, &i32), PRISM_ERR_INVALID_ARG,
         "webtransport rejects zero MTU");
  Expect(prism_webtransport_clamp_mtu(-1, &i32), PRISM_ERR_INVALID_ARG,
         "webtransport rejects negative MTU");
  Expect(prism_webtransport_clamp_mtu(std::numeric_limits<int32_t>::min(),
                                      &i32),
         PRISM_ERR_INVALID_ARG, "webtransport rejects INT32_MIN MTU");

  // QUIC datagram frame size cap [0, 1200].
  Expect(prism_quic_clamp_datagram_frame_size(0, &i32), PRISM_OK,
         "QUIC datagram frame zero");
  Expect(i32, 0, "QUIC datagram frame zero value");
  Expect(prism_quic_clamp_datagram_frame_size(1200, &i32), PRISM_OK,
         "QUIC datagram frame exact max");
  Expect(i32, 1200, "QUIC datagram frame exact max value");
  Expect(prism_quic_clamp_datagram_frame_size(2000, &i32), PRISM_OK,
         "QUIC datagram frame clamp");
  Expect(i32, 1200, "QUIC datagram frame max");
  Expect(prism_quic_clamp_datagram_frame_size(
             std::numeric_limits<int32_t>::max(), &i32),
         PRISM_OK, "QUIC datagram frame INT32_MAX");
  Expect(i32, 1200, "QUIC datagram frame INT32_MAX capped");
  Expect(prism_quic_clamp_datagram_frame_size(-1, &i32),
         PRISM_ERR_INVALID_ARG, "QUIC datagram frame rejects negative");
  Expect(prism_quic_clamp_datagram_frame_size(
             std::numeric_limits<int32_t>::min(), &i32),
         PRISM_ERR_INVALID_ARG, "QUIC datagram frame rejects INT32_MIN");

  // TLS record-size limit clamp [64, 16385].
  Expect(prism_tls_clamp_record_size_limit(0u, &u32), PRISM_OK,
         "TLS record size clamp zero");
  Expect(static_cast<int32_t>(u32), 64, "TLS record size zero -> 64");
  Expect(prism_tls_clamp_record_size_limit(1u, &u32), PRISM_OK,
         "TLS record size clamp low");
  Expect(static_cast<int32_t>(u32), 64, "TLS record size minimum");
  Expect(prism_tls_clamp_record_size_limit(4096u, &u32), PRISM_OK,
         "TLS record size in-range");
  Expect(static_cast<int32_t>(u32), 4096, "TLS record size in-range value");
  Expect(prism_tls_clamp_record_size_limit(1000000u, &u32), PRISM_OK,
         "TLS record size clamp high");
  Expect(static_cast<int32_t>(u32), 16385, "TLS record size maximum");
  Expect(prism_tls_clamp_record_size_limit(
             std::numeric_limits<uint32_t>::max(), &u32),
         PRISM_OK, "TLS record size clamp UINT32_MAX");
  Expect(static_cast<int32_t>(u32), 16385, "TLS record size UINT32_MAX cap");

  // QPACK table capability tiers {0, 4096, 16384}.
  Expect(prism_http3_validate_qpack_table_cap(0u, &u32), PRISM_OK,
         "QPACK zero cap");
  Expect(static_cast<int32_t>(u32), 0, "QPACK zero cap value");
  Expect(prism_http3_validate_qpack_table_cap(1u, &u32), PRISM_OK,
         "QPACK 1-byte cap");
  Expect(static_cast<int32_t>(u32), 4096, "QPACK 1-byte -> 4096");
  Expect(prism_http3_validate_qpack_table_cap(4096u, &u32), PRISM_OK,
         "QPACK exact mid boundary");
  Expect(static_cast<int32_t>(u32), 4096, "QPACK 4096 -> 4096");
  Expect(prism_http3_validate_qpack_table_cap(4097u, &u32), PRISM_OK,
         "QPACK just above mid boundary");
  Expect(static_cast<int32_t>(u32), 16384, "QPACK 4097 -> 16384");
  Expect(prism_http3_validate_qpack_table_cap(
             std::numeric_limits<uint32_t>::max(), &u32),
         PRISM_OK, "QPACK UINT32_MAX cap");
  Expect(static_cast<int32_t>(u32), 16384, "QPACK UINT32_MAX -> 16384");

  // WebGL2 uniform-vector buckets {256, 512, 1024, 4096}.
  Expect(prism_webgl2_clamp_uniform_vectors(0u, 0u, &u32), PRISM_OK,
         "WebGL2 uniform vectors zero/zero");
  Expect(static_cast<int32_t>(u32), 256, "WebGL2 uniform vectors floor");
  Expect(prism_webgl2_clamp_uniform_vectors(100u, 4096u, &u32), PRISM_OK,
         "WebGL2 uniform vectors low");
  Expect(static_cast<int32_t>(u32), 256, "WebGL2 uniform vectors low bucket");
  Expect(prism_webgl2_clamp_uniform_vectors(600u, 4096u, &u32), PRISM_OK,
         "WebGL2 uniform vectors mid");
  Expect(static_cast<int32_t>(u32), 512, "WebGL2 uniform vectors mid bucket");
  Expect(prism_webgl2_clamp_uniform_vectors(4096u, 512u, &u32), PRISM_OK,
         "WebGL2 uniform vectors tier_max clamps raw");
  Expect(static_cast<int32_t>(u32), 512, "WebGL2 uniform vectors tier_max 512");
  Expect(prism_webgl2_clamp_uniform_vectors(
             std::numeric_limits<uint32_t>::max(),
             std::numeric_limits<uint32_t>::max(), &u32),
         PRISM_OK, "WebGL2 uniform vectors UINT32_MAX");
  Expect(static_cast<int32_t>(u32), 4096, "WebGL2 uniform vectors max bucket");

  // WebGPU workgroup storage buckets {16384, 32768, 49152, 65536}.
  Expect(prism_webgpu_clamp_workgroup_storage_bytes(0u, 0u, &u32), PRISM_OK,
         "WebGPU workgroup storage zero/zero");
  Expect(static_cast<int32_t>(u32), 16384, "WebGPU workgroup storage floor");
  Expect(prism_webgpu_clamp_workgroup_storage_bytes(40000u, 65536u, &u32),
         PRISM_OK, "WebGPU workgroup storage");
  Expect(static_cast<int32_t>(u32), 32768, "WebGPU workgroup storage bucket");
  Expect(prism_webgpu_clamp_workgroup_storage_bytes(65536u, 49152u, &u32),
         PRISM_OK, "WebGPU workgroup storage tier_max 49152");
  Expect(static_cast<int32_t>(u32), 49152,
         "WebGPU workgroup storage tier_max bucket");
  Expect(prism_webgpu_clamp_workgroup_storage_bytes(
             std::numeric_limits<uint32_t>::max(),
             std::numeric_limits<uint32_t>::max(), &u32),
         PRISM_OK, "WebGPU workgroup storage UINT32_MAX");
  Expect(static_cast<int32_t>(u32), 65536, "WebGPU workgroup storage max");

  // WebAudio FFT bin dB clamp [-100, -30], 0.5 dB steps.
  Expect(prism_webaudio_clamp_fft_bin_db(-std::numeric_limits<float>::max(),
                                         &flt),
         PRISM_OK, "WebAudio FFT -FLT_MAX clamp");
  ExpectNear(static_cast<double>(flt), -100.0, "WebAudio FFT -FLT_MAX -> -100");
  Expect(prism_webaudio_clamp_fft_bin_db(-65.24f, &flt), PRISM_OK,
         "WebAudio FFT 0.5 dB rounding");
  ExpectNear(static_cast<double>(flt), -65.0, "WebAudio FFT -65.24 -> -65.0");
  Expect(prism_webaudio_clamp_fft_bin_db(std::numeric_limits<float>::max(),
                                         &flt),
         PRISM_OK, "WebAudio FFT +FLT_MAX clamp");
  ExpectNear(static_cast<double>(flt), -30.0, "WebAudio FFT +FLT_MAX -> -30");
  Expect(prism_webaudio_clamp_fft_bin_db(std::numeric_limits<float>::infinity(),
                                         &flt),
         PRISM_ERR_INVALID_ARG, "WebAudio FFT rejects +Inf");
  Expect(prism_webaudio_clamp_fft_bin_db(
             -std::numeric_limits<float>::infinity(), &flt),
         PRISM_ERR_INVALID_ARG, "WebAudio FFT rejects -Inf");

  // Canvas text metrics clamp [-65536, 65536] and 0.25 px quantization.
  Expect(prism_canvas_clamp_text_metrics_px(1.26, &dbl), PRISM_OK,
         "canvas text metrics quantize");
  ExpectNear(dbl, 1.25, "canvas text metrics bucket");
  Expect(prism_canvas_clamp_text_metrics_px(-1.26, &dbl), PRISM_OK,
         "canvas text metrics negative quantize");
  ExpectNear(dbl, -1.25, "canvas text metrics negative bucket");
  Expect(prism_canvas_clamp_text_metrics_px(-0.05, &dbl), PRISM_OK,
         "canvas text metrics near-zero negative");
  ExpectNear(dbl, 0.0, "canvas text metrics rounds to zero");
  Check(!std::signbit(dbl), "canvas text metrics canonicalizes -0.0 to +0.0");
  Expect(prism_canvas_clamp_text_metrics_px(-1e9, &dbl), PRISM_OK,
         "canvas text metrics low clamp");
  ExpectNear(dbl, -65536.0, "canvas text metrics min");
  Expect(prism_canvas_clamp_text_metrics_px(1e9, &dbl), PRISM_OK,
         "canvas text metrics high clamp");
  ExpectNear(dbl, 65536.0, "canvas text metrics max");
  Expect(prism_canvas_clamp_text_metrics_px(
             std::numeric_limits<double>::infinity(), &dbl),
         PRISM_ERR_INVALID_ARG, "canvas text metrics rejects +Inf");
  Expect(prism_canvas_clamp_text_metrics_px(
             -std::numeric_limits<double>::infinity(), &dbl),
         PRISM_ERR_INVALID_ARG, "canvas text metrics rejects -Inf");
  Expect(prism_canvas_clamp_text_metrics_px(
             std::numeric_limits<double>::quiet_NaN(), &dbl),
         PRISM_ERR_INVALID_ARG, "canvas text metrics rejects NaN");

  // Timing clamp: 0.1 ms floor quantization.
  Expect(prism_timing_clamp_microseconds(0.0, &dbl), 1,
         "timing clamp zero");
  ExpectNear(dbl, 0.0, "timing clamp zero value");
  Expect(prism_timing_clamp_microseconds(0.09, &dbl), 1,
         "timing clamp sub-step");
  ExpectNear(dbl, 0.0, "timing clamp 0.09 -> 0.0");
  Expect(prism_timing_clamp_microseconds(12.3456, &dbl), 1,
         "timing clamp");
  ExpectNear(dbl, 12.3, "timing clamp 0.1ms floor");
  Expect(prism_timing_clamp_microseconds(-1.0, &dbl), PRISM_ERR_INVALID_ARG,
         "timing clamp rejects negative");
  Expect(prism_timing_clamp_microseconds(
             std::numeric_limits<double>::quiet_NaN(), &dbl),
         PRISM_ERR_INVALID_ARG, "timing clamp rejects NaN");
  Expect(prism_timing_clamp_microseconds(
             std::numeric_limits<double>::infinity(), &dbl),
         PRISM_ERR_INVALID_ARG, "timing clamp rejects +Inf");
  Expect(prism_timing_clamp_microseconds(std::numeric_limits<double>::max(),
                                         &dbl),
         PRISM_ERR_INVALID_ARG, "timing clamp rejects DBL_MAX overflow");

  // Overlay-backed clamp/quantize primitives: test low (0), mid, and extreme
  // high (UINT32_MAX / UINT64_MAX) for success, monotonicity, and idempotence.
  constexpr uint32_t kU32Max = std::numeric_limits<uint32_t>::max();
  constexpr uint64_t kU64Max = std::numeric_limits<uint64_t>::max();
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_storage_quantize_quota_mb(0u, &lo), PRISM_OK,
           "storage quota 0");
    Expect(prism_storage_quantize_quota_mb(1024u, &mid), PRISM_OK,
           "storage quota 1024");
    Expect(prism_storage_quantize_quota_mb(kU32Max, &hi), PRISM_OK,
           "storage quota UINT32_MAX");
    Expect(prism_storage_quantize_quota_mb(mid, &re), PRISM_OK,
           "storage quota requantize");
    Check(lo <= mid && mid <= hi && mid == re,
          "storage quota monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_ua_clamp_hardware_concurrency(0u, &lo), PRISM_OK,
           "hardware concurrency 0");
    Expect(prism_ua_clamp_hardware_concurrency(3u, &mid), PRISM_OK,
           "hardware concurrency 3");
    Expect(prism_ua_clamp_hardware_concurrency(kU32Max, &hi), PRISM_OK,
           "hardware concurrency UINT32_MAX");
    Expect(prism_ua_clamp_hardware_concurrency(mid, &re), PRISM_OK,
           "hardware concurrency reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "hardware concurrency monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_fonts_clamp_colr_palette_entries(0u, &lo), PRISM_OK,
           "COLR palette 0");
    Expect(prism_fonts_clamp_colr_palette_entries(300u, &mid), PRISM_OK,
           "COLR palette 300");
    Expect(prism_fonts_clamp_colr_palette_entries(kU32Max, &hi), PRISM_OK,
           "COLR palette UINT32_MAX");
    Expect(prism_fonts_clamp_colr_palette_entries(mid, &re), PRISM_OK,
           "COLR palette reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "COLR palette monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_webgl2_clamp_max_color_attachments(0u, &lo), PRISM_OK,
           "max color attachments 0");
    Expect(prism_webgl2_clamp_max_color_attachments(9u, &mid), PRISM_OK,
           "max color attachments 9");
    Expect(prism_webgl2_clamp_max_color_attachments(kU32Max, &hi), PRISM_OK,
           "max color attachments UINT32_MAX");
    Expect(prism_webgl2_clamp_max_color_attachments(mid, &re), PRISM_OK,
           "max color attachments reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "max color attachments monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_quic_clamp_ack_delay_exponent(0u, &lo), PRISM_OK,
           "QUIC ack delay exponent 0");
    Expect(prism_quic_clamp_ack_delay_exponent(99u, &mid), PRISM_OK,
           "QUIC ack delay exponent 99");
    Expect(prism_quic_clamp_ack_delay_exponent(kU32Max, &hi), PRISM_OK,
           "QUIC ack delay exponent UINT32_MAX");
    Expect(prism_quic_clamp_ack_delay_exponent(mid, &re), PRISM_OK,
           "QUIC ack delay exponent reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "QUIC ack delay exponent monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(0u, 32u, &lo),
           PRISM_OK, "WebGPU bind groups 0");
    Expect(
        prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(100u, 32u, &mid),
        PRISM_OK, "WebGPU bind groups 100");
    Expect(prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(
               kU32Max, kU32Max, &hi),
           PRISM_OK, "WebGPU bind groups UINT32_MAX");
    Expect(
        prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(mid, 32u, &re),
        PRISM_OK, "WebGPU bind groups reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "WebGPU bind groups monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_webgpu_clamp_sampler_max_anisotropy(0u, 16u, &lo), PRISM_OK,
           "sampler anisotropy 0");
    Expect(prism_webgpu_clamp_sampler_max_anisotropy(100u, 16u, &mid), PRISM_OK,
           "sampler anisotropy 100");
    Expect(prism_webgpu_clamp_sampler_max_anisotropy(kU32Max, kU32Max, &hi),
           PRISM_OK, "sampler anisotropy UINT32_MAX");
    Expect(prism_webgpu_clamp_sampler_max_anisotropy(mid, 16u, &re), PRISM_OK,
           "sampler anisotropy reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "sampler anisotropy monotonic and idempotent");
  }
  {
    uint64_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_tls_clamp_key_update_record_cadence(0ULL, &lo), PRISM_OK,
           "TLS key-update cadence 0");
    Expect(prism_tls_clamp_key_update_record_cadence(123456ULL, &mid), PRISM_OK,
           "TLS key-update cadence 123456");
    Expect(prism_tls_clamp_key_update_record_cadence(kU64Max, &hi), PRISM_OK,
           "TLS key-update cadence UINT64_MAX");
    Expect(prism_tls_clamp_key_update_record_cadence(mid, &re), PRISM_OK,
           "TLS key-update cadence reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "TLS key-update cadence monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_webgpu_clamp_storage_buffer_alignment(0u, 256u, &lo), PRISM_OK,
           "storage buffer alignment 0");
    Expect(prism_webgpu_clamp_storage_buffer_alignment(1u, 256u, &mid),
           PRISM_OK, "storage buffer alignment 1");
    Expect(prism_webgpu_clamp_storage_buffer_alignment(kU32Max, 256u, &hi),
           PRISM_OK, "storage buffer alignment UINT32_MAX");
    Expect(prism_webgpu_clamp_storage_buffer_alignment(mid, 256u, &re),
           PRISM_OK, "storage buffer alignment reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "storage buffer alignment monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_webgpu_clamp_vertex_buffer_array_stride(0u, 2048u, &lo),
           PRISM_OK, "vertex buffer stride 0");
    Expect(prism_webgpu_clamp_vertex_buffer_array_stride(100u, 2048u, &mid),
           PRISM_OK, "vertex buffer stride 100");
    Expect(prism_webgpu_clamp_vertex_buffer_array_stride(kU32Max, kU32Max, &hi),
           PRISM_OK, "vertex buffer stride UINT32_MAX");
    Expect(prism_webgpu_clamp_vertex_buffer_array_stride(mid, 2048u, &re),
           PRISM_OK, "vertex buffer stride reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "vertex buffer stride monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_quic_bucket_path_challenge_padding_bytes(0u, &lo), PRISM_OK,
           "QUIC path-challenge padding 0");
    Expect(prism_quic_bucket_path_challenge_padding_bytes(100u, &mid), PRISM_OK,
           "QUIC path-challenge padding 100");
    Expect(prism_quic_bucket_path_challenge_padding_bytes(kU32Max, &hi),
           PRISM_OK, "QUIC path-challenge padding UINT32_MAX");
    Expect(prism_quic_bucket_path_challenge_padding_bytes(mid, &re), PRISM_OK,
           "QUIC path-challenge padding rebucket");
    Check(lo <= mid && mid <= hi && mid == re,
          "QUIC path-challenge padding monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_webgl2_clamp_max_uniform_block_size_bytes(0u, 65536u, &lo),
           PRISM_OK, "uniform block size 0");
    Expect(prism_webgl2_clamp_max_uniform_block_size_bytes(1000u, 65536u, &mid),
           PRISM_OK, "uniform block size 1000");
    Expect(
        prism_webgl2_clamp_max_uniform_block_size_bytes(kU32Max, kU32Max, &hi),
        PRISM_OK, "uniform block size UINT32_MAX");
    Expect(prism_webgl2_clamp_max_uniform_block_size_bytes(mid, 65536u, &re),
           PRISM_OK, "uniform block size reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "uniform block size monotonic and idempotent");
  }
  {
    uint32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_wasm_clamp_multi_memory_count(0u, &lo), PRISM_OK,
           "wasm multi-memory 0");
    Expect(prism_wasm_clamp_multi_memory_count(4u, &mid), PRISM_OK,
           "wasm multi-memory 4");
    Expect(prism_wasm_clamp_multi_memory_count(kU32Max, &hi), PRISM_OK,
           "wasm multi-memory UINT32_MAX");
    Expect(prism_wasm_clamp_multi_memory_count(mid, &re), PRISM_OK,
           "wasm multi-memory reclamp");
    Check(lo <= mid && mid <= hi && mid == re,
          "wasm multi-memory monotonic and idempotent");
  }
  {
    int32_t lo = 0, mid = 0, hi = 0, re = 0;
    Expect(prism_wasm_clamp_max_memory_pages(1, 16, &lo), PRISM_OK,
           "wasm max memory pages 1");
    Expect(prism_wasm_clamp_max_memory_pages(100, 16, &mid), PRISM_OK,
           "wasm max memory pages 100");
    Expect(prism_wasm_clamp_max_memory_pages(
               std::numeric_limits<int32_t>::max(), 16, &hi),
           PRISM_OK, "wasm max memory pages INT32_MAX");
    Expect(prism_wasm_clamp_max_memory_pages(mid, 16, &re), PRISM_OK,
           "wasm max memory pages reclamp");
    Check(lo > 0 && lo <= mid && mid <= hi && mid == re,
          "wasm max memory pages positive, monotonic, and idempotent");
    Expect(prism_wasm_clamp_max_memory_pages(-1, 16, &lo),
           PRISM_ERR_INVALID_ARG, "wasm rejects negative pages");
    Expect(prism_wasm_clamp_max_memory_pages(100, 0, &lo),
           PRISM_ERR_INVALID_ARG, "wasm rejects zero device memory");
    Expect(prism_wasm_clamp_max_memory_pages(100, -8, &lo),
           PRISM_ERR_INVALID_ARG, "wasm rejects negative device memory");
  }

  // Coarsening primitives with strict C-ABI negative/non-finite rejection.
  const double kNan = std::numeric_limits<double>::quiet_NaN();
  const double kInf = std::numeric_limits<double>::infinity();
  auto check_strict_double_coarsener = [&](int32_t (*fn)(double, double*),
                                           const char* name) {
    double z = -1.0;
    double v1 = -1.0;
    double v2 = -1.0;
    double big = -1.0;
    Expect(fn(0.0, &z), PRISM_OK, name);
    Check(std::isfinite(z) && z >= 0.0, name);
    Expect(fn(12.3, &v1), PRISM_OK, name);
    Check(std::isfinite(v1) && v1 >= 0.0, name);
    Expect(fn(v1, &v2), PRISM_OK, name);
    Check(v1 == v2, name);
    Expect(fn(1e6, &big), PRISM_OK, name);
    Check(std::isfinite(big) && big >= v1, name);
    Expect(fn(-0.1, &v1), PRISM_ERR_INVALID_ARG, name);
    Expect(fn(kNan, &v1), PRISM_ERR_INVALID_ARG, name);
    Expect(fn(kInf, &v1), PRISM_ERR_INVALID_ARG, name);
    Expect(fn(-kInf, &v1), PRISM_ERR_INVALID_ARG, name);
  };
  check_strict_double_coarsener(prism_timing_coarsen_intersection_ms,
                                "intersection coarsen edges");
  check_strict_double_coarsener(prism_timing_coarsen_loaf_ms,
                                "loaf coarsen edges");
  check_strict_double_coarsener(prism_timing_clamp_event_duration_ms,
                                "event duration clamp edges");
  check_strict_double_coarsener(prism_webrtc_coarsen_ice_rtt_ms,
                                "ICE RTT coarsen edges");
  check_strict_double_coarsener(prism_screen_quantize_resize_box,
                                "resize box quantize edges");
  check_strict_double_coarsener(prism_svg_quantize_path_length_px,
                                "SVG path length quantize edges");

  // Overlay-sanitized double coarseners/clamps: must always return PRISM_OK
  // with finite, non-negative, idempotent outputs even on out-of-range inputs.
  auto check_sanitizing_double_clamp = [&](int32_t (*fn)(double, double*),
                                           const char* name) {
    const std::array<double, 6> kInputs = {-100.0, 0.0, 7.7, 1e9, kNan, kInf};
    for (const double in : kInputs) {
      double out1 = -1.0;
      double out2 = -1.0;
      Expect(fn(in, &out1), PRISM_OK, name);
      Check(std::isfinite(out1) && out1 >= 0.0, name);
      Expect(fn(out1, &out2), PRISM_OK, name);
      Check(out1 == out2, name);
    }
  };
  check_sanitizing_double_clamp(prism_webrtc_coarsen_ice_pair_jitter_ms,
                                "ICE pair jitter coarsen edges");
  check_sanitizing_double_clamp(prism_canvas_clamp_shadow_blur_radius_px,
                                "shadow blur radius clamp edges");
  check_sanitizing_double_clamp(prism_timing_coarsen_element_render_time_ms,
                                "element render time coarsen edges");

  // Pointer-lock delta coarsening: positive, negative, zero, non-finite.
  {
    double dx = 0.0;
    double dy = 0.0;
    Expect(prism_pointer_lock_coarsen_delta(1.234, 5.678, &dx, &dy), 1,
           "pointer lock delta coarsen");
    Check(std::isfinite(dx) && std::isfinite(dy),
          "pointer lock delta is finite");
    ExpectNear(dx, 1.0, "pointer lock dx coarsened to 0.5 px grid");
    ExpectNear(dy, 5.5, "pointer lock dy coarsened to 0.5 px grid");

    Expect(prism_pointer_lock_coarsen_delta(0.0, 0.0, &dx, &dy), 1,
           "pointer lock zero delta");
    ExpectNear(dx, 0.0, "pointer lock zero dx");
    ExpectNear(dy, 0.0, "pointer lock zero dy");

    Expect(prism_pointer_lock_coarsen_delta(-1.234, -5.678, &dx, &dy), 1,
           "pointer lock negative delta");
    Check(std::isfinite(dx) && std::isfinite(dy) && dx <= 0.0 && dy <= 0.0,
          "pointer lock negative delta preserves sign");

    Expect(prism_pointer_lock_coarsen_delta(kNan, 1.0, &dx, &dy),
           PRISM_ERR_INVALID_ARG, "pointer lock rejects NaN dx");
    Expect(prism_pointer_lock_coarsen_delta(1.0, kInf, &dx, &dy),
           PRISM_ERR_INVALID_ARG, "pointer lock rejects +Inf dy");
    Expect(prism_pointer_lock_coarsen_delta(1.0, 1.0, &dx, nullptr),
           PRISM_ERR_INVALID_ARG, "pointer lock null dy");
  }
}

void TestNullAndEmptyStringSafety() {
  double d = 0.0;
  float f = 0.0f;
  int32_t i = 0;
  uint32_t u = 0;
  uint64_t q = 0;

  // Biometrics null buffer checks.
  Check(prism_biometrics_generate_trajectory(1, 0, 0, 1, 1, 1.0, nullptr, 0) >
            0,
        "biometrics size query returns a positive length");
  Expect(prism_biometrics_generate_trajectory(1, 0, 0, 1, 1, 1.0, nullptr, 16),
         PRISM_ERR_INVALID_ARG, "biometrics null buffer with capacity");

  // Multi-string functions: every parameter position tested for both nullptr
  // and empty string "".
  Expect(prism_autofill_check_scope(nullptr, "https://a.example", "b",
                                    "https://b.example"),
         PRISM_ERR_INVALID_ARG, "autofill null profile_a");
  Expect(prism_autofill_check_scope("a", nullptr, "b", "https://b.example"),
         PRISM_ERR_INVALID_ARG, "autofill null origin_a");
  Expect(prism_autofill_check_scope("a", "https://a.example", nullptr,
                                    "https://b.example"),
         PRISM_ERR_INVALID_ARG, "autofill null profile_b");
  Expect(prism_autofill_check_scope("a", "https://a.example", "b", nullptr),
         PRISM_ERR_INVALID_ARG, "autofill null origin_b");
  Expect(prism_autofill_check_scope("", "https://a.example", "b",
                                    "https://b.example"),
         PRISM_ERR_INVALID_ARG, "autofill empty profile_a");
  Expect(prism_autofill_check_scope("a", "", "b", "https://b.example"),
         PRISM_ERR_INVALID_ARG, "autofill empty origin_a");
  Expect(prism_autofill_check_scope("a", "https://a.example", "",
                                    "https://b.example"),
         PRISM_ERR_INVALID_ARG, "autofill empty profile_b");
  Expect(prism_autofill_check_scope("a", "https://a.example", "b", ""),
         PRISM_ERR_INVALID_ARG, "autofill empty origin_b");

  Expect(prism_webauthn_test_isolation(nullptr, "rp", "attacker"),
         PRISM_ERR_INVALID_ARG, "webauthn null profile");
  Expect(prism_webauthn_test_isolation("prof", nullptr, "attacker"),
         PRISM_ERR_INVALID_ARG, "webauthn null rp_id");
  Expect(prism_webauthn_test_isolation("prof", "rp", nullptr),
         PRISM_ERR_INVALID_ARG, "webauthn null attacker");
  Expect(prism_webauthn_test_isolation("", "rp", "attacker"),
         PRISM_ERR_INVALID_ARG, "webauthn empty profile");
  Expect(prism_webauthn_test_isolation("prof", "", "attacker"),
         PRISM_ERR_INVALID_ARG, "webauthn empty rp_id");
  Expect(prism_webauthn_test_isolation("prof", "rp", ""),
         PRISM_ERR_INVALID_ARG, "webauthn empty attacker");

  Expect(prism_hardware_bus_is_blocked(nullptr), PRISM_ERR_INVALID_ARG,
         "hardware bus null surface");
  Expect(prism_hardware_bus_is_blocked(""), PRISM_ERR_INVALID_ARG,
         "hardware bus empty surface");

  Expect(prism_tls_validate_ja4_profile(nullptr), PRISM_ERR_INVALID_ARG,
         "JA4 null OS");
  Expect(prism_tls_validate_ja4_profile(""), PRISM_ERR_INVALID_ARG,
         "JA4 empty OS");

  Expect(prism_audio_verify_determinism(1, 0), PRISM_ERR_INVALID_ARG,
         "audio zero rate");

  Expect(prism_fonts_verify_os_allowlist(nullptr, "Segoe UI"),
         PRISM_ERR_INVALID_ARG, "fonts null OS");
  Expect(prism_fonts_verify_os_allowlist("windows", nullptr),
         PRISM_ERR_INVALID_ARG, "fonts null font");
  Expect(prism_fonts_verify_os_allowlist("", "Segoe UI"),
         PRISM_ERR_INVALID_ARG, "fonts empty OS");
  Expect(prism_fonts_verify_os_allowlist("windows", ""),
         PRISM_ERR_INVALID_ARG, "fonts empty font");

  Expect(prism_rects_verify_determinism(1, 0.0, 1.0), PRISM_ERR_INVALID_ARG,
         "rects zero width");

  Expect(prism_webrtc_check_policy(nullptr), PRISM_ERR_INVALID_ARG,
         "webrtc null policy");
  Expect(prism_webrtc_check_policy(""), PRISM_ERR_INVALID_ARG,
         "webrtc empty policy");

  Expect(prism_timezone_validate_iana(nullptr), PRISM_ERR_INVALID_ARG,
         "timezone null");
  Expect(prism_timezone_validate_iana(""), PRISM_ERR_INVALID_ARG,
         "timezone empty");

  Expect(prism_screen_validate_geometry(0, 1080, 1.0), PRISM_ERR_INVALID_ARG,
         "screen zero width");

  Expect(prism_webgl_validate_pair(nullptr, "x"), PRISM_ERR_INVALID_ARG,
         "webgl null OS");
  Expect(prism_webgl_validate_pair("windows", nullptr), PRISM_ERR_INVALID_ARG,
         "webgl null renderer");
  Expect(prism_webgl_validate_pair("", "x"), PRISM_ERR_INVALID_ARG,
         "webgl empty OS");
  Expect(prism_webgl_validate_pair("windows", ""), PRISM_ERR_INVALID_ARG,
         "webgl empty renderer");

  Expect(prism_ua_validate_coherence(nullptr, "x"), PRISM_ERR_INVALID_ARG,
         "ua null OS");
  Expect(prism_ua_validate_coherence("windows", nullptr), PRISM_ERR_INVALID_ARG,
         "ua null user_agent");
  Expect(prism_ua_validate_coherence("", "x"), PRISM_ERR_INVALID_ARG,
         "ua empty OS");
  Expect(prism_ua_validate_coherence("windows", ""), PRISM_ERR_INVALID_ARG,
         "ua empty user_agent");

  Expect(prism_storage_validate_quota_tier(0, 1ULL), PRISM_ERR_INVALID_ARG,
         "storage zero memory");
  Expect(prism_timing_clamp_microseconds(1.0, nullptr), PRISM_ERR_INVALID_ARG,
         "timing null out");

  Expect(prism_webgpu_validate_shader_tier(nullptr, 32),
         PRISM_ERR_INVALID_ARG, "webgpu null vendor");
  Expect(prism_webgpu_validate_shader_tier("", 32),
         PRISM_ERR_INVALID_ARG, "webgpu empty vendor");

  Expect(prism_intl_validate_locale_coherence(nullptr, "America/New_York"),
         PRISM_ERR_INVALID_ARG, "intl null locale");
  Expect(prism_intl_validate_locale_coherence("en-US", nullptr),
         PRISM_ERR_INVALID_ARG, "intl null timezone");
  Expect(prism_intl_validate_locale_coherence("", "America/New_York"),
         PRISM_ERR_INVALID_ARG, "intl empty locale");
  Expect(prism_intl_validate_locale_coherence("en-US", ""),
         PRISM_ERR_INVALID_ARG, "intl empty timezone");

  Expect(prism_screen_quantize_letterbox(0, 1, &i, &i),
         PRISM_ERR_INVALID_ARG, "letterbox zero width");
  Expect(prism_screen_quantize_letterbox(1, 1, nullptr, &i),
         PRISM_ERR_INVALID_ARG, "letterbox null width out");
  Expect(prism_webrtc_validate_sctp_profile(0, 1), PRISM_ERR_INVALID_ARG,
         "sctp zero message size");

  Expect(prism_tls_verify_ticket_partition(nullptr, "a", "b", "c"),
         PRISM_ERR_INVALID_ARG, "ticket partition null profile_a");
  Expect(prism_tls_verify_ticket_partition("a", nullptr, "b", "c"),
         PRISM_ERR_INVALID_ARG, "ticket partition null top_site_a");
  Expect(prism_tls_verify_ticket_partition("a", "b", nullptr, "c"),
         PRISM_ERR_INVALID_ARG, "ticket partition null profile_b");
  Expect(prism_tls_verify_ticket_partition("a", "b", "c", nullptr),
         PRISM_ERR_INVALID_ARG, "ticket partition null top_site_b");
  Expect(prism_tls_verify_ticket_partition("", "a", "b", "c"),
         PRISM_ERR_INVALID_ARG, "ticket partition empty profile_a");
  Expect(prism_tls_verify_ticket_partition("a", "", "b", "c"),
         PRISM_ERR_INVALID_ARG, "ticket partition empty top_site_a");
  Expect(prism_tls_verify_ticket_partition("a", "b", "", "c"),
         PRISM_ERR_INVALID_ARG, "ticket partition empty profile_b");
  Expect(prism_tls_verify_ticket_partition("a", "b", "c", ""),
         PRISM_ERR_INVALID_ARG, "ticket partition empty top_site_b");

  Expect(prism_webtransport_clamp_mtu(0, &i), PRISM_ERR_INVALID_ARG,
         "webtransport zero MTU");
  Expect(prism_webtransport_clamp_mtu(1200, nullptr), PRISM_ERR_INVALID_ARG,
         "webtransport null out");

  Expect(prism_storage_verify_broadcast_scope(nullptr, "a", "b", "c"),
         PRISM_ERR_INVALID_ARG, "broadcast scope null profile_a");
  Expect(prism_storage_verify_broadcast_scope("a", nullptr, "b", "c"),
         PRISM_ERR_INVALID_ARG, "broadcast scope null top_site_a");
  Expect(prism_storage_verify_broadcast_scope("a", "b", nullptr, "c"),
         PRISM_ERR_INVALID_ARG, "broadcast scope null profile_b");
  Expect(prism_storage_verify_broadcast_scope("a", "b", "c", nullptr),
         PRISM_ERR_INVALID_ARG, "broadcast scope null top_site_b");
  Expect(prism_storage_verify_broadcast_scope("", "a", "b", "c"),
         PRISM_ERR_INVALID_ARG, "broadcast scope empty profile_a");
  Expect(prism_storage_verify_broadcast_scope("a", "", "b", "c"),
         PRISM_ERR_INVALID_ARG, "broadcast scope empty top_site_a");
  Expect(prism_storage_verify_broadcast_scope("a", "b", "", "c"),
         PRISM_ERR_INVALID_ARG, "broadcast scope empty profile_b");
  Expect(prism_storage_verify_broadcast_scope("a", "b", "c", ""),
         PRISM_ERR_INVALID_ARG, "broadcast scope empty top_site_b");

  Expect(prism_canvas_validate_color_space(nullptr, "srgb"),
         PRISM_ERR_INVALID_ARG, "canvas color null OS");
  Expect(prism_canvas_validate_color_space("windows", nullptr),
         PRISM_ERR_INVALID_ARG, "canvas color null color_space");
  Expect(prism_canvas_validate_color_space("", "srgb"),
         PRISM_ERR_INVALID_ARG, "canvas color empty OS");
  Expect(prism_canvas_validate_color_space("windows", ""),
         PRISM_ERR_INVALID_ARG, "canvas color empty color_space");

  Expect(prism_pointer_lock_coarsen_delta(1.0, 1.0, nullptr, &d),
         PRISM_ERR_INVALID_ARG, "pointer lock null dx");

  Expect(prism_tls_validate_alpn_order(nullptr), PRISM_ERR_INVALID_ARG,
         "alpn null");
  Expect(prism_tls_validate_alpn_order(""), PRISM_ERR_INVALID_ARG,
         "alpn empty");

  Expect(prism_wasm_clamp_max_memory_pages(0, 16, &i),
         PRISM_ERR_INVALID_ARG, "wasm zero pages");
  Expect(prism_wasm_clamp_max_memory_pages(1, 16, nullptr),
         PRISM_ERR_INVALID_ARG, "wasm null pages out");

  Expect(prism_fonts_verify_bundled_visibility(nullptr, "Segoe UI"),
         PRISM_ERR_INVALID_ARG, "bundled visibility null OS");
  Expect(prism_fonts_verify_bundled_visibility("windows", nullptr),
         PRISM_ERR_INVALID_ARG, "bundled visibility null font");
  Expect(prism_fonts_verify_bundled_visibility("", "Segoe UI"),
         PRISM_ERR_INVALID_ARG, "bundled visibility empty OS");
  Expect(prism_fonts_verify_bundled_visibility("windows", ""),
         PRISM_ERR_INVALID_ARG, "bundled visibility empty font");

  Expect(prism_timing_coarsen_intersection_ms(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "intersection null out");

  Expect(prism_http2_validate_settings_order(nullptr), PRISM_ERR_INVALID_ARG,
         "http2 null");
  Expect(prism_http2_validate_settings_order(""), PRISM_ERR_INVALID_ARG,
         "http2 empty");

  Expect(prism_screen_quantize_resize_box(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "resize box null out");
  Expect(prism_screen_quantize_resize_box(-1.0, &d), PRISM_ERR_INVALID_ARG,
         "resize box negative");

  Expect(prism_tls_validate_key_share_groups(nullptr), PRISM_ERR_INVALID_ARG,
         "key share null");
  Expect(prism_tls_validate_key_share_groups(""), PRISM_ERR_INVALID_ARG,
         "key share empty");

  Expect(prism_timing_clamp_event_duration_ms(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "event duration null out");

  Expect(prism_tls_validate_sigalgs_order(nullptr), PRISM_ERR_INVALID_ARG,
         "sigalgs null");
  Expect(prism_tls_validate_sigalgs_order(""), PRISM_ERR_INVALID_ARG,
         "sigalgs empty");

  Expect(prism_timing_coarsen_loaf_ms(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "loaf null out");
  Expect(prism_quic_clamp_datagram_frame_size(-1, &i),
         PRISM_ERR_INVALID_ARG, "datagram frame negative");
  Expect(prism_quic_clamp_datagram_frame_size(1, nullptr),
         PRISM_ERR_INVALID_ARG, "datagram frame null out");
  Expect(prism_svg_quantize_path_length_px(-1.0, &d), PRISM_ERR_INVALID_ARG,
         "svg negative");
  Expect(prism_svg_quantize_path_length_px(1.0, nullptr), PRISM_ERR_INVALID_ARG,
         "svg null out");
  Expect(prism_tls_clamp_record_size_limit(1, nullptr), PRISM_ERR_INVALID_ARG,
         "record size null out");
  Expect(prism_webrtc_coarsen_ice_rtt_ms(1.0, nullptr), PRISM_ERR_INVALID_ARG,
         "ice rtt null out");

  Expect(prism_tls_validate_cert_compression_algs(nullptr),
         PRISM_ERR_INVALID_ARG, "cert compression null");
  Expect(prism_tls_validate_cert_compression_algs(""),
         PRISM_ERR_INVALID_ARG, "cert compression empty");

  Expect(prism_webaudio_clamp_fft_bin_db(1.0f, nullptr), PRISM_ERR_INVALID_ARG,
         "fft db null out");
  Expect(prism_webaudio_clamp_fft_bin_db(
             std::numeric_limits<float>::quiet_NaN(), &f),
         PRISM_ERR_INVALID_ARG, "fft db NaN");

  Expect(prism_quic_validate_transport_params_order(nullptr),
         PRISM_ERR_INVALID_ARG, "quic params null");
  Expect(prism_quic_validate_transport_params_order(""),
         PRISM_ERR_INVALID_ARG, "quic params empty");

  Expect(prism_canvas_clamp_text_metrics_px(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "text metrics null out");
  Expect(prism_http3_validate_qpack_table_cap(1, nullptr),
         PRISM_ERR_INVALID_ARG, "qpack null out");
  Expect(prism_webgl2_clamp_uniform_vectors(1, 1, nullptr),
         PRISM_ERR_INVALID_ARG, "uniform vectors null out");
  Expect(prism_storage_quantize_quota_mb(1, nullptr), PRISM_ERR_INVALID_ARG,
         "storage quantize null out");
  Expect(prism_webgpu_clamp_workgroup_storage_bytes(1, 1, nullptr),
         PRISM_ERR_INVALID_ARG, "workgroup storage null out");
  Expect(prism_ua_clamp_hardware_concurrency(1, nullptr),
         PRISM_ERR_INVALID_ARG, "hardware concurrency null out");
  Expect(prism_webgpu_clamp_storage_buffer_alignment(1, 1, nullptr),
         PRISM_ERR_INVALID_ARG, "storage alignment null out");
  Expect(prism_fonts_clamp_colr_palette_entries(1, nullptr),
         PRISM_ERR_INVALID_ARG, "colr palette null out");
  Expect(prism_webgl2_clamp_max_color_attachments(1, nullptr),
         PRISM_ERR_INVALID_ARG, "color attachments null out");
  Expect(prism_quic_clamp_ack_delay_exponent(1, nullptr),
         PRISM_ERR_INVALID_ARG, "ack delay null out");
  Expect(prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(1, 1, nullptr),
         PRISM_ERR_INVALID_ARG, "bind groups null out");
  Expect(prism_webrtc_coarsen_ice_pair_jitter_ms(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "ice jitter null out");
  Expect(prism_webgpu_clamp_sampler_max_anisotropy(1, 1, nullptr),
         PRISM_ERR_INVALID_ARG, "anisotropy null out");
  Expect(prism_tls_clamp_key_update_record_cadence(1, nullptr),
         PRISM_ERR_INVALID_ARG, "key update cadence null out");
  Expect(prism_canvas_clamp_shadow_blur_radius_px(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "shadow blur null out");
  Expect(prism_timing_coarsen_element_render_time_ms(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "element render null out");
  Expect(prism_webgpu_clamp_vertex_buffer_array_stride(1, 1, nullptr),
         PRISM_ERR_INVALID_ARG, "vertex stride null out");
  Expect(prism_quic_bucket_path_challenge_padding_bytes(1, nullptr),
         PRISM_ERR_INVALID_ARG, "path challenge null out");
  Expect(prism_webgl2_clamp_max_uniform_block_size_bytes(1, 1, nullptr),
         PRISM_ERR_INVALID_ARG, "uniform block null out");
  Expect(prism_wasm_clamp_multi_memory_count(1, nullptr),
         PRISM_ERR_INVALID_ARG, "multi memory null out");

  // Out-parameter scratch values are touched above; mark them as used.
  (void)i;
  (void)u;
  (void)q;
}

void TestWebGlAliasedRangeRejection() {
  const auto has_diag_code = [](const prism::webgl::CoherenceResult& res,
                                const char* code) {
    for (const auto& d : res.diagnostics) {
      if (d.code == code) {
        return true;
      }
    }
    return false;
  };

  const auto win_opt = prism::webgl::SynthesizeWebGlProfile(
      prism::webgl::TargetOs::kWindows,
      prism::webgl::GpuPreset::kNvidiaRtx4070);
  Check(win_opt.has_value(), "synthesize Windows NVIDIA WebGL profile");
  if (!win_opt.has_value()) {
    return;
  }

  const auto baseline = prism::webgl::VerifyWebGlCoherence(
      prism::webgl::TargetOs::kWindows, *win_opt);
  Check(baseline.ok, "baseline Windows WebGL profile must be coherent");

  // Valid degenerate positive range [1.0, 1.0] must be accepted.
  {
    auto p = *win_opt;
    p.limits.aliased_line_width_range = {1.0f, 1.0f};
    p.limits.aliased_point_size_range = {1.0f, 1.0f};
    const auto res = prism::webgl::VerifyWebGlCoherence(
        prism::webgl::TargetOs::kWindows, p);
    Check(res.ok, "WebGL equal positive aliased ranges accepted");
  }

  const float kNan = std::numeric_limits<float>::quiet_NaN();
  const float kInf = std::numeric_limits<float>::infinity();
  const std::array<std::array<float, 2>, 12> kInvalidRanges = {{
      {kNan, 1.0f},
      {1.0f, kNan},
      {kNan, kNan},
      {kInf, kInf},
      {1.0f, kInf},
      {-kInf, 1.0f},
      {-kInf, kInf},
      {2.0f, 1.0f},
      {1024.0f, 1.0f},
      {0.0f, 1.0f},
      {-1.0f, 1.0f},
      {-2.0f, -1.0f},
  }};

  for (const auto& bad : kInvalidRanges) {
    auto line_bad = *win_opt;
    line_bad.limits.aliased_line_width_range = bad;
    const auto line_res = prism::webgl::VerifyWebGlCoherence(
        prism::webgl::TargetOs::kWindows, line_bad);
    Check(!line_res.ok,
          "WebGL rejects NaN/Inf/inverted/non-positive aliased_line_width_range");
    Check(has_diag_code(line_res, "INVALID_WEBGL_ALIASED_RANGE"),
          "WebGL reports INVALID_WEBGL_ALIASED_RANGE for line width");

    auto point_bad = *win_opt;
    point_bad.limits.aliased_point_size_range = bad;
    const auto point_res = prism::webgl::VerifyWebGlCoherence(
        prism::webgl::TargetOs::kWindows, point_bad);
    Check(!point_res.ok,
          "WebGL rejects NaN/Inf/inverted/non-positive aliased_point_size_range");
    Check(has_diag_code(point_res, "INVALID_WEBGL_ALIASED_RANGE"),
          "WebGL reports INVALID_WEBGL_ALIASED_RANGE for point size");
  }

  // Also verify macOS Metal preset rejects inverted/NaN/Inf aliased ranges.
  const auto mac_opt = prism::webgl::SynthesizeWebGlProfile(
      prism::webgl::TargetOs::kMacOs, prism::webgl::GpuPreset::kAppleM3);
  Check(mac_opt.has_value(), "synthesize macOS Apple M3 WebGL profile");
  if (mac_opt.has_value()) {
    auto p = *mac_opt;
    p.limits.aliased_point_size_range = {64.0f, 1.0f};
    const auto res = prism::webgl::VerifyWebGlCoherence(
        prism::webgl::TargetOs::kMacOs, p);
    Check(!res.ok && has_diag_code(res, "INVALID_WEBGL_ALIASED_RANGE"),
          "macOS WebGL rejects inverted aliased_point_size_range");
  }
}

void TestOversizedCabiStringRejection() {
  const std::string exact_4096(4096u, 'x');
  const std::string over_4097(4097u, 'a');
  const std::string over_8192(8192u, 'z');

  // Exact 4096-byte strings pass ValidateBoundedCString (not INVALID_ARG).
  Expect(prism_hardware_bus_is_blocked(exact_4096.c_str()), 1,
         "hardware bus accepts 4096-byte string as unknown-blocked");
  Expect(prism_tls_validate_ja4_profile(exact_4096.c_str()), 0,
         "JA4 evaluates 4096-byte string without INVALID_ARG");
  Expect(prism_tls_validate_alpn_order(exact_4096.c_str()), 0,
         "ALPN evaluates 4096-byte string without INVALID_ARG");
  Expect(prism_http2_validate_settings_order(exact_4096.c_str()), 0,
         "HTTP/2 SETTINGS evaluates 4096-byte string without INVALID_ARG");

  // Oversized (>4096 byte) strings must return PRISM_ERR_INVALID_ARG across
  // every string-accepting C-ABI entry point and parameter position.
  for (const std::string* bad_ptr : {&over_4097, &over_8192}) {
    const char* bad = bad_ptr->c_str();
    Expect(prism_hardware_bus_is_blocked(bad), PRISM_ERR_INVALID_ARG,
           "hardware bus rejects >4096 string");
    Expect(prism_tls_validate_ja4_profile(bad), PRISM_ERR_INVALID_ARG,
           "JA4 rejects >4096 string");
    Expect(prism_webrtc_check_policy(bad), PRISM_ERR_INVALID_ARG,
           "webrtc policy rejects >4096 string");
    Expect(prism_timezone_validate_iana(bad), PRISM_ERR_INVALID_ARG,
           "timezone rejects >4096 string");
    Expect(prism_tls_validate_alpn_order(bad), PRISM_ERR_INVALID_ARG,
           "ALPN rejects >4096 string");
    Expect(prism_http2_validate_settings_order(bad), PRISM_ERR_INVALID_ARG,
           "HTTP/2 SETTINGS rejects >4096 string");
    Expect(prism_tls_validate_key_share_groups(bad), PRISM_ERR_INVALID_ARG,
           "key-share groups rejects >4096 string");
    Expect(prism_tls_validate_sigalgs_order(bad), PRISM_ERR_INVALID_ARG,
           "sigalgs rejects >4096 string");
    Expect(prism_tls_validate_cert_compression_algs(bad), PRISM_ERR_INVALID_ARG,
           "cert-compression rejects >4096 string");
    Expect(prism_quic_validate_transport_params_order(bad),
           PRISM_ERR_INVALID_ARG, "QUIC transport params rejects >4096 string");
    Expect(prism_webgpu_validate_shader_tier(bad, 32), PRISM_ERR_INVALID_ARG,
           "WebGPU shader tier rejects >4096 vendor");

    Expect(prism_webgl_validate_pair(bad, "ANGLE (NVIDIA, Direct3D11)"),
           PRISM_ERR_INVALID_ARG, "WebGL pair rejects >4096 OS");
    Expect(prism_webgl_validate_pair("windows", bad), PRISM_ERR_INVALID_ARG,
           "WebGL pair rejects >4096 renderer");

    Expect(prism_ua_validate_coherence(bad, "Mozilla/5.0"),
           PRISM_ERR_INVALID_ARG, "UA coherence rejects >4096 OS");
    Expect(prism_ua_validate_coherence("windows", bad), PRISM_ERR_INVALID_ARG,
           "UA coherence rejects >4096 user_agent");

    Expect(prism_fonts_verify_os_allowlist(bad, "Segoe UI"),
           PRISM_ERR_INVALID_ARG, "fonts allowlist rejects >4096 OS");
    Expect(prism_fonts_verify_os_allowlist("windows", bad),
           PRISM_ERR_INVALID_ARG, "fonts allowlist rejects >4096 font");
    Expect(prism_fonts_verify_bundled_visibility(bad, "Segoe UI"),
           PRISM_ERR_INVALID_ARG, "fonts bundled rejects >4096 OS");
    Expect(prism_fonts_verify_bundled_visibility("windows", bad),
           PRISM_ERR_INVALID_ARG, "fonts bundled rejects >4096 font");

    Expect(prism_canvas_validate_color_space(bad, "srgb"),
           PRISM_ERR_INVALID_ARG, "canvas color space rejects >4096 OS");
    Expect(prism_canvas_validate_color_space("windows", bad),
           PRISM_ERR_INVALID_ARG,
           "canvas color space rejects >4096 color_space");

    Expect(prism_intl_validate_locale_coherence(bad, "America/New_York"),
           PRISM_ERR_INVALID_ARG, "intl coherence rejects >4096 locale");
    Expect(prism_intl_validate_locale_coherence("en-US", bad),
           PRISM_ERR_INVALID_ARG, "intl coherence rejects >4096 timezone");

    Expect(prism_autofill_check_scope(bad, "https://a.example", "prof-a",
                                      "https://a.example"),
           PRISM_ERR_INVALID_ARG, "autofill rejects >4096 profile_a");
    Expect(prism_autofill_check_scope("prof-a", bad, "prof-a",
                                      "https://a.example"),
           PRISM_ERR_INVALID_ARG, "autofill rejects >4096 origin_a");
    Expect(prism_autofill_check_scope("prof-a", "https://a.example", bad,
                                      "https://a.example"),
           PRISM_ERR_INVALID_ARG, "autofill rejects >4096 profile_b");
    Expect(prism_autofill_check_scope("prof-a", "https://a.example", "prof-a",
                                      bad),
           PRISM_ERR_INVALID_ARG, "autofill rejects >4096 origin_b");

    Expect(prism_webauthn_test_isolation(bad, "bank.example", "prof-b"),
           PRISM_ERR_INVALID_ARG, "webauthn rejects >4096 profile_id");
    Expect(prism_webauthn_test_isolation("prof-a", bad, "prof-b"),
           PRISM_ERR_INVALID_ARG, "webauthn rejects >4096 rp_id");
    Expect(prism_webauthn_test_isolation("prof-a", "bank.example", bad),
           PRISM_ERR_INVALID_ARG, "webauthn rejects >4096 attacker_profile_id");

    Expect(prism_tls_verify_ticket_partition(bad, "https://a.example", "prof-a",
                                             "https://a.example"),
           PRISM_ERR_INVALID_ARG, "ticket partition rejects >4096 profile_a");
    Expect(prism_tls_verify_ticket_partition("prof-a", bad, "prof-a",
                                             "https://a.example"),
           PRISM_ERR_INVALID_ARG, "ticket partition rejects >4096 top_site_a");
    Expect(prism_tls_verify_ticket_partition("prof-a", "https://a.example", bad,
                                             "https://a.example"),
           PRISM_ERR_INVALID_ARG, "ticket partition rejects >4096 profile_b");
    Expect(prism_tls_verify_ticket_partition("prof-a", "https://a.example",
                                             "prof-a", bad),
           PRISM_ERR_INVALID_ARG, "ticket partition rejects >4096 top_site_b");

    Expect(prism_storage_verify_broadcast_scope(bad, "https://a.example",
                                                "prof-a", "https://a.example"),
           PRISM_ERR_INVALID_ARG, "broadcast scope rejects >4096 profile_a");
    Expect(prism_storage_verify_broadcast_scope("prof-a", bad, "prof-a",
                                                "https://a.example"),
           PRISM_ERR_INVALID_ARG, "broadcast scope rejects >4096 top_site_a");
    Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                                bad, "https://a.example"),
           PRISM_ERR_INVALID_ARG, "broadcast scope rejects >4096 profile_b");
    Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                                "prof-a", bad),
           PRISM_ERR_INVALID_ARG, "broadcast scope rejects >4096 top_site_b");
  }
}

void TestZeroLengthBufferHandling() {
  constexpr uint64_t kSeed = 0x505249534D0000A5ULL;

  // (nullptr, 0) is a valid size query.
  const int32_t needed = prism_biometrics_generate_trajectory(
      kSeed, 0.0, 0.0, 250.0, 180.0, 64.0, nullptr, 0u);
  Check(needed > 2, "zero-length size query returns positive required size");

  // (non_null, 0) must return PRISM_ERR_BUFFER_TOO_SMALL without writing.
  char sentinel = 'Z';
  Expect(prism_biometrics_generate_trajectory(
             kSeed, 0.0, 0.0, 250.0, 180.0, 64.0, &sentinel, 0u),
         PRISM_ERR_BUFFER_TOO_SMALL,
         "non-null zero-length buffer returns BUFFER_TOO_SMALL");
  Check(sentinel == 'Z',
        "non-null zero-length buffer must not be modified on error");

  // (non_null, 1) must also fail cleanly without touching the sentinel.
  Expect(prism_biometrics_generate_trajectory(
             kSeed, 0.0, 0.0, 250.0, 180.0, 64.0, &sentinel, 1u),
         PRISM_ERR_BUFFER_TOO_SMALL,
         "non-null 1-byte buffer returns BUFFER_TOO_SMALL");
  Check(sentinel == 'Z', "1-byte buffer must not be modified on error");

  // (nullptr, non_zero) must return PRISM_ERR_INVALID_ARG.
  Expect(prism_biometrics_generate_trajectory(
             kSeed, 0.0, 0.0, 250.0, 180.0, 64.0, nullptr, 1u),
         PRISM_ERR_INVALID_ARG, "nullptr with buf_len=1 returns INVALID_ARG");
  Expect(prism_biometrics_generate_trajectory(
             kSeed, 0.0, 0.0, 250.0, 180.0, 64.0, nullptr,
             static_cast<std::size_t>(needed)),
         PRISM_ERR_INVALID_ARG,
         "nullptr with exact needed buf_len returns INVALID_ARG");

  // Exact-fit minus 1 must preserve every sentinel byte.
  if (needed > 1) {
    std::string under_buf(static_cast<std::size_t>(needed - 1), 'Z');
    Expect(prism_biometrics_generate_trajectory(
               kSeed, 0.0, 0.0, 250.0, 180.0, 64.0, under_buf.data(),
               under_buf.size()),
           PRISM_ERR_BUFFER_TOO_SMALL,
           "needed-1 buffer returns BUFFER_TOO_SMALL");
    bool untouched = true;
    for (char c : under_buf) {
      if (c != 'Z') {
        untouched = false;
        break;
      }
    }
    Check(untouched, "needed-1 buffer must remain unmodified on error");
  }
}

void TestMultiThreadedCrossRealmDeterminism() {
  constexpr int kThreadCount = 8;
  constexpr int kRoundsPerThread = 64;
  constexpr std::array<uint64_t, 4> kRealmSeeds = {
      0x505249534D001001ULL,  // Main window realm
      0x505249534D002002ULL,  // Dedicated worker realm
      0x505249534D003003ULL,  // Shared worker realm
      0x505249534D004004ULL,  // Service worker realm
  };

  // Precompute reference trajectories for all 4 realms and verify unlinkability.
  std::array<std::string, kRealmSeeds.size()> ref_trajectories;
  for (std::size_t r = 0; r < kRealmSeeds.size(); ++r) {
    char buf[16384];
    const int32_t len = prism_biometrics_generate_trajectory(
        kRealmSeeds[r], 12.0, 24.0, 420.0, 310.0, 72.0, buf, sizeof(buf));
    Check(len > 0, "cross-realm reference trajectory must succeed");
    if (len > 0) {
      ref_trajectories[r].assign(buf, static_cast<std::size_t>(len));
    }
  }
  for (std::size_t a = 0; a < ref_trajectories.size(); ++a) {
    for (std::size_t b = a + 1; b < ref_trajectories.size(); ++b) {
      Check(ref_trajectories[a] != ref_trajectories[b],
            "distinct realm seeds must produce distinct trajectories");
    }
  }

  const auto ref_webgl = prism::webgl::SynthesizeWebGlProfile(
      prism::webgl::TargetOs::kWindows,
      prism::webgl::GpuPreset::kNvidiaRtx4070);
  Check(ref_webgl.has_value(), "reference WebGL profile for 8-thread check");
  const int32_t expected_tex_size =
      ref_webgl.has_value() ? ref_webgl->limits.max_texture_size : 0;

  std::atomic<int> ready{0};
  std::atomic<int> thread_failures{0};
  std::vector<std::thread> workers;
  workers.reserve(kThreadCount);

  for (int t = 0; t < kThreadCount; ++t) {
    workers.emplace_back([&, t]() {
      ready.fetch_add(1, std::memory_order_acq_rel);
      while (ready.load(std::memory_order_acquire) < kThreadCount) {
        std::this_thread::yield();
      }

      char buf[16384];
      for (int round = 0; round < kRoundsPerThread; ++round) {
        const std::size_t r =
            static_cast<std::size_t>(t + round) % kRealmSeeds.size();
        const uint64_t seed = kRealmSeeds[r];

        const int32_t len = prism_biometrics_generate_trajectory(
            seed, 12.0, 24.0, 420.0, 310.0, 72.0, buf, sizeof(buf));
        if (len <= 0 ||
            std::string_view(buf, static_cast<std::size_t>(len)) !=
                ref_trajectories[r]) {
          thread_failures.fetch_add(1, std::memory_order_relaxed);
        }

        if (prism_canvas_verify_determinism(seed, 32, 32) != 1 ||
            prism_audio_verify_determinism(seed, 48000) != 1 ||
            prism_rects_verify_determinism(seed, 640.0, 480.0) != 1) {
          thread_failures.fetch_add(1, std::memory_order_relaxed);
        }

        const auto prof = prism::webgl::SynthesizeWebGlProfile(
            prism::webgl::TargetOs::kWindows,
            prism::webgl::GpuPreset::kNvidiaRtx4070);
        if (!prof.has_value() ||
            prof->limits.max_texture_size != expected_tex_size ||
            !prism::webgl::VerifyWebGlCoherence(
                 prism::webgl::TargetOs::kWindows, *prof)
                 .ok) {
          thread_failures.fetch_add(1, std::memory_order_relaxed);
        }

        if (prism_tls_verify_ticket_partition(
                "realm-a", "https://a.example", "realm-b",
                "https://a.example") != 0 ||
            prism_storage_verify_broadcast_scope(
                "realm-a", "https://a.example", "realm-a",
                "https://a.example") != 1 ||
            prism_webauthn_test_isolation("realm-a", "bank.example",
                                          "realm-b") != 1) {
          thread_failures.fetch_add(1, std::memory_order_relaxed);
        }
      }
    });
  }

  for (auto& w : workers) {
    w.join();
  }
  Expect(thread_failures.load(std::memory_order_relaxed), 0,
         "8-thread cross-realm determinism must have zero failures");
}

}  // namespace

int main() {
  TestAbiSurface();
  TestDeterministicKernels();
  TestMultiSeedDeterminism();
  TestCoherenceValidators();
  TestWireOrderValidators();
  TestClampsAndQuantizers();
  TestNullAndEmptyStringSafety();
  TestWebGlAliasedRangeRejection();
  TestOversizedCabiStringRejection();
  TestZeroLengthBufferHandling();
  TestMultiThreadedCrossRealmDeterminism();

  if (g_failures != 0) {
    std::cerr << "CPP20_OVERLAY_MODULES_FAIL (" << g_failures
              << " assertion(s))\n";
    return 1;
  }
  std::cout << "CPP20_OVERLAY_MODULES_PASS (64-symbol C-ABI surface)\n";
  return 0;
}
