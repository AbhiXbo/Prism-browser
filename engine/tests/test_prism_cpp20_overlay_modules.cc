// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.88 — C++20 Overlay Module Functional Test Suite
//
// Exercises the full 64-symbol C-ABI surface of libprism_engine: deterministic
// farbling/detection kernels, OS-coherence validators, wire-order validators and
// every clamping/quantizing primitive. Every assertion is a hard invariant —
// no randomness, no tolerance for "sometimes green".

#include "prism_cabi.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>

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

void TestCoherenceValidators() {
  // WebGL unmasked-renderer / OS pairs.
  Expect(prism_webgl_validate_pair("windows", "ANGLE (NVIDIA, Direct3D11)"), 1,
         "windows + D3D11 renderer");
  Expect(prism_webgl_validate_pair("windows",
                                   "ANGLE Metal Renderer: Apple M3"),
         0, "windows + Metal renderer must be rejected");
  Expect(prism_webgl_validate_pair("macos",
                                   "ANGLE Metal Renderer: Apple M3"),
         1, "macos + Metal renderer");
  Expect(prism_webgl_validate_pair(
             "android",
             "ANGLE (Qualcomm, Adreno (TM) 750, OpenGL ES 3.2)"),
         1, "android + Adreno renderer");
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
  Expect(prism_ua_validate_coherence("windows", kWindowsUa), 1,
         "windows UA coherence");
  Expect(prism_ua_validate_coherence("macos", kMacUa), 1,
         "macos UA coherence");
  Expect(prism_ua_validate_coherence("linux", kLinuxUa), 1,
         "linux UA coherence");
  Expect(prism_ua_validate_coherence("windows", kLinuxUa), 0,
         "linux UA must not pass windows coherence");

  // TLS JA4 synthesis for every supported target OS.
  Expect(prism_tls_validate_ja4_profile("windows"), 1, "JA4 windows");
  Expect(prism_tls_validate_ja4_profile("macos"), 1, "JA4 macos");
  Expect(prism_tls_validate_ja4_profile("linux"), 1, "JA4 linux");
  Expect(prism_tls_validate_ja4_profile("android"), 1, "JA4 android");
  Expect(prism_tls_validate_ja4_profile("solaris"), 0, "JA4 unknown OS");
  Expect(prism_tls_validate_ja4_profile("WINDOWS"), 1,
         "JA4 is case-insensitive");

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

  // WebRTC non-proxied-UDP leak policy.
  Expect(prism_webrtc_check_policy("disable_non_proxied_udp"), 1,
         "disable_non_proxied_udp policy");
  Expect(prism_webrtc_check_policy("proxy_only"), 1, "proxy_only policy");
  Expect(prism_webrtc_check_policy("all"), 0, "'all' policy must be rejected");

  // Fonts allow-list + bundle visibility.
  Expect(prism_fonts_verify_os_allowlist("windows", "Segoe UI"), 1,
         "Segoe UI allowed on windows");
  Expect(prism_fonts_verify_os_allowlist("windows", "NotARealFontXYZ"), 0,
         "unknown font must be rejected");
  Expect(prism_fonts_verify_bundled_visibility("windows", "Segoe UI"), 1,
         "Segoe UI is visible in windows bundle");
  Expect(prism_fonts_verify_bundled_visibility("solaris", "Segoe UI"), 0,
         "unknown OS bundle is rejected");

  // Canvas color-space coherence.
  Expect(prism_canvas_validate_color_space("windows", "srgb"), 1,
         "windows srgb");
  Expect(prism_canvas_validate_color_space("windows", "display-p3"), 1,
         "windows display-p3");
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

  // Autofill origin-scope exact-match.
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example", "prof-a",
                                    "https://bank.example"),
         1, "identical autofill scope");
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example", "prof-a",
                                    "https://evil.example"),
         0, "different autofill origin");
  Expect(prism_autofill_check_scope("prof-a", "https://bank.example", "prof-b",
                                    "https://bank.example"),
         0, "different autofill profile");

  // WebAuthn cross-profile isolation.
  Expect(prism_webauthn_test_isolation("prof-a", "bank.example", "prof-b"), 1,
         "WebAuthn credential must be denied cross-profile");

  // Hardware bus surfaces are blocked under kBlockAll.
  Expect(prism_hardware_bus_is_blocked("webserial"), 1, "webserial blocked");
  Expect(prism_hardware_bus_is_blocked("webmidi"), 1, "webmidi blocked");
  Expect(prism_hardware_bus_is_blocked("webnfc"), 1, "webnfc blocked");
  Expect(prism_hardware_bus_is_blocked("webxr"), 1, "webxr blocked");

  // SCTP data-channel coherence.
  Expect(prism_webrtc_validate_sctp_profile(65536, 1024), 1,
         "valid SCTP profile");
  Expect(prism_webrtc_validate_sctp_profile(1024, 1024), 0,
         "SCTP message size below RFC floor");

  // TLS session-ticket / BroadcastChannel FPI partitioning.
  Expect(prism_tls_verify_ticket_partition("prof-a", "https://a.example",
                                           "prof-a", "https://a.example"),
         1, "same-profile same-site ticket partition");
  Expect(prism_tls_verify_ticket_partition("prof-a", "https://a.example",
                                           "prof-b", "https://a.example"),
         0, "cross-profile ticket partition must be rejected");
  Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                              "prof-a", "https://a.example"),
         1, "same-profile same-site broadcast scope");
  Expect(prism_storage_verify_broadcast_scope("prof-a", "https://a.example",
                                              "prof-b", "https://b.example"),
         0, "cross-profile broadcast scope must be rejected");

  // Screen geometry coherence.
  Expect(prism_screen_validate_geometry(1920, 1080, 1.25), 1,
         "1920x1080@1.25 screen geometry");
  Expect(prism_screen_validate_geometry(1920, 1080, 9.0), 0,
         "out-of-range DPR must be rejected");

  // Storage quota tier.
  Expect(prism_storage_validate_quota_tier(16, 2147483648ULL), 1,
         "16 GB / 2 GiB quota");
  Expect(prism_storage_validate_quota_tier(16, 1024ULL), 0,
         "tiny quota must be rejected");
  Expect(prism_storage_validate_quota_tier(0, 2147483648ULL),
         PRISM_ERR_INVALID_ARG, "zero device memory is invalid");
}

