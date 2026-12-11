// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
//
// Prism Browser v0.0.1-alpha-b05 — Native C++20 Engine Invariants Test Suite
// Links directly against real C++20 implementations in engine/src_overlay/prism/
// and verifies determinism, seed divergence, origin/profile isolation, hardware
// default-deny, biometric trajectory physics, profile loading, TLS/H2 parity,
// WebGL/WebGPU coherence, and WebRTC SDP leak prevention at runtime.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "prism/audio/prism_audio_farbler.h"
#include "prism/autofill_vault/prism_autofill_isolation.h"
#include "prism/canvas/prism_canvas_farbler.h"
#include "prism/cursor_biometrics/prism_cursor_biometrics.h"
#include "prism/fonts/prism_fonts_metrics.h"
#include "prism/hardware_bus/prism_nfc_serial_midi_guard.h"
#include "prism/profile_loader/prism_profile_loader.h"
#include "prism/tls/prism_tls_ja4_profile.h"
#include "prism/webauthn_fido2/prism_webauthn_fido2_guard.h"
#include "prism/webgl/prism_webgl_limits.h"
#include "prism/webgpu/prism_webgpu_adapter.h"
#include "prism/webrtc/prism_webrtc_sdp.h"

namespace {

std::size_t g_assertions_checked = 0;

void CheckImpl(bool condition, const char* expr, int line) {
  ++g_assertions_checked;
  if (!condition) {
    std::ostringstream oss;
    oss << "Assertion failed at line " << line << ": " << expr;
    throw std::runtime_error(oss.str());
  }
}

#define PRISM_CHECK(expr) CheckImpl(static_cast<bool>(expr), #expr, __LINE__)

// Builds a deterministic RGBA test image containing a smooth gradient,
// a transparent pixel, and pure black/white edge pixels.
std::vector<std::uint8_t> MakeTestRgbaBuffer(std::uint32_t width,
                                             std::uint32_t height) {
  std::vector<std::uint8_t> buf(static_cast<std::size_t>(width) * height * 4U);
  for (std::uint32_t y = 0; y < height; ++y) {
    for (std::uint32_t x = 0; x < width; ++x) {
      const std::size_t idx = (static_cast<std::size_t>(y) * width + x) * 4U;
      buf[idx + 0] = static_cast<std::uint8_t>(20U + (x * 3U) % 210U);
      buf[idx + 1] = static_cast<std::uint8_t>(30U + (y * 5U) % 200U);
      buf[idx + 2] = static_cast<std::uint8_t>(40U + ((x + y) * 7U) % 190U);
      buf[idx + 3] = 255U;
    }
  }
  // Pixel (0, 0): fully transparent.
  buf[0] = 128U;
  buf[1] = 128U;
  buf[2] = 128U;
  buf[3] = 0U;
  // Pixel (1, 0): pure black opaque.
  buf[4] = 0U;
  buf[5] = 0U;
  buf[6] = 0U;
  buf[7] = 255U;
  // Pixel (2, 0): pure white opaque.
  buf[8] = 255U;
  buf[9] = 255U;
  buf[10] = 255U;
  buf[11] = 255U;
  return buf;
}

// -----------------------------------------------------------------------------
// Invariant 1: Canvas 2D Farbler — Determinism & Bounded Visual Delta
// -----------------------------------------------------------------------------
void TestCanvasDeterminismAndVisualBound() {
  using namespace prism::canvas;

  constexpr std::uint32_t kW = 64;
  constexpr std::uint32_t kH = 32;
  const auto original = MakeTestRgbaBuffer(kW, kH);
  auto copy_a = original;
  auto copy_b = original;

  CanvasFarbler farbler(FarbleConfig{16U, true});
  const auto stats_a = farbler.FarbleInPlace(
      MutablePixelBufferView{copy_a, kW, kH, 0}, 0xA1B2C3D4E5F60718ULL,
      "https://canvas.example", CanvasSurface::kMainThreadCanvas);
  const auto stats_b = farbler.FarbleInPlace(
      MutablePixelBufferView{copy_b, kW, kH, 0}, 0xA1B2C3D4E5F60718ULL,
      "https://canvas.example", CanvasSurface::kMainThreadCanvas);

  PRISM_CHECK(copy_a == copy_b);
  PRISM_CHECK(stats_a.perturbed_pixels > 0U);
  PRISM_CHECK(stats_a.perturbed_pixels == stats_b.perturbed_pixels);
  PRISM_CHECK(stats_a.skipped_transparent_pixels >= 1U);
  PRISM_CHECK(stats_a.skipped_bw_edge_pixels >= 2U);

  const auto digest_a =
      CanvasFarbler::ComputeBufferDigest(PixelBufferView{copy_a, kW, kH, 0});
  const auto digest_b =
      CanvasFarbler::ComputeBufferDigest(PixelBufferView{copy_b, kW, kH, 0});
  PRISM_CHECK(digest_a == digest_b);
  PRISM_CHECK(!digest_a.ToHex().empty());

  const auto delta = CanvasFarbler::VerifyVisualDelta(
      PixelBufferView{original, kW, kH, 0}, PixelBufferView{copy_a, kW, kH, 0});
  PRISM_CHECK(delta.valid);
  PRISM_CHECK(delta.max_rgb_delta <= 1U);
  PRISM_CHECK(delta.max_alpha_delta == 0U);
  PRISM_CHECK(delta.perturbed_pixels == stats_a.perturbed_pixels);

  // Transparent and pure B/W edge pixels must remain untouched.
  PRISM_CHECK(copy_a[3] == 0U);
  PRISM_CHECK(copy_a[4] == 0U && copy_a[5] == 0U && copy_a[6] == 0U);
  PRISM_CHECK(copy_a[8] == 255U && copy_a[9] == 255U && copy_a[10] == 255U);
}

// -----------------------------------------------------------------------------
// Invariant 2: Canvas 2D Farbler — Seed Divergence & Cross-Origin Unlinkability
// -----------------------------------------------------------------------------
void TestCanvasSeedDivergenceAndOriginUnlinkability() {
  using namespace prism::canvas;

  constexpr std::uint32_t kW = 64;
  constexpr std::uint32_t kH = 32;
  const auto original = MakeTestRgbaBuffer(kW, kH);

  auto seed1_buf = original;
  auto seed2_buf = original;
  auto other_origin_buf = original;

  CanvasFarbler farbler(FarbleConfig{8U, true});
  const auto s1 = farbler.FarbleInPlace(
      MutablePixelBufferView{seed1_buf, kW, kH, 0}, 0x1111222233334444ULL,
      "https://alpha.example");
  const auto s2 = farbler.FarbleInPlace(
      MutablePixelBufferView{seed2_buf, kW, kH, 0}, 0x9999888877776666ULL,
      "https://alpha.example");
  const auto s3 = farbler.FarbleInPlace(
      MutablePixelBufferView{other_origin_buf, kW, kH, 0},
      0x1111222233334444ULL, "https://beta.example");

  PRISM_CHECK(s1.perturbed_pixels > 0U && s2.perturbed_pixels > 0U &&
              s3.perturbed_pixels > 0U);

  const auto key1 =
      CanvasFarbler::DeriveKey(0x1111222233334444ULL, "https://alpha.example", kW, kH);
  const auto key2 =
      CanvasFarbler::DeriveKey(0x9999888877776666ULL, "https://alpha.example", kW, kH);
  const auto key3 =
      CanvasFarbler::DeriveKey(0x1111222233334444ULL, "https://beta.example", kW, kH);
  PRISM_CHECK(!(key1 == key2));
  PRISM_CHECK(!(key1 == key3));

  const auto diff_seed_report = CanvasFarbler::VerifyCrossOriginUnlinkability(
      PixelBufferView{seed1_buf, kW, kH, 0},
      PixelBufferView{seed2_buf, kW, kH, 0});
  PRISM_CHECK(diff_seed_report.valid);
  PRISM_CHECK(diff_seed_report.unlinkable);
  PRISM_CHECK(diff_seed_report.differing_pixels > 0U);

  const auto diff_origin_report = CanvasFarbler::VerifyCrossOriginUnlinkability(
      PixelBufferView{seed1_buf, kW, kH, 0},
      PixelBufferView{other_origin_buf, kW, kH, 0});
  PRISM_CHECK(diff_origin_report.valid);
  PRISM_CHECK(diff_origin_report.unlinkable);
  PRISM_CHECK(diff_origin_report.differing_pixels > 0U);
}

// -----------------------------------------------------------------------------
// Invariant 3: WebAudio Farbler — Determinism, Epsilon Bound & Seed Divergence
// -----------------------------------------------------------------------------
void TestAudioFarblerInvariants() {
  using namespace prism::audio;

  constexpr std::size_t kSamples = 512;
  std::vector<float> base_pcm(kSamples);
  for (std::size_t i = 0; i < kSamples; ++i) {
    base_pcm[i] = 0.5f * std::sin(static_cast<float>(i) * 0.05f);
  }

  AudioFarbler farbler(FarbleConfig{1e-6f, 0.125, true});
  const FarbleContext ctx_a{0xABCD0001ULL, "https://audio.example", 48000.0, 0};
  const FarbleContext ctx_b{0xABCD0002ULL, "https://audio.example", 48000.0, 0};
  const FarbleContext ctx_c{0xABCD0001ULL, "https://other.example", 48000.0, 0};

  auto pcm_a1 = base_pcm;
  auto pcm_a2 = base_pcm;
  auto pcm_b = base_pcm;
  auto pcm_c = base_pcm;

  farbler.FarbleChannelData(pcm_a1, ctx_a);
  farbler.FarbleChannelData(pcm_a2, ctx_a);
  farbler.FarbleChannelData(pcm_b, ctx_b);
  farbler.FarbleChannelData(pcm_c, ctx_c);

  // Determinism for identical seed + origin.
  PRISM_CHECK(HashFloatBuffer(pcm_a1) == HashFloatBuffer(pcm_a2));
  PRISM_CHECK(pcm_a1 == pcm_a2);

  // Divergence across distinct seeds and distinct origins.
  PRISM_CHECK(HashFloatBuffer(pcm_a1) != HashFloatBuffer(base_pcm));
  PRISM_CHECK(HashFloatBuffer(pcm_a1) != HashFloatBuffer(pcm_b));
  PRISM_CHECK(HashFloatBuffer(pcm_a1) != HashFloatBuffer(pcm_c));

  // Strict epsilon bound on every sample.
  for (std::size_t i = 0; i < kSamples; ++i) {
    const float diff = std::fabs(pcm_a1[i] - base_pcm[i]);
    PRISM_CHECK(diff <= 1e-6f + 1e-9f);
  }

  // Float frequency bins clamped within [min_db, max_db].
  std::vector<float> freq_bins(128, -45.0f);
  freq_bins[0] = -100.0f;
  freq_bins[1] = -30.0f;
  farbler.FarbleFloatFrequencyData(freq_bins, ctx_a, -100.0f, -30.0f);
  for (float v : freq_bins) {
    PRISM_CHECK(v >= -100.0f && v <= -30.0f);
  }

  // Byte frequency bins deterministic and bounded by +-1.
  std::vector<std::uint8_t> byte_base(256);
  for (std::size_t i = 0; i < byte_base.size(); ++i) {
    byte_base[i] = static_cast<std::uint8_t>(i);
  }
  auto byte_a1 = byte_base;
  auto byte_a2 = byte_base;
  auto byte_b = byte_base;
  farbler.FarbleByteFrequencyData(byte_a1, ctx_a);
  farbler.FarbleByteFrequencyData(byte_a2, ctx_a);
  farbler.FarbleByteFrequencyData(byte_b, ctx_b);
  PRISM_CHECK(HashByteBuffer(byte_a1) == HashByteBuffer(byte_a2));
  PRISM_CHECK(HashByteBuffer(byte_a1) != HashByteBuffer(byte_b));
  for (std::size_t i = 0; i < byte_base.size(); ++i) {
    const int delta = std::abs(static_cast<int>(byte_a1[i]) -
                               static_cast<int>(byte_base[i]));
    PRISM_CHECK(delta <= 1);
  }
}

// -----------------------------------------------------------------------------
// Invariant 4: Fonts Catalog OS Isolation & Subpixel TextMetrics Perturbation
// -----------------------------------------------------------------------------
void TestFontsIsolationAndMetricsPerturbation() {
  using namespace prism::fonts;

  PRISM_CHECK(!GetSystemFontCatalog(TargetOS::kWindows11).empty());
  PRISM_CHECK(!GetSystemFontCatalog(TargetOS::kMacOS15Sequoia).empty());
  PRISM_CHECK(!GetSystemFontCatalog(TargetOS::kUbuntuLinux).empty());
  PRISM_CHECK(!GetSystemFontCatalog(TargetOS::kAndroid15).empty());

  // OS-exclusive fonts must not bleed across OS catalogs.
  PRISM_CHECK(IsFontAllowed(TargetOS::kWindows11, "Segoe UI"));
  PRISM_CHECK(!IsFontAllowed(TargetOS::kMacOS15Sequoia, "Segoe UI"));
  PRISM_CHECK(!IsFontAllowed(TargetOS::kUbuntuLinux, "Segoe UI"));
  PRISM_CHECK(!IsFontAllowed(TargetOS::kAndroid15, "Segoe UI"));

  PRISM_CHECK(IsFontAllowed(TargetOS::kMacOS15Sequoia, "SF Pro"));
  PRISM_CHECK(!IsFontAllowed(TargetOS::kWindows11, "SF Pro"));
  PRISM_CHECK(!IsFontAllowed(TargetOS::kUbuntuLinux, "SF Pro"));

  PRISM_CHECK(IsFontAllowed(TargetOS::kAndroid15, "Roboto"));
  PRISM_CHECK(!IsFontAllowed(TargetOS::kWindows11, "Roboto"));

  // Generic families respect allow_generic flag.
  PRISM_CHECK(IsGenericFontFamily("sans-serif"));
  PRISM_CHECK(IsFontAllowed(TargetOS::kUbuntuLinux, "sans-serif", true));
  PRISM_CHECK(!IsFontAllowed(TargetOS::kUbuntuLinux, "sans-serif", false));

  // Subpixel TextMetrics perturbation: deterministic, bounded, seed/origin divergent.
  const TextMetrics raw{142.75, 11.2, 3.4, 14.0, 4.0};
  const MetricsPerturbationKey k_a{0x77770001ULL, "https://site.example", "Arial",
                                   "Prism Browser"};
  const MetricsPerturbationKey k_b{0x77770002ULL, "https://site.example", "Arial",
                                   "Prism Browser"};
  const MetricsPerturbationKey k_c{0x77770001ULL, "https://other.example", "Arial",
                                   "Prism Browser"};

  const TextMetrics m_a1 = NormalizeTextMetrics(raw, k_a);
  const TextMetrics m_a2 = NormalizeTextMetrics(raw, k_a);
  const TextMetrics m_b = NormalizeTextMetrics(raw, k_b);
  const TextMetrics m_c = NormalizeTextMetrics(raw, k_c);

  PRISM_CHECK(m_a1.width == m_a2.width);
  PRISM_CHECK(m_a1.actual_bounding_box_ascent == m_a2.actual_bounding_box_ascent);
  PRISM_CHECK(m_a1.width != m_b.width);
  PRISM_CHECK(m_a1.width != m_c.width);
  PRISM_CHECK(std::fabs(m_a1.width - raw.width) <= kDefaultMaxPerturbationPx + 1e-12);
  PRISM_CHECK(std::fabs(m_a1.actual_bounding_box_ascent - raw.actual_bounding_box_ascent) <=
              kDefaultMaxPerturbationPx + 1e-12);
}

// -----------------------------------------------------------------------------
// Invariant 5: WebGL Profile Coherence & Impossible OS/GPU Rejection
// -----------------------------------------------------------------------------
void TestWebGlCoherenceInvariants() {
  using namespace prism::webgl;

  const auto win_rtx =
      SynthesizeWebGlProfile(TargetOs::kWindows, GpuPreset::kNvidiaRtx4090);
  PRISM_CHECK(win_rtx.has_value());
  PRISM_CHECK(win_rtx->backend == GraphicsBackend::kAngleD3d11);
  PRISM_CHECK(VerifyWebGlCoherence(TargetOs::kWindows, *win_rtx).ok);
  PRISM_CHECK(win_rtx->limits.max_texture_size >= 16384);
  PRISM_CHECK(!win_rtx->webgl2_extensions.empty());

  const auto mac_m4 =
      SynthesizeWebGlProfile(TargetOs::kMacOs, GpuPreset::kAppleM4);
  PRISM_CHECK(mac_m4.has_value());
  PRISM_CHECK(mac_m4->backend == GraphicsBackend::kAngleMetal);
  PRISM_CHECK(VerifyWebGlCoherence(TargetOs::kMacOs, *mac_m4).ok);

  const auto android_adreno =
      SynthesizeWebGlProfile(TargetOs::kAndroid, GpuPreset::kQualcommAdreno750);
  PRISM_CHECK(android_adreno.has_value());
  PRISM_CHECK(VerifyWebGlCoherence(TargetOs::kAndroid, *android_adreno).ok);

  // Impossible hardware/OS pairings MUST be rejected.
  PRISM_CHECK(!SynthesizeWebGlProfile(TargetOs::kWindows, GpuPreset::kAppleM4)
                   .has_value());
  PRISM_CHECK(!SynthesizeWebGlProfile(TargetOs::kMacOs, GpuPreset::kNvidiaRtx4090)
                   .has_value());
  PRISM_CHECK(!VerifyWebGlCoherence(TargetOs::kMacOs, *win_rtx).ok);
}

// -----------------------------------------------------------------------------
// Invariant 6: WebGPU Adapter Synthesis & Cross-API WebGPU/WebGL Parity
// -----------------------------------------------------------------------------
void TestWebGpuParityInvariants() {
  using namespace prism::webgpu;

  PRISM_CHECK(IsSupportedPresetForOs(GpuPreset::kNvidiaRtx4090,
                                     OperatingSystem::kWindows));
  PRISM_CHECK(!IsSupportedPresetForOs(GpuPreset::kAppleM4,
                                      OperatingSystem::kWindows));

  const auto wgpu_win = SynthesizeWebGpuProfile(
      GpuPreset::kNvidiaRtx4090, OperatingSystem::kWindows, true);
  PRISM_CHECK(wgpu_win.has_value());
  PRISM_CHECK(wgpu_win->backend == GraphicsBackend::kD3D12);
  PRISM_CHECK(!wgpu_win->adapter_info.is_fallback_adapter);

  const auto wgl_win = prism::webgl::SynthesizeWebGlProfile(
      prism::webgl::TargetOs::kWindows, prism::webgl::GpuPreset::kNvidiaRtx4090);
  PRISM_CHECK(wgl_win.has_value());

  const auto parity_ok = VerifyWebGpuWebGlParity(
      OperatingSystem::kWindows, *wgpu_win, wgl_win->unmasked_renderer_webgl);
  PRISM_CHECK(parity_ok.is_valid);
  PRISM_CHECK(parity_ok.mismatches.empty());

  // Cross-vendor WebGL renderer mismatch MUST fail parity check.
  const auto wgl_mac = prism::webgl::SynthesizeWebGlProfile(
      prism::webgl::TargetOs::kMacOs, prism::webgl::GpuPreset::kAppleM4);
  PRISM_CHECK(wgl_mac.has_value());
  const auto parity_bad = VerifyWebGpuWebGlParity(
      OperatingSystem::kWindows, *wgpu_win, wgl_mac->unmasked_renderer_webgl);
  PRISM_CHECK(!parity_bad.is_valid);
  PRISM_CHECK(!parity_bad.mismatches.empty());
}

// -----------------------------------------------------------------------------
// Invariant 7: Cursor Biometrics — Fitts's Law, Smoothness, Endpoint Convergence
// -----------------------------------------------------------------------------
void TestCursorBiometricsInvariants() {
  using namespace prism::cursor_biometrics;

  CursorTrajectoryGenerator traj;

  // Fitts's Law monotonicity: longer distance => longer duration; wider target => shorter duration.
  const double dur_near = traj.EstimateFittsDurationMs(40.0, 24.0);
  const double dur_far = traj.EstimateFittsDurationMs(900.0, 24.0);
  const double dur_narrow = traj.EstimateFittsDurationMs(400.0, 12.0);
  const double dur_wide = traj.EstimateFittsDurationMs(400.0, 96.0);
  PRISM_CHECK(dur_far > dur_near);
  PRISM_CHECK(dur_narrow > dur_wide);

  // Minimum-jerk boundary & monotonicity invariants.
  PRISM_CHECK(std::fabs(CursorTrajectoryGenerator::MinimumJerk(0.0) - 0.0) < 1e-12);
  PRISM_CHECK(std::fabs(CursorTrajectoryGenerator::MinimumJerk(0.5) - 0.5) < 1e-12);
  PRISM_CHECK(std::fabs(CursorTrajectoryGenerator::MinimumJerk(1.0) - 1.0) < 1e-12);
  double prev_mj = -1.0;
  for (int step = 0; step <= 20; ++step) {
    const double tau = static_cast<double>(step) / 20.0;
    const double val = CursorTrajectoryGenerator::MinimumJerk(tau);
    PRISM_CHECK(val >= prev_mj);
    prev_mj = val;
  }

  // Endpoint convergence, timestamp monotonicity, smoothness, determinism & seed divergence.
  const Point2D start{15.0, 25.0};
  const Point2D end{785.0, 515.0};
  SessionRng rng_a1(0x5EED0011ULL, 7);
  SessionRng rng_a2(0x5EED0011ULL, 7);
  SessionRng rng_b(0x5EED0022ULL, 7);

  const auto path_a1 = traj.Generate(start, end, rng_a1, 250.0, 28.0);
  const auto path_a2 = traj.Generate(start, end, rng_a2, 250.0, 28.0);
  const auto path_b = traj.Generate(start, end, rng_b, 250.0, 28.0);

  PRISM_CHECK(path_a1.size() >= 15U);
  PRISM_CHECK(path_a1.size() == path_a2.size());
  for (std::size_t i = 0; i < path_a1.size(); ++i) {
    PRISM_CHECK(path_a1[i].x == path_a2[i].x);
    PRISM_CHECK(path_a1[i].y == path_a2[i].y);
    PRISM_CHECK(path_a1[i].timestamp_ms == path_a2[i].timestamp_ms);
  }

  // Distinct seeds must produce distinct intermediate trajectories.
  bool any_path_diff = (path_a1.size() != path_b.size());
  if (!any_path_diff) {
    for (std::size_t i = 1; i + 1 < path_a1.size(); ++i) {
      if (std::fabs(path_a1[i].x - path_b[i].x) > 1e-6 ||
          std::fabs(path_a1[i].y - path_b[i].y) > 1e-6) {
        any_path_diff = true;
        break;
      }
    }
  }
  PRISM_CHECK(any_path_diff);

  // Exact start/end convergence and smoothness (no teleport jumps).
  PRISM_CHECK(std::fabs(path_a1.front().x - start.x) < 1e-9);
  PRISM_CHECK(std::fabs(path_a1.front().y - start.y) < 1e-9);
  PRISM_CHECK(std::fabs(path_a1.back().x - end.x) < 1e-9);
  PRISM_CHECK(std::fabs(path_a1.back().y - end.y) < 1e-9);

  const double total_dist = std::hypot(end.x - start.x, end.y - start.y);
  for (std::size_t i = 1; i < path_a1.size(); ++i) {
    PRISM_CHECK(path_a1[i].timestamp_ms > path_a1[i - 1].timestamp_ms);
    PRISM_CHECK(std::isfinite(path_a1[i].velocity_px_per_s));
    PRISM_CHECK(path_a1[i].velocity_px_per_s >= 0.0);
    const double seg = std::hypot(path_a1[i].x - path_a1[i - 1].x,
                                  path_a1[i].y - path_a1[i - 1].y);
    PRISM_CHECK(seg < total_dist * 0.35);
  }

  // Keystroke cadence determinism, seed divergence & monotonicity.
  KeystrokeCadenceGenerator keys;
  SessionRng kr1(0xCAFE01ULL);
  SessionRng kr2(0xCAFE01ULL);
  SessionRng kr3(0xCAFE02ULL);
  const auto ev1 = keys.GenerateSequence("Prism Browser!", kr1, 100.0);
  const auto ev2 = keys.GenerateSequence("Prism Browser!", kr2, 100.0);
  const auto ev3 = keys.GenerateSequence("Prism Browser!", kr3, 100.0);
  PRISM_CHECK(ev1.size() == 14U && ev2.size() == 14U && ev3.size() == 14U);
  bool key_diff = false;
  for (std::size_t i = 0; i < ev1.size(); ++i) {
    PRISM_CHECK(ev1[i].key_down_ms == ev2[i].key_down_ms);
    PRISM_CHECK(ev1[i].key_up_ms == ev2[i].key_up_ms);
    PRISM_CHECK(ev1[i].key_up_ms > ev1[i].key_down_ms);
    if (i > 0) {
      PRISM_CHECK(ev1[i].key_down_ms > ev1[i - 1].key_down_ms);
    }
    if (std::fabs(ev1[i].key_down_ms - ev3[i].key_down_ms) > 1e-6) {
      key_diff = true;
    }
  }
  PRISM_CHECK(key_diff);
}

// -----------------------------------------------------------------------------
// Invariant 8: Autofill Vault — Strict Profile & Origin-Scope Isolation
// -----------------------------------------------------------------------------
void TestAutofillOriginAndProfileIsolation() {
  using namespace prism::autofill_vault;

  AutofillIsolationVault vault;
  CredentialEntry e1;
  e1.record_id = "rec-1";
  e1.scope = {"prof-alpha", "HTTPS", "Login.Bank.Example", 443};
  e1.username = SecureString("vault_alice");
  e1.email = SecureString("alice@bank.example");
  e1.password = SecureString("Tr0ub4dor&3!Prism");
  e1.otp = SecureString("918273");
  PRISM_CHECK(vault.StoreCredential(std::move(e1), 1000));

  CredentialEntry e2;
  e2.record_id = "rec-2";
  e2.scope = {"prof-beta", "https", "login.bank.example", 443};
  e2.password = SecureString("BetaOnlySecret!99");
  PRISM_CHECK(vault.StoreCredential(std::move(e2), 1001));

  // Cross-origin host mismatch MUST be denied.
  FillRequest req_cross_host;
  req_cross_host.request_id = 10;
  req_cross_host.target_scope = {"prof-alpha", "https", "phish.bank.example", 443};
  req_cross_host.field = {"password", "current-password", "password"};
  req_cross_host.has_explicit_user_gesture = true;
  req_cross_host.user_gesture_token = 1;
  PRISM_CHECK(vault.RequestAutofill(req_cross_host).status ==
              FillStatus::kDeniedCrossOrigin);

  // Cross-port mismatch on same host MUST be denied.
  FillRequest req_cross_port = req_cross_host;
  req_cross_port.request_id = 11;
  req_cross_port.target_scope = {"prof-alpha", "https", "login.bank.example", 8443};
  PRISM_CHECK(vault.RequestAutofill(req_cross_port).status ==
              FillStatus::kDeniedCrossOrigin);

  // Insecure HTTP for sensitive password field MUST be denied.
  FillRequest req_http = req_cross_host;
  req_http.request_id = 12;
  req_http.target_scope = {"prof-alpha", "http", "login.bank.example", 80};
  PRISM_CHECK(vault.RequestAutofill(req_http).status ==
              FillStatus::kDeniedInsecureOrigin);

  // Cross-origin subframe MUST be denied.
  FillRequest req_subframe = req_cross_host;
  req_subframe.request_id = 13;
  req_subframe.target_scope = {"prof-alpha", "https", "login.bank.example", 443};
  req_subframe.field.is_cross_origin_subframe = true;
  PRISM_CHECK(!vault.RequestAutofill(req_subframe).Allowed());

  // Missing user gesture for password MUST be denied.
  FillRequest req_no_gesture = req_cross_host;
  req_no_gesture.request_id = 14;
  req_no_gesture.target_scope = {"prof-alpha", "https", "login.bank.example", 443};
  req_no_gesture.has_explicit_user_gesture = false;
  PRISM_CHECK(vault.RequestAutofill(req_no_gesture).status ==
              FillStatus::kDeniedMissingUserGesture);

  // Profile gamma with no credentials gets cross-profile denial for same origin.
  FillRequest req_gamma = req_cross_host;
  req_gamma.request_id = 15;
  req_gamma.target_scope = {"prof-gamma", "https", "login.bank.example", 443};
  PRISM_CHECK(vault.RequestAutofill(req_gamma).status ==
              FillStatus::kDeniedCrossProfile);

  // Exact same-profile, same-origin, explicit gesture fill MUST return only prof-alpha's secret.
  FillRequest req_ok = req_no_gesture;
  req_ok.request_id = 16;
  req_ok.has_explicit_user_gesture = true;
  req_ok.user_gesture_token = 42;
  const auto res_ok = vault.RequestAutofill(req_ok);
  PRISM_CHECK(res_ok.Allowed());
  PRISM_CHECK(ConstantTimeEquals(res_ok.value.View(), "Tr0ub4dor&3!Prism"));
  PRISM_CHECK(!ConstantTimeEquals(res_ok.value.View(), "BetaOnlySecret!99"));

  // Audit log MUST NOT leak credentials.
  for (const auto& rec : vault.GetAuditLog()) {
    const std::string formatted = FormatAuditRecord(rec);
    PRISM_CHECK(formatted.find("Tr0ub4dor&3!Prism") == std::string::npos);
    PRISM_CHECK(formatted.find("BetaOnlySecret!99") == std::string::npos);
    PRISM_CHECK(formatted.find("vault_alice") == std::string::npos);
  }

  // Purging prof-alpha leaves prof-beta intact.
  PRISM_CHECK(vault.PurgeProfile("prof-alpha", 2000) == 1U);
  PRISM_CHECK(vault.CountForProfile("prof-alpha") == 0U);
  PRISM_CHECK(vault.CountForProfile("prof-beta") == 1U);
}

// -----------------------------------------------------------------------------
// Invariant 9: WebAuthn / FIDO2 Guard — Cross-Profile Denial & Sign Counter
// -----------------------------------------------------------------------------
void TestWebAuthnCrossProfileDenial() {
  using namespace prism::webauthn_fido2;

  WebAuthnFido2Guard guard(0xF1D02026ULL);

  // Per-profile AAGUID must be deterministic and isolated across profiles.
  const auto aaguid_a1 = guard.DeriveProfileAaguid("profile-one");
  const auto aaguid_a2 = guard.DeriveProfileAaguid("profile-one");
  const auto aaguid_b = guard.DeriveProfileAaguid("profile-two");
  PRISM_CHECK(aaguid_a1 == aaguid_a2);
  PRISM_CHECK(aaguid_a1 != aaguid_b);

  // User presence & verification enforcement.
  MakeCredentialRequest no_up{"profile-one", "vault.example", "u1", "h1", false, true};
  PRISM_CHECK(guard.MakeCredential(no_up).status ==
              CtapStatus::kDeniedUserPresenceRequired);

  MakeCredentialRequest no_uv{"profile-one", "vault.example", "u1", "h1", true, false,
                              UserVerificationPolicy::kRequired};
  PRISM_CHECK(guard.MakeCredential(no_uv).status ==
              CtapStatus::kDeniedUserVerificationRequired);

  // Valid credential registration.
  MakeCredentialRequest ok_mk{"profile-one", "Vault.Example", "u1", "h1", true, true,
                              UserVerificationPolicy::kRequired,
                              ResidentKeyPolicy::kRequired};
  const auto cred = guard.MakeCredential(ok_mk);
  PRISM_CHECK(cred.Ok());
  PRISM_CHECK(cred.attestation_format == "none");
  PRISM_CHECK(cred.aaguid == aaguid_a1);
  PRISM_CHECK(cred.sign_count == 1U);

  // Cross-profile assertion MUST be denied.
  GetAssertionRequest cross_prof{"profile-two", "vault.example",
                                 cred.credential_id_hex, "chal1", true, true};
  PRISM_CHECK(guard.GetAssertion(cross_prof).status ==
              CtapStatus::kDeniedCrossProfile);

  // Cross-RP assertion MUST be denied.
  GetAssertionRequest cross_rp{"profile-one", "evil.example",
                               cred.credential_id_hex, "chal1", true, true};
  PRISM_CHECK(guard.GetAssertion(cross_rp).status == CtapStatus::kDeniedCrossRpId);

  // Valid assertions increment sign_count monotonically and rotate signature.
  GetAssertionRequest ok_assert{"profile-one", "vault.example",
                                cred.credential_id_hex, "chal1", true, true,
                                UserVerificationPolicy::kRequired};
  const auto a1 = guard.GetAssertion(ok_assert);
  const auto a2 = guard.GetAssertion(ok_assert);
  PRISM_CHECK(a1.Ok() && a2.Ok());
  PRISM_CHECK(a1.sign_count == 2U);
  PRISM_CHECK(a2.sign_count == 3U);
  PRISM_CHECK(a1.signature_hex != a2.signature_hex);
  PRISM_CHECK((a1.flags & 0x05U) == 0x05U);
}

// -----------------------------------------------------------------------------
// Invariant 10: Hardware Bus Guard — Default-Deny & Tuple-Scoped Allowlist
// -----------------------------------------------------------------------------
void TestHardwareBusDefaultDeny() {
  using namespace prism::hardware_bus;

  HardwareBusIsolationGuard guard;  // Defaults to kBlockAll.

  const std::array<BusSurface, 4> surfaces = {
      BusSurface::kWebNfc, BusSurface::kWebSerial, BusSurface::kWebMidi,
      BusSurface::kWebXr};
  for (BusSurface s : surfaces) {
    PRISM_CHECK(guard.GetSurfacePolicy(s) == BusPolicyMode::kBlockAll);
    const auto decision = guard.EvaluateRequest(
        "prof-a", "https://trusted.example", s, true, true);
    PRISM_CHECK(!decision.allowed);
    PRISM_CHECK(!decision.expose_virtual_empty);
    PRISM_CHECK(
        guard.EnumerateDevices("prof-a", "https://trusted.example", s).empty());
  }

  // VirtualizeEmpty allows with empty virtualized list.
  guard.SetSurfacePolicy(BusSurface::kWebXr, BusPolicyMode::kVirtualizeEmpty);
  const auto xr_dec = guard.EvaluateRequest(
      "prof-a", "https://xr.example", BusSurface::kWebXr, false, true);
  PRISM_CHECK(xr_dec.allowed && xr_dec.expose_virtual_empty);
  PRISM_CHECK(
      guard.EnumerateDevices("prof-a", "https://xr.example", BusSurface::kWebXr)
          .empty());

  // AllowlistedOnly isolates strictly by (profile, origin, surface) + secure context + gesture.
  guard.SetSurfacePolicy(BusSurface::kWebSerial, BusPolicyMode::kAllowlistedOnly);
  guard.AllowOriginForProfile("prof-a", "https://flasher.example",
                              BusSurface::kWebSerial);

  PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://flasher.example",
                                     BusSurface::kWebSerial, false, true)
                   .allowed);
  PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://flasher.example",
                                     BusSurface::kWebSerial, true, false)
                   .allowed);
  PRISM_CHECK(guard.EvaluateRequest("prof-a", "https://flasher.example",
                                    BusSurface::kWebSerial, true, true)
                  .allowed);
  PRISM_CHECK(!guard.EvaluateRequest("prof-b", "https://flasher.example",
                                     BusSurface::kWebSerial, true, true)
                   .allowed);
  PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://other.example",
                                     BusSurface::kWebSerial, true, true)
                   .allowed);
  PRISM_CHECK(guard.EnumerateDevices("prof-a", "https://flasher.example",
                                     BusSurface::kWebSerial)
                  .size() == 1U);

  guard.RevokeProfile("prof-a");
  PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://flasher.example",
                                     BusSurface::kWebSerial, true, true)
                   .allowed);
}

// -----------------------------------------------------------------------------
// Invariant 11: Profile Loader — JSON Parsing, Error Handling, File & Seed Derivation
// -----------------------------------------------------------------------------
void TestProfileLoaderInvariants() {
  using namespace prism;

  PrismProfileLoader::ResetForTesting();
  PRISM_CHECK(PrismProfileLoader::GetActive() == nullptr);

  // Malformed JSON and missing profile_id MUST fail.
  PRISM_CHECK(!PrismProfileLoader::ParseJson("not-json").ok);
  PRISM_CHECK(!PrismProfileLoader::ParseJson(R"({"os_family": "windows"})").ok);

  const std::string sample_json = R"JSON({
    "profile_id": "prof-v005-alpha",
    "anchor_id": "win11-rtx4090-us",
    "os_family": "windows",
    "platform": "Win32",
    "user_agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64) Chrome/148.0.0.0",
    "webgl_vendor": "Google Inc. (NVIDIA)",
    "webgl_renderer": "ANGLE (NVIDIA, NVIDIA GeForce RTX 4090 Direct3D11)",
    "cpu_cores": 16,
    "device_memory_gb": 32.0,
    "screen_width": 2560,
    "screen_height": 1440,
    "dpr": 1.25,
    "timezone": "America/New_York",
    "locale": "en-US",
    "webrtc_policy": "proxy_only",
    "canvas_seed": 123456789012345,
    "audio_seed": 987654321098765,
    "rects_seed": 555666777888999
  })JSON";

  const auto parsed = PrismProfileLoader::ParseJson(sample_json, "<unit-test>");
  PRISM_CHECK(parsed.ok);
  PRISM_CHECK(parsed.profile != nullptr);
  PRISM_CHECK(parsed.profile->profile_id == "prof-v005-alpha");
  PRISM_CHECK(parsed.profile->os_family_enum == OsFamily::kWindows);
  PRISM_CHECK(parsed.profile->webrtc_policy_enum == WebRtcPolicy::kProxyOnly);
  PRISM_CHECK(parsed.profile->cpu_cores == 16U);
  PRISM_CHECK(std::fabs(parsed.profile->device_memory_gb - 32.0) < 1e-9);
  PRISM_CHECK(parsed.profile->screen_width == 2560U);
  PRISM_CHECK(parsed.profile->screen_height == 1440U);
  PRISM_CHECK(std::fabs(parsed.profile->dpr - 1.25) < 1e-9);
  PRISM_CHECK(parsed.profile->canvas_seed == 123456789012345ULL);
  PRISM_CHECK(parsed.profile->audio_seed == 987654321098765ULL);
  PRISM_CHECK(parsed.profile->rects_seed == 555666777888999ULL);

  // CLI switch resolution and child-process switch round-trip.
  const std::string sw =
      PrismProfileLoader::BuildChildProcessSwitch("/tmp/prism_p1.json");
  const char* argv[] = {"prism", "--headless", sw.c_str()};
  const auto resolved = PrismProfileLoader::ResolveProfilePath(3, argv);
  PRISM_CHECK(resolved.has_value());
  PRISM_CHECK(*resolved == "/tmp/prism_p1.json");

  // Domain-separated seed derivation: deterministic & domain-isolated.
  const std::uint64_t s_c1 = PrismProfileLoader::DeriveSubsystemSeed(
      parsed.profile->canvas_seed, seed_domain::kCanvas2D, 0);
  const std::uint64_t s_c2 = PrismProfileLoader::DeriveSubsystemSeed(
      parsed.profile->canvas_seed, seed_domain::kCanvas2D, 0);
  const std::uint64_t s_gl = PrismProfileLoader::DeriveSubsystemSeed(
      parsed.profile->canvas_seed, seed_domain::kWebGL, 0);
  const std::uint64_t s_idx1 = PrismProfileLoader::DeriveSubsystemSeed(
      parsed.profile->canvas_seed, seed_domain::kCanvas2D, 1);
  PRISM_CHECK(s_c1 == s_c2);
  PRISM_CHECK(s_c1 != s_gl);
  PRISM_CHECK(s_c1 != s_idx1);

  // File load + InitializeFromFile + GetActive lifecycle.
  const std::filesystem::path tmp_path =
      std::filesystem::temp_directory_path() / "prism_v005_loader_test.json";
  {
    std::ofstream ofs(tmp_path);
    ofs << sample_json;
  }
  const auto init_res = PrismProfileLoader::InitializeFromFile(tmp_path.string());
  std::filesystem::remove(tmp_path);
  PRISM_CHECK(init_res.ok);
  PRISM_CHECK(PrismProfileLoader::GetActive() != nullptr);
  PRISM_CHECK(PrismProfileLoader::GetActive()->profile_id == "prof-v005-alpha");
  PrismProfileLoader::ResetForTesting();
  PRISM_CHECK(PrismProfileLoader::GetActive() == nullptr);
}