void TestWireOrderValidators() {
  // ALPN must be strictly h3 > h2 > http/1.1.
  Expect(prism_tls_validate_alpn_order("h3,h2,http/1.1"), 1,
         "canonical ALPN order");
  Expect(prism_tls_validate_alpn_order("h3, h2"), 1,
         "ALPN whitespace is trimmed");
  Expect(prism_tls_validate_alpn_order("h3,http/1.1"), 1,
         "two-entry ALPN order");
  Expect(prism_tls_validate_alpn_order("h2,h3"), 0,
         "descending ALPN order must be rejected");
  Expect(prism_tls_validate_alpn_order("h3,h3"), 0,
         "duplicate ALPN must be rejected");
  Expect(prism_tls_validate_alpn_order("h3,spdy/3"), 0,
         "unknown ALPN must be rejected");

  // HTTP/2 SETTINGS ids must be strictly ascending in 1..6.
  Expect(prism_http2_validate_settings_order("1,2,3,4,5,6"), 1,
         "ascending SETTINGS order");
  Expect(prism_http2_validate_settings_order("1,3,6"), 1,
         "sparse ascending SETTINGS order");
  Expect(prism_http2_validate_settings_order("2,1"), 0,
         "descending SETTINGS order must be rejected");
  Expect(prism_http2_validate_settings_order("1,1"), 0,
         "duplicate SETTINGS id must be rejected");
  Expect(prism_http2_validate_settings_order("7"), 0,
         "out-of-range SETTINGS id must be rejected");

  // TLS key-share groups: only the canonical Chromium sets are accepted.
  Expect(prism_tls_validate_key_share_groups("x25519"), 1,
         "single x25519 group");
  Expect(prism_tls_validate_key_share_groups("X25519MLKEM768,x25519"), 1,
         "post-quantum group set");
  Expect(prism_tls_validate_key_share_groups("x25519,secp256r1"), 1,
         "x25519+secp256r1 group set");
  Expect(
      prism_tls_validate_key_share_groups("x25519,secp256r1,secp384r1"), 1,
      "x25519+secp256r1+secp384r1 group set");
  Expect(prism_tls_validate_key_share_groups("secp256r1"), 0,
         "non-canonical single group must be rejected");
  Expect(prism_tls_validate_key_share_groups("x25519,x25519"), 0,
         "duplicate key-share group must be rejected");
  Expect(prism_tls_validate_key_share_groups("x25519,p256"), 0,
         "unknown key-share group must be rejected");

  // Signature algorithms must follow the canonical rank order.
  Expect(prism_tls_validate_sigalgs_order(
             "ecdsa_secp256r1_sha256,rsa_pss_rsae_sha256,rsa_pkcs1_sha256"),
         1, "canonical sigalgs order");
  Expect(prism_tls_validate_sigalgs_order(
             "rsa_pkcs1_sha256,ecdsa_secp256r1_sha256"),
         0, "descending sigalgs order must be rejected");
  Expect(prism_tls_validate_sigalgs_order("ed25519"), 0,
         "unknown sigalg must be rejected");

  // Certificate-compression algorithm lists.
  Expect(prism_tls_validate_cert_compression_algs("brotli,zlib,zstd"), 1,
         "canonical cert-compression list");
  Expect(prism_tls_validate_cert_compression_algs("zstd"), 1,
         "single cert-compression algorithm");
  Expect(prism_tls_validate_cert_compression_algs("brotli,brotli"), 0,
         "duplicate cert-compression algorithm must be rejected");
  Expect(prism_tls_validate_cert_compression_algs("gzip"), 0,
         "unknown cert-compression algorithm must be rejected");

  // QUIC transport parameters.
  Expect(prism_quic_validate_transport_params_order(
             "initial_max_data,max_idle_timeout"),
         1, "canonical QUIC transport params");
  Expect(prism_quic_validate_transport_params_order(
             "initial_max_data,initial_max_data"),
         0, "duplicate QUIC transport param must be rejected");
  Expect(prism_quic_validate_transport_params_order("bogus_param"), 0,
         "unknown QUIC transport param must be rejected");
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
  {
    int32_t out_w = 0;
    int32_t out_h = 0;
    Expect(prism_screen_quantize_letterbox(1920, 1080, &out_w, &out_h), 1,
           "letterbox quantize 1920x1080");
    Expect(out_w, 1800, "letterbox width bucket");
    Expect(out_h, 1000, "letterbox height bucket");
    Expect(prism_screen_quantize_letterbox(199, 99, &out_w, &out_h), 1,
           "letterbox minimum bucket");
    Expect(out_w, 200, "letterbox minimum width bucket");
    Expect(out_h, 100, "letterbox minimum height bucket");
  }

  // WebTransport MTU clamp [1200, 1452].
  Expect(prism_webtransport_clamp_mtu(1000, &i32), 1,
         "webtransport clamps low MTU");
  Expect(i32, 1200, "webtransport low MTU bucket");
  Expect(prism_webtransport_clamp_mtu(2000, &i32), 1,
         "webtransport clamps high MTU");
  Expect(i32, 1452, "webtransport high MTU bucket");
  Expect(prism_webtransport_clamp_mtu(0, &i32), PRISM_ERR_INVALID_ARG,
         "webtransport rejects zero MTU");

  // QUIC datagram frame size cap.
  Expect(prism_quic_clamp_datagram_frame_size(2000, &i32), PRISM_OK,
         "QUIC datagram frame clamp");
  Expect(i32, 1200, "QUIC datagram frame max");
  Expect(prism_quic_clamp_datagram_frame_size(-1, &i32),
         PRISM_ERR_INVALID_ARG, "QUIC datagram frame rejects negative");

  // TLS record-size limit clamp [64, 16385].
  Expect(prism_tls_clamp_record_size_limit(1, &u32), PRISM_OK,
         "TLS record size clamp low");
  Expect(static_cast<int32_t>(u32), 64, "TLS record size minimum");
  Expect(prism_tls_clamp_record_size_limit(1000000, &u32), PRISM_OK,
         "TLS record size clamp high");
  Expect(static_cast<int32_t>(u32), 16385, "TLS record size maximum");

  // QPACK table capability tiers.
  Expect(prism_http3_validate_qpack_table_cap(0, &u32), PRISM_OK,
         "QPACK zero cap");
  Expect(static_cast<int32_t>(u32), 0, "QPACK zero cap value");
  Expect(prism_http3_validate_qpack_table_cap(100, &u32), PRISM_OK,
         "QPACK mid tier");
  Expect(static_cast<int32_t>(u32), 4096, "QPACK mid tier value");
  Expect(prism_http3_validate_qpack_table_cap(5000, &u32), PRISM_OK,
         "QPACK max tier");
  Expect(static_cast<int32_t>(u32), 16384, "QPACK max tier value");

  // WebGL2 uniform-vector buckets {256, 512, 1024, 4096}.
  Expect(prism_webgl2_clamp_uniform_vectors(100, 4096, &u32), PRISM_OK,
         "WebGL2 uniform vectors low");
  Expect(static_cast<int32_t>(u32), 256, "WebGL2 uniform vectors low bucket");
  Expect(prism_webgl2_clamp_uniform_vectors(600, 4096, &u32), PRISM_OK,
         "WebGL2 uniform vectors mid");
  Expect(static_cast<int32_t>(u32), 512, "WebGL2 uniform vectors mid bucket");
  Expect(prism_webgl2_clamp_uniform_vectors(5000, 4096, &u32), PRISM_OK,
         "WebGL2 uniform vectors tier-capped");
  Expect(static_cast<int32_t>(u32), 4096, "WebGL2 uniform vectors max bucket");

  // WebGPU workgroup storage buckets {16384, 32768, 49152, 65536}.
  Expect(prism_webgpu_clamp_workgroup_storage_bytes(40000, 65536, &u32),
         PRISM_OK, "WebGPU workgroup storage");
  Expect(static_cast<int32_t>(u32), 32768, "WebGPU workgroup storage bucket");
  Expect(prism_webgpu_clamp_workgroup_storage_bytes(100, 65536, &u32),
         PRISM_OK, "WebGPU workgroup storage minimum");
  Expect(static_cast<int32_t>(u32), 16384,
         "WebGPU workgroup storage minimum bucket");

  // WebAudio FFT bin dB clamp [-100, -30], 0.5 dB steps.
  Expect(prism_webaudio_clamp_fft_bin_db(-200.0f, &flt), PRISM_OK,
         "WebAudio FFT low clamp");
  ExpectNear(static_cast<double>(flt), -100.0, "WebAudio FFT minimum");
  Expect(prism_webaudio_clamp_fft_bin_db(0.0f, &flt), PRISM_OK,
         "WebAudio FFT high clamp");
  ExpectNear(static_cast<double>(flt), -30.0, "WebAudio FFT maximum");

  // Canvas text metrics clamp and 0.25 px quantization.
  Expect(prism_canvas_clamp_text_metrics_px(1.26, &dbl), PRISM_OK,
         "canvas text metrics quantize");
  ExpectNear(dbl, 1.25, "canvas text metrics bucket");
  Expect(prism_canvas_clamp_text_metrics_px(
             std::numeric_limits<double>::infinity(), &dbl),
         PRISM_ERR_INVALID_ARG, "canvas text metrics rejects infinity");

  // Timing clamp: 0.1 ms floor quantization.
  Expect(prism_timing_clamp_microseconds(12.3456, &dbl), 1,
         "timing clamp");
  ExpectNear(dbl, 12.3, "timing clamp 0.1ms floor");
  Expect(prism_timing_clamp_microseconds(-1.0, &dbl), PRISM_ERR_INVALID_ARG,
         "timing clamp rejects negative");
  Expect(prism_timing_clamp_microseconds(
             std::numeric_limits<double>::quiet_NaN(), &dbl),
         PRISM_ERR_INVALID_ARG, "timing clamp rejects NaN");

  // Overlay-backed clamp/quantize primitives: every one must succeed on a
  // sane input and be idempotent (clamp(clamp(x)) == clamp(x)).
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_storage_quantize_quota_mb(1024, &out1), PRISM_OK,
           "storage quota quantize");
    Expect(prism_storage_quantize_quota_mb(out1, &out2), PRISM_OK,
           "storage quota requantize");
    Check(out1 == out2, "storage quota quantize is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_ua_clamp_hardware_concurrency(3, &out1), PRISM_OK,
           "hardware concurrency clamp");
    Expect(prism_ua_clamp_hardware_concurrency(out1, &out2), PRISM_OK,
           "hardware concurrency reclamp");
    Check(out1 == out2, "hardware concurrency clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_fonts_clamp_colr_palette_entries(300, &out1), PRISM_OK,
           "COLR palette clamp");
    Expect(prism_fonts_clamp_colr_palette_entries(out1, &out2), PRISM_OK,
           "COLR palette reclamp");
    Check(out1 == out2, "COLR palette clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_webgl2_clamp_max_color_attachments(9, &out1), PRISM_OK,
           "max color attachments clamp");
    Expect(prism_webgl2_clamp_max_color_attachments(out1, &out2), PRISM_OK,
           "max color attachments reclamp");
    Check(out1 == out2, "max color attachments clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_quic_clamp_ack_delay_exponent(99, &out1), PRISM_OK,
           "QUIC ack delay exponent clamp");
    Expect(prism_quic_clamp_ack_delay_exponent(out1, &out2), PRISM_OK,
           "QUIC ack delay exponent reclamp");
    Check(out1 == out2, "QUIC ack delay exponent clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(100, 32,
                                                                   &out1),
           PRISM_OK, "WebGPU bind groups clamp");
    Expect(
        prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(out1, 32, &out2),
        PRISM_OK, "WebGPU bind groups reclamp");
    Check(out1 == out2, "WebGPU bind groups clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_webgpu_clamp_sampler_max_anisotropy(100, 16, &out1), PRISM_OK,
           "sampler anisotropy clamp");
    Expect(prism_webgpu_clamp_sampler_max_anisotropy(out1, 16, &out2), PRISM_OK,
           "sampler anisotropy reclamp");
    Check(out1 == out2, "sampler anisotropy clamp is idempotent");
  }
  {
    uint64_t out1 = 0;
    uint64_t out2 = 0;
    Expect(prism_tls_clamp_key_update_record_cadence(123456, &out1), PRISM_OK,
           "TLS key-update cadence clamp");
    Expect(prism_tls_clamp_key_update_record_cadence(out1, &out2), PRISM_OK,
           "TLS key-update cadence reclamp");
    Check(out1 == out2, "TLS key-update cadence clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_webgpu_clamp_storage_buffer_alignment(1, 256, &out1), PRISM_OK,
           "storage buffer alignment clamp");
    Expect(prism_webgpu_clamp_storage_buffer_alignment(out1, 256, &out2),
           PRISM_OK, "storage buffer alignment reclamp");
    Check(out1 == out2, "storage buffer alignment clamp is idempotent");
  }
  {
    double out1 = 0.0;
    double out2 = 0.0;
    Expect(prism_canvas_clamp_shadow_blur_radius_px(3.3, &out1), PRISM_OK,
           "shadow blur radius clamp");
    Expect(prism_canvas_clamp_shadow_blur_radius_px(out1, &out2), PRISM_OK,
           "shadow blur radius reclamp");
    Check(out1 == out2, "shadow blur radius clamp is idempotent");
  }
  {
    double out1 = 0.0;
    double out2 = 0.0;
    Expect(prism_timing_coarsen_element_render_time_ms(12.34, &out1), PRISM_OK,
           "element render time coarsen");
    Check(std::isfinite(out1) && out1 >= 0.0,
          "element render time is finite/non-negative");
    Expect(prism_timing_coarsen_element_render_time_ms(out1, &out2), PRISM_OK,
           "element render time recoarsen");
    Check(out1 == out2, "element render time coarsen is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_webgpu_clamp_vertex_buffer_array_stride(100, 2048, &out1),
           PRISM_OK, "vertex buffer stride clamp");
    Expect(prism_webgpu_clamp_vertex_buffer_array_stride(out1, 2048, &out2),
           PRISM_OK, "vertex buffer stride reclamp");
    Check(out1 == out2, "vertex buffer stride clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_quic_bucket_path_challenge_padding_bytes(100, &out1),
           PRISM_OK, "QUIC path-challenge padding bucket");
    Expect(prism_quic_bucket_path_challenge_padding_bytes(out1, &out2),
           PRISM_OK, "QUIC path-challenge padding rebucket");
    Check(out1 == out2, "QUIC path-challenge padding is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_webgl2_clamp_max_uniform_block_size_bytes(1000, 65536, &out1),
           PRISM_OK, "uniform block size clamp");
    Expect(prism_webgl2_clamp_max_uniform_block_size_bytes(out1, 65536, &out2),
           PRISM_OK, "uniform block size reclamp");
    Check(out1 == out2, "uniform block size clamp is idempotent");
  }
  {
    uint32_t out1 = 0;
    uint32_t out2 = 0;
    Expect(prism_wasm_clamp_multi_memory_count(4, &out1), PRISM_OK,
           "wasm multi-memory clamp");
    Expect(prism_wasm_clamp_multi_memory_count(out1, &out2), PRISM_OK,
           "wasm multi-memory reclamp");
    Check(out1 == out2, "wasm multi-memory clamp is idempotent");
  }
  {
    int32_t out1 = 0;
    int32_t out2 = 0;
    Expect(prism_wasm_clamp_max_memory_pages(100, 16, &out1), PRISM_OK,
           "wasm max memory pages clamp");
    Check(out1 > 0, "wasm max memory pages is positive");
    Expect(prism_wasm_clamp_max_memory_pages(out1, 16, &out2), PRISM_OK,
           "wasm max memory pages reclamp");
    Check(out1 == out2, "wasm max memory pages clamp is idempotent");
  }

  // Coarsening primitives: finite, non-negative output.
  {
    double out = 0.0;
    Expect(prism_timing_coarsen_intersection_ms(12.3, &out), PRISM_OK,
           "intersection coarsen");
    Check(std::isfinite(out) && out >= 0.0, "intersection coarsen finite");
    Expect(prism_timing_coarsen_loaf_ms(12.3, &out), PRISM_OK, "loaf coarsen");
    Check(std::isfinite(out) && out >= 0.0, "loaf coarsen finite");
    Expect(prism_timing_clamp_event_duration_ms(12.3, &out), PRISM_OK,
           "event duration clamp");
    Check(std::isfinite(out) && out >= 0.0, "event duration finite");
    Expect(prism_webrtc_coarsen_ice_rtt_ms(12.3, &out), PRISM_OK,
           "ICE RTT coarsen");
    Check(std::isfinite(out) && out >= 0.0, "ICE RTT finite");
    Expect(prism_webrtc_coarsen_ice_pair_jitter_ms(7.7, &out), PRISM_OK,
           "ICE jitter coarsen");
    Check(std::isfinite(out) && out >= 0.0, "ICE jitter finite");
    Expect(prism_screen_quantize_resize_box(123.4, &out), PRISM_OK,
           "resize box quantize");
    Check(std::isfinite(out) && out >= 0.0, "resize box finite");
    Expect(prism_svg_quantize_path_length_px(10.3, &out), PRISM_OK,
           "SVG path length quantize");
    Check(std::isfinite(out) && out >= 0.0, "SVG path length finite");
  }

  {
    double dx = 0.0;
    double dy = 0.0;
    Expect(prism_pointer_lock_coarsen_delta(1.234, 5.678, &dx, &dy), 1,
           "pointer lock delta coarsen");
    Check(std::isfinite(dx) && std::isfinite(dy),
          "pointer lock delta is finite");
    ExpectNear(dx, 1.0, "pointer lock dx coarsened to 0.5 px grid");
    ExpectNear(dy, 5.5, "pointer lock dy coarsened to 0.5 px grid");
  }
}