// -----------------------------------------------------------------------------
// Invariant 12: TLS JA4 & HTTP/2 Profile Synthesis — Determinism & GREASE Invariance
// -----------------------------------------------------------------------------
void TestTlsJa4AndHttp2Invariants() {
  using namespace prism::tls;

  // Verify SHA-256 against NIST test vector for "abc".
  const std::array<std::uint8_t, 3> abc = {'a', 'b', 'c'};
  PRISM_CHECK(
      Sha256Hex(abc) ==
      "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

  ProfileSynthesisOptions opts_a;
  opts_a.chromium_milestone = 150;
  opts_a.seed = 0x1020304050607080ULL;

  const auto prof_a1 = SynthesizeChromiumProfile(opts_a);
  const auto prof_a2 = SynthesizeChromiumProfile(opts_a);
  const auto parity_a = VerifyTlsHttp2Parity(prof_a1);

  PRISM_CHECK(parity_a.ok);
  PRISM_CHECK(parity_a.issues.empty());
  PRISM_CHECK(ComputeJa4(prof_a1.tls) == ComputeJa4(prof_a2.tls));
  PRISM_CHECK(ComputeAkamaiH2Fingerprint(prof_a1.http2) ==
              ComputeAkamaiH2Fingerprint(prof_a2.http2));

  // JA4 MUST remain invariant across different extension permutation / GREASE seeds
  // when the underlying Chromium milestone & feature flags are unchanged.
  ProfileSynthesisOptions opts_b = opts_a;
  opts_b.seed = 0x8070605040302010ULL;
  const auto prof_b = SynthesizeChromiumProfile(opts_b);
  PRISM_CHECK(VerifyTlsHttp2Parity(prof_b).ok);
  PRISM_CHECK(ComputeJa4(prof_a1.tls) == ComputeJa4(prof_b.tls));
}

// -----------------------------------------------------------------------------
// Invariant 13: WebRTC SDP Rewriting — Local IP Leak Prevention & Metadata Stripping
// -----------------------------------------------------------------------------
void TestWebRtcSdpLeakPrevention() {
  using namespace prism::webrtc_sdp;

  // mDNS hostname synthesis is deterministic per (seed, key) and diverges across seeds.
  const std::string mdns_a1 = SynthesizeMdnsHostname(0x4242ULL, "iface0");
  const std::string mdns_a2 = SynthesizeMdnsHostname(0x4242ULL, "iface0");
  const std::string mdns_b = SynthesizeMdnsHostname(0x9999ULL, "iface0");
  PRISM_CHECK(mdns_a1 == mdns_a2);
  PRISM_CHECK(mdns_a1 != mdns_b);
  PRISM_CHECK(IsMdnsLocal(mdns_a1));

  WebRtcSdpConfig cfg;
  cfg.enabled = true;
  cfg.proxy_exit_ipv4 = "198.51.100.77";
  cfg.host_mode = HostRewriteMode::kMdnsLocal;
  cfg.session_seed = 0x505249534DULL;
  cfg.sanitize_raddr = true;
  cfg.strip_network_id = true;
  cfg.strip_network_cost = true;
  cfg.rewrite_sdp_connection_lines = true;

  const std::string raw_sdp =
      "v=0\r\n"
      "o=- 123456 2 IN IP4 192.168.1.42\r\n"
      "s=-\r\n"
      "c=IN IP4 192.168.1.42\r\n"
      "a=candidate:1 1 udp 2122260223 192.168.1.42 54321 typ host generation 0 network-id 3 network-cost 10\r\n"
      "a=candidate:2 1 udp 1686052607 203.0.113.9 54322 typ srflx raddr 192.168.1.42 rport 54321 generation 0 network-id 3\r\n";

  RewriteStats stats{};
  const std::string rewritten = RewriteSdp(raw_sdp, cfg, &stats);

  // Real LAN IP, real public srflx IP, network-id, and network-cost must NOT leak.
  PRISM_CHECK(rewritten.find("192.168.1.42") == std::string::npos);
  PRISM_CHECK(rewritten.find("203.0.113.9") == std::string::npos);
  PRISM_CHECK(rewritten.find("network-id") == std::string::npos);
  PRISM_CHECK(rewritten.find("network-cost") == std::string::npos);
  PRISM_CHECK(rewritten.find("198.51.100.77") != std::string::npos);
  PRISM_CHECK(rewritten.find(".local") != std::string::npos);
  PRISM_CHECK(stats.candidates_seen == 2U);
  PRISM_CHECK(stats.candidates_rewritten == 2U);
  PRISM_CHECK(stats.network_id_stripped >= 2U);
  PRISM_CHECK(stats.network_cost_stripped >= 1U);
  PRISM_CHECK(stats.raddr_sanitized >= 1U);
}

// -----------------------------------------------------------------------------
// Invariant 14: End-to-End Cross-Subsystem Profile Seed Isolation
// -----------------------------------------------------------------------------
void TestEndToEndCrossSubsystemSeedPlumbing() {
  using namespace prism;

  const auto p1 = PrismProfileLoader::ParseJson(
      R"({"profile_id":"p1","os_family":"windows","canvas_seed":10001,"audio_seed":20001,"rects_seed":30001})");
  const auto p2 = PrismProfileLoader::ParseJson(
      R"({"profile_id":"p2","os_family":"windows","canvas_seed":10002,"audio_seed":20002,"rects_seed":30002})");
  PRISM_CHECK(p1.ok && p2.ok);

  const std::uint64_t c_seed1 = PrismProfileLoader::DeriveSubsystemSeed(
      p1.profile->canvas_seed, seed_domain::kCanvas2D);
  const std::uint64_t c_seed2 = PrismProfileLoader::DeriveSubsystemSeed(
      p2.profile->canvas_seed, seed_domain::kCanvas2D);
  const std::uint64_t a_seed1 = PrismProfileLoader::DeriveSubsystemSeed(
      p1.profile->audio_seed, seed_domain::kWebAudio);
  const std::uint64_t a_seed2 = PrismProfileLoader::DeriveSubsystemSeed(
      p2.profile->audio_seed, seed_domain::kWebAudio);

  // Canvas divergence across profiles.
  auto img1 = MakeTestRgbaBuffer(32, 16);
  auto img2 = img1;
  canvas::CanvasFarbler cf(canvas::FarbleConfig{4U, true});
  (void)cf.FarbleInPlace(canvas::MutablePixelBufferView{img1, 32, 16, 0},
                         c_seed1, "https://e2e.example");
  (void)cf.FarbleInPlace(canvas::MutablePixelBufferView{img2, 32, 16, 0},
                         c_seed2, "https://e2e.example");
  PRISM_CHECK(canvas::CanvasFarbler::ComputeBufferDigest(
                  canvas::PixelBufferView{img1, 32, 16, 0}) !=
              canvas::CanvasFarbler::ComputeBufferDigest(
                  canvas::PixelBufferView{img2, 32, 16, 0}));

  // Audio divergence across profiles.
  std::vector<float> audio1(128, 0.25f);
  std::vector<float> audio2 = audio1;
  audio::AudioFarbler af;
  af.FarbleChannelData(audio1, {a_seed1, "https://e2e.example", 48000.0, 0});
  af.FarbleChannelData(audio2, {a_seed2, "https://e2e.example", 48000.0, 0});
  PRISM_CHECK(audio::HashFloatBuffer(audio1) != audio::HashFloatBuffer(audio2));

  // Font metrics divergence across profiles.
  const fonts::TextMetrics base_tm{100.0, 10.0, 3.0, 12.0, 4.0};
  const auto tm1 = fonts::NormalizeTextMetrics(
      base_tm, {p1.profile->rects_seed, "https://e2e.example", "Arial", "Test"});
  const auto tm2 = fonts::NormalizeTextMetrics(
      base_tm, {p2.profile->rects_seed, "https://e2e.example", "Arial", "Test"});
  PRISM_CHECK(tm1.width != tm2.width);
}

struct TestCase {
  const char* name;
  void (*fn)();
};

}  // namespace

int main() {
  const std::array<TestCase, 14> tests = {{
      {"01_canvas_determinism_and_visual_bound", TestCanvasDeterminismAndVisualBound},
      {"02_canvas_seed_divergence_and_origin_unlinkability",
       TestCanvasSeedDivergenceAndOriginUnlinkability},
      {"03_audio_farbler_determinism_epsilon_and_divergence",
       TestAudioFarblerInvariants},
      {"04_fonts_os_catalog_isolation_and_subpixel_metrics",
       TestFontsIsolationAndMetricsPerturbation},
      {"05_webgl_profile_coherence_and_invalid_os_gpu_rejection",
       TestWebGlCoherenceInvariants},
      {"06_webgpu_adapter_synthesis_and_webgl_parity",
       TestWebGpuParityInvariants},
      {"07_cursor_biometrics_fitts_smoothness_and_convergence",
       TestCursorBiometricsInvariants},
      {"08_autofill_vault_strict_profile_and_origin_isolation",
       TestAutofillOriginAndProfileIsolation},
      {"09_webauthn_fido2_cross_profile_denial_and_sign_counter",
       TestWebAuthnCrossProfileDenial},
      {"10_hardware_bus_default_deny_and_allowlist_isolation",
       TestHardwareBusDefaultDeny},
      {"11_profile_loader_json_cli_file_and_seed_derivation",
       TestProfileLoaderInvariants},
      {"12_tls_ja4_and_http2_determinism_grease_and_parity",
       TestTlsJa4AndHttp2Invariants},
      {"13_webrtc_sdp_leak_prevention_and_metadata_stripping",
       TestWebRtcSdpLeakPrevention},
      {"14_end_to_end_cross_subsystem_profile_seed_plumbing",
       TestEndToEndCrossSubsystemSeedPlumbing},
  }};

  std::size_t passed = 0;
  for (const auto& tc : tests) {
    try {
      tc.fn();
      std::cout << "[PASS] " << tc.name << "\n";
      ++passed;
    } catch (const std::exception& ex) {
      std::cerr << "[FAIL] " << tc.name << ": " << ex.what() << "\n";
      return 1;
    }
  }

  std::cout << "SUMMARY: " << passed << "/" << tests.size()
            << " tests PASSED (" << g_assertions_checked
            << " runtime assertions verified).\n";
  return (passed == tests.size()) ? 0 : 1;
}