void TestNullSafety() {
  double d = 0.0;
  float f = 0.0f;
  int32_t i = 0;
  uint32_t u = 0;
  uint64_t q = 0;

  Check(prism_biometrics_generate_trajectory(1, 0, 0, 1, 1, 1.0, nullptr, 0) >
            0,
        "biometrics size query returns a positive length");
  Expect(prism_biometrics_generate_trajectory(1, 0, 0, 1, 1, 1.0, nullptr, 16),
         PRISM_ERR_INVALID_ARG, "biometrics null buffer with capacity");
  Expect(prism_autofill_check_scope(nullptr, "a", "b", "c"),
         PRISM_ERR_INVALID_ARG, "autofill null profile");
  Expect(prism_webauthn_test_isolation(nullptr, "rp", "attacker"),
         PRISM_ERR_INVALID_ARG, "webauthn null profile");
  Expect(prism_hardware_bus_is_blocked(nullptr), PRISM_ERR_INVALID_ARG,
         "hardware bus null surface");
  Expect(prism_tls_validate_ja4_profile(nullptr), PRISM_ERR_INVALID_ARG,
         "JA4 null OS");
  Expect(prism_audio_verify_determinism(1, 0), PRISM_ERR_INVALID_ARG,
         "audio zero rate");
  Expect(prism_fonts_verify_os_allowlist(nullptr, "Segoe UI"),
         PRISM_ERR_INVALID_ARG, "fonts null OS");
  Expect(prism_rects_verify_determinism(1, 0.0, 1.0), PRISM_ERR_INVALID_ARG,
         "rects zero width");
  Expect(prism_webrtc_check_policy(nullptr), PRISM_ERR_INVALID_ARG,
         "webrtc null policy");
  Expect(prism_timezone_validate_iana(nullptr), PRISM_ERR_INVALID_ARG,
         "timezone null");
  Expect(prism_screen_validate_geometry(0, 1080, 1.0), PRISM_ERR_INVALID_ARG,
         "screen zero width");
  Expect(prism_webgl_validate_pair(nullptr, "x"), PRISM_ERR_INVALID_ARG,
         "webgl null OS");
  Expect(prism_ua_validate_coherence(nullptr, "x"), PRISM_ERR_INVALID_ARG,
         "ua null OS");
  Expect(prism_storage_validate_quota_tier(0, 1ULL), PRISM_ERR_INVALID_ARG,
         "storage zero memory");
  Expect(prism_timing_clamp_microseconds(1.0, nullptr), PRISM_ERR_INVALID_ARG,
         "timing null out");
  Expect(prism_webgpu_validate_shader_tier(nullptr, 32),
         PRISM_ERR_INVALID_ARG, "webgpu null vendor");
  Expect(prism_intl_validate_locale_coherence(nullptr, "America/New_York"),
         PRISM_ERR_INVALID_ARG, "intl null locale");
  Expect(prism_screen_quantize_letterbox(0, 1, &i, &i),
         PRISM_ERR_INVALID_ARG, "letterbox zero width");
  Expect(prism_screen_quantize_letterbox(1, 1, nullptr, &i),
         PRISM_ERR_INVALID_ARG, "letterbox null width out");
  Expect(prism_webrtc_validate_sctp_profile(0, 1), PRISM_ERR_INVALID_ARG,
         "sctp zero message size");
  Expect(prism_tls_verify_ticket_partition(nullptr, "a", "b", "c"),
         PRISM_ERR_INVALID_ARG, "ticket partition null profile");
  Expect(prism_webtransport_clamp_mtu(0, &i), PRISM_ERR_INVALID_ARG,
         "webtransport zero MTU");
  Expect(prism_webtransport_clamp_mtu(1200, nullptr), PRISM_ERR_INVALID_ARG,
         "webtransport null out");
  Expect(prism_storage_verify_broadcast_scope(nullptr, "a", "b", "c"),
         PRISM_ERR_INVALID_ARG, "broadcast scope null profile");
  Expect(prism_canvas_validate_color_space(nullptr, "srgb"),
         PRISM_ERR_INVALID_ARG, "canvas color null OS");
  Expect(prism_pointer_lock_coarsen_delta(1.0, 1.0, nullptr, &d),
         PRISM_ERR_INVALID_ARG, "pointer lock null dx");
  Expect(prism_tls_validate_alpn_order(nullptr), PRISM_ERR_INVALID_ARG,
         "alpn null");
  Expect(prism_wasm_clamp_max_memory_pages(0, 16, &i),
         PRISM_ERR_INVALID_ARG, "wasm zero pages");
  Expect(prism_wasm_clamp_max_memory_pages(1, 16, nullptr),
         PRISM_ERR_INVALID_ARG, "wasm null pages out");
  Expect(prism_fonts_verify_bundled_visibility(nullptr, "Segoe UI"),
         PRISM_ERR_INVALID_ARG, "bundled visibility null OS");
  Expect(prism_timing_coarsen_intersection_ms(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "intersection null out");
  Expect(prism_http2_validate_settings_order(nullptr), PRISM_ERR_INVALID_ARG,
         "http2 null");
  Expect(prism_screen_quantize_resize_box(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "resize box null out");
  Expect(prism_screen_quantize_resize_box(-1.0, &d), PRISM_ERR_INVALID_ARG,
         "resize box negative");
  Expect(prism_tls_validate_key_share_groups(nullptr), PRISM_ERR_INVALID_ARG,
         "key share null");
  Expect(prism_timing_clamp_event_duration_ms(1.0, nullptr),
         PRISM_ERR_INVALID_ARG, "event duration null out");
  Expect(prism_tls_validate_sigalgs_order(nullptr), PRISM_ERR_INVALID_ARG,
         "sigalgs null");
  Expect(prism_timing_coarsen_loaf_ms(1.0, nullptr), PRISM_ERR_INVALID_ARG,
         "loaf null out");
  Expect(prism_quic_clamp_datagram_frame_size(-1, &i),
         PRISM_ERR_INVALID_ARG, "datagram frame negative");
  Expect(prism_quic_clamp_datagram_frame_size(1, nullptr),
         PRISM_ERR_INVALID_ARG, "datagram frame null out");
  Expect(prism_svg_quantize_path_length_px(-1.0, &d), PRISM_ERR_INVALID_ARG,
         "svg negative");
  Expect(prism_tls_clamp_record_size_limit(1, nullptr), PRISM_ERR_INVALID_ARG,
         "record size null out");
  Expect(prism_webrtc_coarsen_ice_rtt_ms(1.0, nullptr), PRISM_ERR_INVALID_ARG,
         "ice rtt null out");
  Expect(prism_tls_validate_cert_compression_algs(nullptr),
         PRISM_ERR_INVALID_ARG, "cert compression null");
  Expect(prism_webaudio_clamp_fft_bin_db(1.0f, nullptr), PRISM_ERR_INVALID_ARG,
         "fft db null out");
  Expect(prism_webaudio_clamp_fft_bin_db(
             std::numeric_limits<float>::quiet_NaN(), &f),
         PRISM_ERR_INVALID_ARG, "fft db NaN");
  Expect(prism_quic_validate_transport_params_order(nullptr),
         PRISM_ERR_INVALID_ARG, "quic params null");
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

}  // namespace

int main() {
  TestAbiSurface();
  TestDeterministicKernels();
  TestCoherenceValidators();
  TestWireOrderValidators();
  TestClampsAndQuantizers();
  TestNullSafety();

  if (g_failures != 0) {
    std::cerr << "CPP20_OVERLAY_MODULES_FAIL (" << g_failures
              << " assertion(s))\n";
    return 1;
  }
  std::cout << "CPP20_OVERLAY_MODULES_PASS (64-symbol C-ABI surface)\n";
  return 0;
}
