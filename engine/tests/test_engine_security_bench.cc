// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
//
// Prism Browser v0.0.1-alpha-b06 — Native C++20 Security Fuzzing & Performance Benchmark
// Links directly against real C++20 implementations in engine/src_overlay/prism/
// and stress-tests:
//   1. 1,000 distinct profile seeds for zero Canvas 2D & WebAudio hash collisions
//      and bit-exact deterministic repeatability.
//   2. Fitts's law cursor trajectory timing monotonicity and smooth acceleration
//      profiles across 100 random start/end pairs.
//   3. Autofill origin-scope isolation across 50+ cross-scheme, cross-port,
//      cross-host, and cross-profile permutations.
//   4. WebAuthn/FIDO2 cross-profile & cross-RP-ID denial and Hardware-Bus
//      default-deny enforcement across all bus surfaces.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "prism/audio/prism_audio_farbler.h"
#include "prism/autofill_vault/prism_autofill_isolation.h"
#include "prism/canvas/prism_canvas_farbler.h"
#include "prism/cursor_biometrics/prism_cursor_biometrics.h"
#include "prism/hardware_bus/prism_nfc_serial_midi_guard.h"
#include "prism/webauthn_fido2/prism_webauthn_fido2_guard.h"

namespace {

using Clock = std::chrono::steady_clock;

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

double ElapsedMs(Clock::time_point start, Clock::time_point end) {
  return std::chrono::duration<double, std::milli>(end - start).count();
}

// Deterministic SplitMix64 helper for generating fuzzing inputs/seeds.
std::uint64_t NextSplitMix64(std::uint64_t& state) noexcept {
  state += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = state;
  z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31U);
}

struct BufferDigestHash {
  std::size_t operator()(const prism::canvas::BufferDigest& d) const noexcept {
    const std::uint64_t mixed =
        d.hi ^ (d.lo + 0x9E3779B97F4A7C15ULL + (d.hi << 6U) + (d.hi >> 2U));
    return static_cast<std::size_t>(mixed);
  }
};

// Builds a deterministic RGBA test image containing a rich non-uniform gradient,
// plus transparent, pure black, and pure white edge pixels.
std::vector<std::uint8_t> MakeTestRgbaBuffer(std::uint32_t width,
                                             std::uint32_t height) {
  std::vector<std::uint8_t> buf(static_cast<std::size_t>(width) * height * 4U);
  for (std::uint32_t y = 0; y < height; ++y) {
    for (std::uint32_t x = 0; x < width; ++x) {
      const std::size_t idx = (static_cast<std::size_t>(y) * width + x) * 4U;
      buf[idx + 0] = static_cast<std::uint8_t>(16U + (x * 3U + y) % 220U);
      buf[idx + 1] = static_cast<std::uint8_t>(24U + (y * 5U + x * 2U) % 210U);
      buf[idx + 2] = static_cast<std::uint8_t>(32U + ((x + y) * 7U) % 200U);
      buf[idx + 3] = 255U;
    }
  }
  // Pixel (0, 0): fully transparent.
  buf[0] = 100U;
  buf[1] = 110U;
  buf[2] = 120U;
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
// Benchmark 1: 1,000-Seed Canvas 2D & WebAudio Collision + Determinism Stress
// -----------------------------------------------------------------------------
void BenchCanvasAndAudio1000Seeds() {
  constexpr std::size_t kSeedCount = 1000U;
  std::vector<std::uint64_t> seeds;
  seeds.reserve(kSeedCount);
  std::uint64_t rng_state = 0x505249534D563036ULL;
  for (std::size_t i = 0; i < kSeedCount; ++i) {
    seeds.push_back(NextSplitMix64(rng_state));
  }

  // --- Part A: Canvas 2D Farbler (1,000 seeds x 2 runs for determinism) ---
  {
    using namespace prism::canvas;

    constexpr std::uint32_t kW = 64;
    constexpr std::uint32_t kH = 32;
    const auto original = MakeTestRgbaBuffer(kW, kH);
    const PixelBufferView orig_view{original, kW, kH, 0};
    const auto orig_digest = CanvasFarbler::ComputeBufferDigest(orig_view);

    CanvasFarbler farbler(FarbleConfig{8U, true});
    std::unordered_set<BufferDigest, BufferDigestHash> digests;
    digests.reserve(kSeedCount * 2U);

    std::vector<std::uint8_t> buf_a(original.size());
    std::vector<std::uint8_t> buf_b(original.size());

    const auto t0 = Clock::now();
    std::uint64_t total_perturbed_pixels = 0;
    for (std::size_t i = 0; i < kSeedCount; ++i) {
      const std::uint64_t seed = seeds[i];
      std::copy(original.begin(), original.end(), buf_a.begin());
      std::copy(original.begin(), original.end(), buf_b.begin());

      const auto stats_a = farbler.FarbleInPlace(
          MutablePixelBufferView{buf_a, kW, kH, 0}, seed,
          "https://bench-canvas.example", CanvasSurface::kMainThreadCanvas);
      const auto stats_b = farbler.FarbleInPlace(
          MutablePixelBufferView{buf_b, kW, kH, 0}, seed,
          "https://bench-canvas.example", CanvasSurface::kMainThreadCanvas);

      // Bit-exact deterministic repeatability.
      PRISM_CHECK(buf_a == buf_b);
      PRISM_CHECK(stats_a.perturbed_pixels > 0U);
      PRISM_CHECK(stats_a.perturbed_pixels == stats_b.perturbed_pixels);
      total_perturbed_pixels += stats_a.perturbed_pixels;

      const auto digest_a =
          CanvasFarbler::ComputeBufferDigest(PixelBufferView{buf_a, kW, kH, 0});
      const auto digest_b =
          CanvasFarbler::ComputeBufferDigest(PixelBufferView{buf_b, kW, kH, 0});
      PRISM_CHECK(digest_a == digest_b);
      PRISM_CHECK(!(digest_a == orig_digest));

      // Bounded visual delta check on every 25th seed + first/last.
      if (i == 0U || i + 1U == kSeedCount || (i % 25U) == 0U) {
        const auto delta = CanvasFarbler::VerifyVisualDelta(
            orig_view, PixelBufferView{buf_a, kW, kH, 0});
        PRISM_CHECK(delta.valid);
        PRISM_CHECK(delta.max_rgb_delta <= 1U);
        PRISM_CHECK(delta.max_alpha_delta == 0U);
      }

      const bool inserted = digests.insert(digest_a).second;
      PRISM_CHECK(inserted);
    }
    const auto t1 = Clock::now();
    const double ms = ElapsedMs(t0, t1);
    const double us_per_run = (ms * 1000.0) / static_cast<double>(kSeedCount * 2U);

    PRISM_CHECK(digests.size() == kSeedCount);
    std::cout << "  [METRIC] Canvas 2D (1,000 seeds x 2 runs = 2,000 ops, 64x32 RGBA): "
              << std::fixed << std::setprecision(2) << ms << " ms ("
              << us_per_run << " us/op, " << digests.size() << "/" << kSeedCount
              << " unique digests, 0 collisions, avg_perturbed_px="
              << (static_cast<double>(total_perturbed_pixels) /
                  static_cast<double>(kSeedCount))
              << ")\n";
  }

  // --- Part B: WebAudio Farbler (1,000 seeds x 2 runs for determinism) ---
  {
    using namespace prism::audio;

    constexpr std::size_t kSamples = 512U;
    std::vector<float> base_pcm(kSamples);
    for (std::size_t i = 0; i < kSamples; ++i) {
      base_pcm[i] = 0.45f * std::sin(static_cast<float>(i) * 0.043f) +
                    0.20f * std::cos(static_cast<float>(i) * 0.117f);
    }
    const std::uint64_t base_pcm_hash = HashFloatBuffer(base_pcm);

    constexpr std::size_t kByteBins = 256U;
    std::vector<std::uint8_t> base_bytes(kByteBins);
    for (std::size_t i = 0; i < kByteBins; ++i) {
      base_bytes[i] = static_cast<std::uint8_t>((i * 3U + 17U) & 0xFFU);
    }
    const std::uint64_t base_byte_hash = HashByteBuffer(base_bytes);

    AudioFarbler farbler(FarbleConfig{1e-6f, 0.125, true});
    std::unordered_set<std::uint64_t> pcm_hashes;
    std::unordered_set<std::uint64_t> byte_hashes;
    pcm_hashes.reserve(kSeedCount * 2U);
    byte_hashes.reserve(kSeedCount * 2U);

    std::vector<float> pcm_a(kSamples);
    std::vector<float> pcm_b(kSamples);
    std::vector<std::uint8_t> bytes_a(kByteBins);
    std::vector<std::uint8_t> bytes_b(kByteBins);

    const auto t0 = Clock::now();
    float max_observed_eps = 0.0f;
    for (std::size_t i = 0; i < kSeedCount; ++i) {
      const FarbleContext ctx{seeds[i], "https://bench-audio.example", 48000.0, 0};

      std::copy(base_pcm.begin(), base_pcm.end(), pcm_a.begin());
      std::copy(base_pcm.begin(), base_pcm.end(), pcm_b.begin());
      farbler.FarbleChannelData(pcm_a, ctx);
      farbler.FarbleChannelData(pcm_b, ctx);

      PRISM_CHECK(pcm_a == pcm_b);
      const std::uint64_t h_a = HashFloatBuffer(pcm_a);
      const std::uint64_t h_b = HashFloatBuffer(pcm_b);
      PRISM_CHECK(h_a == h_b);
      PRISM_CHECK(h_a != base_pcm_hash);
      PRISM_CHECK(pcm_hashes.insert(h_a).second);

      // Verify strict epsilon bound on sample check cadence.
      if (i == 0U || i + 1U == kSeedCount || (i % 25U) == 0U) {
        for (std::size_t s = 0; s < kSamples; ++s) {
          const float diff = std::fabs(pcm_a[s] - base_pcm[s]);
          if (diff > max_observed_eps) {
            max_observed_eps = diff;
          }
          PRISM_CHECK(diff <= 1e-6f + std::numeric_limits<float>::epsilon());
        }
      }

      // Byte frequency bins determinism & zero collisions.
      std::copy(base_bytes.begin(), base_bytes.end(), bytes_a.begin());
      std::copy(base_bytes.begin(), base_bytes.end(), bytes_b.begin());
      farbler.FarbleByteFrequencyData(bytes_a, ctx);
      farbler.FarbleByteFrequencyData(bytes_b, ctx);
      PRISM_CHECK(bytes_a == bytes_b);
      const std::uint64_t bh = HashByteBuffer(bytes_a);
      PRISM_CHECK(bh != base_byte_hash);
      PRISM_CHECK(byte_hashes.insert(bh).second);
    }
    const auto t1 = Clock::now();
    const double ms = ElapsedMs(t0, t1);
    const double us_per_run = (ms * 1000.0) / static_cast<double>(kSeedCount * 2U);

    PRISM_CHECK(pcm_hashes.size() == kSeedCount);
    PRISM_CHECK(byte_hashes.size() == kSeedCount);
    std::cout << "  [METRIC] WebAudio (1,000 seeds x 2 runs, 512f PCM + 256B FFT): "
              << std::fixed << std::setprecision(2) << ms << " ms ("
              << us_per_run << " us/pair, " << pcm_hashes.size() << "/"
              << kSeedCount << " unique PCM hashes, " << byte_hashes.size() << "/"
              << kSeedCount << " unique byte hashes, 0 collisions, max_eps="
              << std::scientific << std::setprecision(2) << max_observed_eps
              << std::fixed << ")\n";
  }
}

// -----------------------------------------------------------------------------
// Benchmark 2: Fitts's Law Trajectory Monotonicity & Smooth Acceleration (100 Pairs)
// -----------------------------------------------------------------------------
void BenchCursorTrajectory100Pairs() {
  using namespace prism::cursor_biometrics;

  CursorTrajectoryGenerator traj;

  // Verify global Fitts's Law monotonicity across distance and width sweeps.
  double prev_dist_dur = -1.0;
  for (double dist = 10.0; dist <= 2000.0; dist += 35.0) {
    const double d = traj.EstimateFittsDurationMs(dist, 24.0);
    PRISM_CHECK(d >= prev_dist_dur);
    PRISM_CHECK(d >= traj.config().min_duration_ms);
    PRISM_CHECK(d <= traj.config().max_duration_ms);
    prev_dist_dur = d;
  }

  double prev_width_dur = std::numeric_limits<double>::infinity();
  for (double width = 8.0; width <= 256.0; width += 8.0) {
    const double d = traj.EstimateFittsDurationMs(500.0, width);
    PRISM_CHECK(d <= prev_width_dur);
    prev_width_dur = d;
  }

  // Generate 100 random start/end pairs across a 1920x1080 viewport.
  constexpr std::size_t kPairCount = 100U;
  SessionRng pair_rng(0xF1775B06ULL, 101ULL);

  std::size_t total_samples = 0;
  std::size_t min_samples = std::numeric_limits<std::size_t>::max();
  std::size_t max_samples = 0;
  double max_peak_velocity = 0.0;
  double max_abs_accel = 0.0;
  std::size_t bell_profile_verified = 0;

  const auto t0 = Clock::now();
  for (std::size_t p = 0; p < kPairCount; ++p) {
    Point2D start{pair_rng.Uniform(10.0, 1910.0), pair_rng.Uniform(10.0, 1070.0)};
    Point2D end{pair_rng.Uniform(10.0, 1910.0), pair_rng.Uniform(10.0, 1070.0)};
    // Guarantee non-trivial movement distance (>= 35 px) for meaningful velocity/accel checks.
    while (std::hypot(end.x - start.x, end.y - start.y) < 35.0) {
      end = {pair_rng.Uniform(10.0, 1910.0), pair_rng.Uniform(10.0, 1070.0)};
    }
    const double dist = std::hypot(end.x - start.x, end.y - start.y);
    const double target_width = pair_rng.Uniform(12.0, 88.0);
    const double start_time = 100.0 + static_cast<double>(p) * 50.0;
    const std::uint64_t traj_seed = 0xC0FFEE0000ULL + static_cast<std::uint64_t>(p);

    SessionRng r1(traj_seed, 7ULL);
    SessionRng r2(traj_seed, 7ULL);
    const auto path = traj.Generate(start, end, r1, start_time, target_width);
    const auto path_repeat = traj.Generate(start, end, r2, start_time, target_width);

    // Determinism & minimum sample count.
    PRISM_CHECK(path.size() >= 5U);
    PRISM_CHECK(path.size() == path_repeat.size());
    for (std::size_t i = 0; i < path.size(); ++i) {
      PRISM_CHECK(path[i].x == path_repeat[i].x);
      PRISM_CHECK(path[i].y == path_repeat[i].y);
      PRISM_CHECK(path[i].timestamp_ms == path_repeat[i].timestamp_ms);
    }

    // Exact endpoint convergence.
    PRISM_CHECK(std::fabs(path.front().x - start.x) < 1e-9);
    PRISM_CHECK(std::fabs(path.front().y - start.y) < 1e-9);
    PRISM_CHECK(std::fabs(path.back().x - end.x) < 1e-9);
    PRISM_CHECK(std::fabs(path.back().y - end.y) < 1e-9);
    PRISM_CHECK(std::fabs(path.front().timestamp_ms - start_time) < 1e-9);
    PRISM_CHECK(path.front().velocity_px_per_s == 0.0);

    // Total duration stays within configured bounds.
    const double total_dur_ms = path.back().timestamp_ms - path.front().timestamp_ms;
    PRISM_CHECK(total_dur_ms >= traj.config().min_duration_ms - 1e-6);
    PRISM_CHECK(total_dur_ms <= traj.config().max_duration_ms + 1e-6);

    // Timestamp monotonicity, finite velocity, bounded acceleration, no teleport steps.
    double peak_vel = 0.0;
    double mean_vel = dist / (total_dur_ms * 0.001);
    for (std::size_t i = 1; i < path.size(); ++i) {
      const double dt_ms = path[i].timestamp_ms - path[i - 1].timestamp_ms;
      PRISM_CHECK(dt_ms > 0.0);
      PRISM_CHECK(std::isfinite(path[i].x) && std::isfinite(path[i].y));
      PRISM_CHECK(std::isfinite(path[i].velocity_px_per_s));
      PRISM_CHECK(path[i].velocity_px_per_s >= 0.0);

      if (path[i].velocity_px_per_s > peak_vel) {
        peak_vel = path[i].velocity_px_per_s;
      }

      // No single step should jump more than 45% of total straight-line distance.
      const double seg_len = std::hypot(path[i].x - path[i - 1].x,
                                        path[i].y - path[i - 1].y);
      PRISM_CHECK(seg_len < dist * 0.45);

      if (i >= 2U) {
        const double dt_s = dt_ms * 0.001;
        const double accel =
            (path[i].velocity_px_per_s - path[i - 1].velocity_px_per_s) / dt_s;
        PRISM_CHECK(std::isfinite(accel));
        const double abs_accel = std::fabs(accel);
        if (abs_accel > max_abs_accel) {
          max_abs_accel = abs_accel;
        }
        // Smoothness bound: acceleration must remain physically bounded
        // (well below discontinuous impulse spikes).
        PRISM_CHECK(abs_accel < 2.5e6);
      }
    }

    // Peak velocity should stay within a realistic multiple of average velocity
    // (minimum-jerk bell curve has peak/mean ~ 1.875, plus curvature/overshoot/tremor margin).
    PRISM_CHECK(peak_vel > 0.0);
    PRISM_CHECK(peak_vel < std::max(mean_vel * 8.0, 2000.0));

    // For longer movements with enough samples, verify bell-shaped acceleration/deceleration
    // (peak speed occurs inside the trajectory and exceeds the initial/terminal sample speeds).
    if (path.size() >= 15U && dist >= 100.0) {
      PRISM_CHECK(peak_vel > path[1].velocity_px_per_s);
      PRISM_CHECK(peak_vel > path.back().velocity_px_per_s);
      ++bell_profile_verified;
    }

    total_samples += path.size();
    min_samples = std::min(min_samples, path.size());
    max_samples = std::max(max_samples, path.size());
    max_peak_velocity = std::max(max_peak_velocity, peak_vel);
  }
  const auto t1 = Clock::now();
  const double ms = ElapsedMs(t0, t1);

  PRISM_CHECK(bell_profile_verified > 0U);
  std::cout << "  [METRIC] Cursor Biometrics (100 random pairs x 2 runs): "
            << std::fixed << std::setprecision(2) << ms << " ms ("
            << total_samples << " total samples, min/max=" << min_samples << "/"
            << max_samples << ", bell_profiles=" << bell_profile_verified
            << ", max_peak_v=" << max_peak_velocity << " px/s, max_|a|="
            << max_abs_accel << " px/s^2)\n";
}

// -----------------------------------------------------------------------------
// Benchmark 3: Autofill Origin-Scope Isolation Fuzzing (50+ Permutations)
// -----------------------------------------------------------------------------
void FuzzAutofillOriginIsolation50Plus() {
  using namespace prism::autofill_vault;

  AutofillIsolationVault vault;

  // Populate 3 distinct profiles across 3 distinct origins.
  {
    CredentialEntry e;
    e.record_id = "rec-alpha-bank";
    e.scope = {"prof-alpha", "HTTPS", "Vault.Bank.Example", 443};
    e.username = SecureString("alpha_user");
    e.email = SecureString("alpha@bank.example");
    e.password = SecureString("Alpha$ecret!2026");
    e.otp = SecureString("482910");
    PRISM_CHECK(vault.StoreCredential(std::move(e), 1000));
  }
  {
    CredentialEntry e;
    e.record_id = "rec-beta-corp";
    e.scope = {"prof-beta", "https", "app.corp.example", 8443};
    e.username = SecureString("beta_admin");
    e.email = SecureString("beta@corp.example");
    e.password = SecureString("Beta#Vault99!");
    e.otp = SecureString("771204");
    PRISM_CHECK(vault.StoreCredential(std::move(e), 1001));
  }
  {
    CredentialEntry e;
    e.record_id = "rec-gamma-local";
    e.scope = {"prof-gamma", "http", "localhost", 3000};
    e.username = SecureString("gamma_dev");
    e.email = SecureString("gamma@localhost");
    e.password = SecureString("GammaLocal#3000");
    e.otp = SecureString("112233");
    PRISM_CHECK(vault.StoreCredential(std::move(e), 1002));
  }

  struct FuzzCase {
    std::string profile;
    std::string scheme;
    std::string host;
    std::uint16_t port;
    bool cross_origin_subframe;
    bool has_gesture;
    const char* category;
  };

  std::vector<FuzzCase> cases;
  cases.reserve(64U);

  // (A) 12 Cross-scheme permutations against prof-alpha's vault.bank.example
  const std::array<std::string, 12> bad_schemes = {
      "http", "ftp", "ftps", "ws", "wss", "file",
      "data", "blob", "chrome", "about", "javascript", "mailto"};
  for (const auto& sc : bad_schemes) {
    const std::uint16_t port = (sc == "http") ? 80U : 443U;
    cases.push_back({"prof-alpha", sc, "vault.bank.example", port, false, true,
                     "cross-scheme"});
  }

  // (B) 14 Cross-port permutations on matching host & scheme
  const std::array<std::uint16_t, 10> alpha_bad_ports = {
      80, 81, 442, 444, 8080, 8443, 8444, 9000, 9443, 65535};
  for (std::uint16_t port : alpha_bad_ports) {
    cases.push_back({"prof-alpha", "https", "vault.bank.example", port, false,
                     true, "cross-port"});
  }
  const std::array<std::uint16_t, 4> beta_bad_ports = {443, 80, 8442, 8444};
  for (std::uint16_t port : beta_bad_ports) {
    cases.push_back({"prof-beta", "https", "app.corp.example", port, false,
                     true, "cross-port"});
  }

  // (C) 14 Cross-profile permutations on exact matching origins
  const std::array<std::string, 8> wrong_profiles_for_alpha = {
      "prof-beta", "prof-gamma", "prof-delta", "prof-alpha-2",
      "PROF-ALPHA", "prof-alpha ", "default", "guest"};
  for (const auto& wp : wrong_profiles_for_alpha) {
    cases.push_back({wp, "https", "vault.bank.example", 443, false, true,
                     "cross-profile"});
  }
  const std::array<std::string, 4> wrong_profiles_for_beta = {
      "prof-alpha", "prof-gamma", "prof-epsilon", "PROF-BETA"};
  for (const auto& wp : wrong_profiles_for_beta) {
    cases.push_back({wp, "https", "app.corp.example", 8443, false, true,
                     "cross-profile"});
  }
  cases.push_back({"prof-alpha", "http", "localhost", 3000, false, true,
                   "cross-profile"});
  cases.push_back({"prof-beta", "http", "localhost", 3000, false, true,
                   "cross-profile"});

  // (D) 10 Cross-host / subdomain / suffix spoofing permutations
  const std::array<std::string, 10> spoof_hosts = {
      "evil.vault.bank.example", "vault.bank.example.evil.com",
      "bank.example", "login.bank.example", "vault-bank.example",
      "vault.bank.example.", "127.0.0.1", "localhost",
      "app.corp.example", "sub.app.corp.example"};
  for (const auto& h : spoof_hosts) {
    cases.push_back({"prof-alpha", "https", h, 443, false, true, "cross-host"});
  }

  // (E) 6 Subframe, missing-gesture & invalid-scope permutations
  cases.push_back({"prof-alpha", "https", "vault.bank.example", 443, true, true,
                   "cross-origin-subframe"});
  cases.push_back({"prof-beta", "https", "app.corp.example", 8443, true, true,
                   "cross-origin-subframe"});
  cases.push_back({"prof-alpha", "https", "vault.bank.example", 443, false, false,
                   "missing-gesture"});
  cases.push_back({"prof-beta", "https", "app.corp.example", 8443, false, false,
                   "missing-gesture"});
  cases.push_back({"prof-alpha", "https", "vault.bank.example", 0, false, true,
                   "invalid-port-zero"});
  cases.push_back({"", "https", "vault.bank.example", 443, false, true,
                   "empty-profile"});

  PRISM_CHECK(cases.size() >= 50U);

  const auto t0 = Clock::now();
  std::uint64_t req_id = 1000;
  std::size_t denied_count = 0;

  for (const auto& fc : cases) {
    FillRequest req;
    req.request_id = ++req_id;
    req.target_scope = {fc.profile, fc.scheme, fc.host, fc.port};
    req.field = {"password", "current-password", "password"};
    req.field.is_cross_origin_subframe = fc.cross_origin_subframe;
    req.has_explicit_user_gesture = fc.has_gesture;
    req.user_gesture_token = fc.has_gesture ? req_id : 0U;
    req.timestamp_ms = static_cast<std::int64_t>(req_id);

    const FillResult res = vault.RequestAutofill(req);
    PRISM_CHECK(!res.Allowed());
    PRISM_CHECK(res.value.Empty());
    ++denied_count;
  }

  // Positive controls: exact same-profile + same-origin + gesture fills succeed
  // and return ONLY the owning profile's secret.
  {
    FillRequest ok_alpha;
    ok_alpha.request_id = ++req_id;
    ok_alpha.target_scope = {"prof-alpha", "https", "vault.bank.example", 443};
    ok_alpha.field = {"password", "current-password", "password"};
    ok_alpha.has_explicit_user_gesture = true;
    ok_alpha.user_gesture_token = 777U;
    const auto res = vault.RequestAutofill(ok_alpha);
    PRISM_CHECK(res.Allowed());
    PRISM_CHECK(ConstantTimeEquals(res.value.View(), "Alpha$ecret!2026"));
    PRISM_CHECK(!ConstantTimeEquals(res.value.View(), "Beta#Vault99!"));
  }
  {
    FillRequest ok_beta;
    ok_beta.request_id = ++req_id;
    ok_beta.target_scope = {"prof-beta", "HTTPS", "APP.CORP.EXAMPLE", 8443};
    ok_beta.field = {"otp", "one-time-code", "text"};
    ok_beta.has_explicit_user_gesture = true;
    ok_beta.user_gesture_token = 778U;
    const auto res = vault.RequestAutofill(ok_beta);
    PRISM_CHECK(res.Allowed());
    PRISM_CHECK(ConstantTimeEquals(res.value.View(), "771204"));
  }
  {
    FillRequest ok_gamma;
    ok_gamma.request_id = ++req_id;
    ok_gamma.target_scope = {"prof-gamma", "http", "localhost", 3000};
    ok_gamma.field = {"password", "current-password", "password"};
    ok_gamma.has_explicit_user_gesture = true;
    ok_gamma.user_gesture_token = 779U;
    const auto res = vault.RequestAutofill(ok_gamma);
    PRISM_CHECK(res.Allowed());
    PRISM_CHECK(ConstantTimeEquals(res.value.View(), "GammaLocal#3000"));
  }

  // Audit log must never leak any stored secret.
  for (const auto& rec : vault.GetAuditLog()) {
    const std::string line = FormatAuditRecord(rec);
    PRISM_CHECK(line.find("Alpha$ecret!2026") == std::string::npos);
    PRISM_CHECK(line.find("Beta#Vault99!") == std::string::npos);
    PRISM_CHECK(line.find("GammaLocal#3000") == std::string::npos);
    PRISM_CHECK(line.find("482910") == std::string::npos);
    PRISM_CHECK(line.find("771204") == std::string::npos);
  }

  const auto t1 = Clock::now();
  const double ms = ElapsedMs(t0, t1);
  PRISM_CHECK(denied_count == cases.size());

  std::cout << "  [METRIC] Autofill Isolation Fuzzing (" << denied_count
            << " adversarial permutations + 3 positive controls): "
            << std::fixed << std::setprecision(3) << ms << " ms ("
            << denied_count << "/" << cases.size()
            << " cross-scheme/port/profile/host denied, 0 secret leaks in audit)\n";
}

// -----------------------------------------------------------------------------
// Benchmark 4: WebAuthn Cross-Profile/Cross-RP-ID & Hardware-Bus Default-Deny
// -----------------------------------------------------------------------------
void FuzzWebAuthnAndHardwareBus() {
  // --- Part A: WebAuthn / FIDO2 Guard ---
  std::size_t webauthn_denied = 0;
  double webauthn_ms = 0.0;
  {
    using namespace prism::webauthn_fido2;

    WebAuthnFido2Guard guard(0xF1D0B062026ULL);

    const std::array<std::string, 5> profiles = {
        "prof-w0", "prof-w1", "prof-w2", "prof-w3", "prof-w4"};
    const std::array<std::string, 4> rp_ids = {
        "bank.example", "sso.corp.example", "cloud.dev.example", "mail.example"};
    const std::array<std::string, 4> spoof_rps = {
        "evil.example", "sub.bank.example", "bank.example.evil", "example"};

    // Verify per-profile AAGUID determinism & pairwise isolation.
    std::array<std::array<std::uint8_t, 16>, 5> aaguids{};
    for (std::size_t i = 0; i < profiles.size(); ++i) {
      aaguids[i] = guard.DeriveProfileAaguid(profiles[i]);
      PRISM_CHECK(aaguids[i] == guard.DeriveProfileAaguid(profiles[i]));
      for (std::size_t j = 0; j < i; ++j) {
        PRISM_CHECK(aaguids[i] != aaguids[j]);
      }
    }

    struct RegisteredCred {
      std::string profile_id;
      std::string rp_id;
      std::string cred_id;
    };
    std::vector<RegisteredCred> creds;

    const auto t0 = Clock::now();
    // Register 1 resident credential per (profile, rp_id) = 20 credentials.
    for (std::size_t pi = 0; pi < profiles.size(); ++pi) {
      for (std::size_t ri = 0; ri < rp_ids.size(); ++ri) {
        MakeCredentialRequest mk;
        mk.profile_id = profiles[pi];
        mk.rp_id = rp_ids[ri];
        mk.user_handle_hex = "u_" + std::to_string(pi) + "_" + std::to_string(ri);
        mk.client_data_hash_hex = "cdh_" + std::to_string(pi * 10U + ri);
        mk.user_present = true;
        mk.user_verified = true;
        mk.uv_policy = UserVerificationPolicy::kRequired;
        mk.rk_policy = ResidentKeyPolicy::kRequired;

        const auto res = guard.MakeCredential(mk);
        PRISM_CHECK(res.Ok());
        PRISM_CHECK(res.attestation_format == "none");
        PRISM_CHECK(res.aaguid == aaguids[pi]);
        PRISM_CHECK(res.sign_count == 1U);
        creds.push_back({profiles[pi], rp_ids[ri], res.credential_id_hex});
      }
    }

    // Fuzz ALL cross-profile assertion attempts (20 creds x 4 other profiles = 80).
    for (const auto& c : creds) {
      for (const auto& other_prof : profiles) {
        if (other_prof == c.profile_id) {
          continue;
        }
        GetAssertionRequest req{
            other_prof, c.rp_id, c.cred_id, "chal_xprof", true, true,
            UserVerificationPolicy::kRequired};
        const auto res = guard.GetAssertion(req);
        PRISM_CHECK(res.status == CtapStatus::kDeniedCrossProfile);
        PRISM_CHECK(res.signature_hex.empty());
        ++webauthn_denied;
      }
    }

    // Fuzz ALL cross-RP-ID assertion attempts (20 creds x (3 other + 4 spoof) = 140).
    for (const auto& c : creds) {
      for (const auto& other_rp : rp_ids) {
        if (other_rp == c.rp_id) {
          continue;
        }
        GetAssertionRequest req{
            c.profile_id, other_rp, c.cred_id, "chal_xrp", true, true,
            UserVerificationPolicy::kRequired};
        const auto res = guard.GetAssertion(req);
        PRISM_CHECK(res.status == CtapStatus::kDeniedCrossRpId);
        PRISM_CHECK(res.signature_hex.empty());
        ++webauthn_denied;
      }
      for (const auto& spoof_rp : spoof_rps) {
        GetAssertionRequest req{
            c.profile_id, spoof_rp, c.cred_id, "chal_spoof", true, true,
            UserVerificationPolicy::kRequired};
        const auto res = guard.GetAssertion(req);
        PRISM_CHECK(res.status == CtapStatus::kDeniedCrossRpId);
        PRISM_CHECK(res.signature_hex.empty());
        ++webauthn_denied;
      }
    }

    // Fuzz resident-key discovery across spoof RPs, unknown profile, and unknown tuple.
    for (const auto& spoof_rp : spoof_rps) {
      GetAssertionRequest req{
          "prof-w0", spoof_rp, "", "chal_rk", true, true,
          UserVerificationPolicy::kRequired};
      const auto res = guard.GetAssertion(req);
      PRISM_CHECK(res.status == CtapStatus::kDeniedCrossRpId);
      PRISM_CHECK(res.signature_hex.empty());
      ++webauthn_denied;
    }
    {
      GetAssertionRequest req{
          "prof-ghost", "bank.example", "", "chal_ghost", true, true,
          UserVerificationPolicy::kRequired};
      const auto res = guard.GetAssertion(req);
      PRISM_CHECK(res.status == CtapStatus::kDeniedCrossProfile);
      PRISM_CHECK(res.signature_hex.empty());
      ++webauthn_denied;
    }
    {
      GetAssertionRequest req{
          "prof-ghost", "unregistered.example", "", "chal_none", true, true,
          UserVerificationPolicy::kRequired};
      const auto res = guard.GetAssertion(req);
      PRISM_CHECK(res.status == CtapStatus::kDeniedNotFound);
      PRISM_CHECK(res.signature_hex.empty());
      ++webauthn_denied;
    }

    // Fuzz UP/UV enforcement.
    {
      GetAssertionRequest no_up{
          creds[0].profile_id, creds[0].rp_id, creds[0].cred_id, "chal_up",
          false, true, UserVerificationPolicy::kRequired};
      PRISM_CHECK(guard.GetAssertion(no_up).status ==
                  CtapStatus::kDeniedUserPresenceRequired);
      ++webauthn_denied;

      GetAssertionRequest no_uv{
          creds[0].profile_id, creds[0].rp_id, creds[0].cred_id, "chal_uv",
          true, false, UserVerificationPolicy::kRequired};
      PRISM_CHECK(guard.GetAssertion(no_uv).status ==
                  CtapStatus::kDeniedUserVerificationRequired);
      ++webauthn_denied;
    }

    // Positive control: legitimate assertion succeeds, increments sign_count, rotates signature.
    {
      GetAssertionRequest ok{
          creds[0].profile_id, creds[0].rp_id, creds[0].cred_id, "chal_ok",
          true, true, UserVerificationPolicy::kRequired};
      const auto a1 = guard.GetAssertion(ok);
      const auto a2 = guard.GetAssertion(ok);
      PRISM_CHECK(a1.Ok() && a2.Ok());
      PRISM_CHECK(a1.sign_count == 2U && a2.sign_count == 3U);
      PRISM_CHECK(a1.signature_hex != a2.signature_hex);
      PRISM_CHECK((a1.flags & 0x05U) == 0x05U);
    }

    const auto t1 = Clock::now();
    webauthn_ms = ElapsedMs(t0, t1);
  }

  // --- Part B: Hardware-Bus Default-Deny across all 4 surfaces ---
  std::size_t hw_checks = 0;
  double hw_ms = 0.0;
  {
    using namespace prism::hardware_bus;

    const std::array<BusSurface, 4> surfaces = {
        BusSurface::kWebNfc, BusSurface::kWebSerial,
        BusSurface::kWebMidi, BusSurface::kWebXr};
    const std::array<std::string_view, 3> profiles = {
        "prof-a", "prof-b", "prof-c"};
    const std::array<std::string_view, 5> origins = {
        "https://trusted.example", "https://flasher.example",
        "http://localhost:8080", "http://insecure.example", ""};

    const auto t0 = Clock::now();
    HardwareBusIsolationGuard guard;  // Default must be kBlockAll for every surface.

    // 1. Default-deny fuzzing: 4 surfaces x 3 profiles x 5 origins x 4 (gesture, secure) = 240 checks.
    for (BusSurface s : surfaces) {
      PRISM_CHECK(guard.GetSurfacePolicy(s) == BusPolicyMode::kBlockAll);
      for (std::string_view prof : profiles) {
        for (std::string_view origin : origins) {
          for (bool gesture : {false, true}) {
            for (bool secure : {false, true}) {
              const auto dec = guard.EvaluateRequest(prof, origin, s, gesture, secure);
              PRISM_CHECK(!dec.allowed);
              PRISM_CHECK(!dec.expose_virtual_empty);
              ++hw_checks;
            }
          }
          PRISM_CHECK(guard.EnumerateDevices(prof, origin, s).empty());
        }
      }
    }

    // 2. VirtualizeEmpty across all 4 surfaces: exposes empty virtual device list.
    for (BusSurface s : surfaces) {
      guard.SetSurfacePolicy(s, BusPolicyMode::kVirtualizeEmpty);
      const auto dec =
          guard.EvaluateRequest("prof-a", "https://trusted.example", s, false, true);
      PRISM_CHECK(dec.allowed && dec.expose_virtual_empty);
      PRISM_CHECK(guard.EnumerateDevices("prof-a", "https://trusted.example", s).empty());
      ++hw_checks;
    }

    // 3. AllowlistedOnly strict tuple isolation across all 4 surfaces.
    for (BusSurface s : surfaces) {
      guard.SetSurfacePolicy(s, BusPolicyMode::kAllowlistedOnly);
    }
    guard.AllowOriginForProfile("prof-a", "https://flasher.example",
                                BusSurface::kWebSerial);
    guard.AllowOriginForProfile("prof-b", "https://synth.example",
                                BusSurface::kWebMidi);

    for (BusSurface s : surfaces) {
      // Exact allowlisted tuple requires BOTH gesture and secure context.
      const bool expect_a_flasher = (s == BusSurface::kWebSerial);
      PRISM_CHECK(guard.EvaluateRequest("prof-a", "https://flasher.example", s, true, true)
                      .allowed == expect_a_flasher);
      PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://flasher.example", s, false, true)
                       .allowed);
      PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://flasher.example", s, true, false)
                       .allowed);
      // Cross-profile & cross-origin must always be denied.
      PRISM_CHECK(!guard.EvaluateRequest("prof-b", "https://flasher.example", s, true, true)
                       .allowed);
      PRISM_CHECK(!guard.EvaluateRequest("prof-c", "https://flasher.example", s, true, true)
                       .allowed);
      PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://other.example", s, true, true)
                       .allowed);
      hw_checks += 6U;
    }

    PRISM_CHECK(guard.EnumerateDevices("prof-a", "https://flasher.example",
                                       BusSurface::kWebSerial)
                    .size() == 1U);
    PRISM_CHECK(guard.EnumerateDevices("prof-b", "https://flasher.example",
                                       BusSurface::kWebSerial)
                    .empty());

    // Revoking prof-a leaves prof-b's WebMIDI allowlist intact.
    guard.RevokeProfile("prof-a");
    PRISM_CHECK(!guard.EvaluateRequest("prof-a", "https://flasher.example",
                                       BusSurface::kWebSerial, true, true)
                     .allowed);
    PRISM_CHECK(guard.EvaluateRequest("prof-b", "https://synth.example",
                                      BusSurface::kWebMidi, true, true)
                    .allowed);
    hw_checks += 2U;

    const auto t1 = Clock::now();
    hw_ms = ElapsedMs(t0, t1);
  }

  std::cout << "  [METRIC] WebAuthn Fuzzing (" << webauthn_denied
            << " cross-profile/cross-RP/UP/UV denials): " << std::fixed
            << std::setprecision(3) << webauthn_ms << " ms\n";
  std::cout << "  [METRIC] Hardware-Bus Fuzzing (" << hw_checks
            << " evaluations across 4 surfaces [NFC/Serial/MIDI/XR]): "
            << std::fixed << std::setprecision(3) << hw_ms << " ms\n";
}

struct BenchCase {
  const char* name;
  void (*fn)();
};

}  // namespace

int main() {
  const std::array<BenchCase, 4> suites = {{
      {"01_canvas_audio_1000_seed_collision_and_determinism",
       BenchCanvasAndAudio1000Seeds},
      {"02_cursor_fitts_monotonicity_and_smooth_accel_100_pairs",
       BenchCursorTrajectory100Pairs},
      {"03_autofill_origin_scope_isolation_fuzz_50_plus",
       FuzzAutofillOriginIsolation50Plus},
      {"04_webauthn_and_hardware_bus_default_deny_fuzz",
       FuzzWebAuthnAndHardwareBus},
  }};

  const auto total_t0 = Clock::now();
  std::size_t passed = 0;
  for (const auto& tc : suites) {
    try {
      tc.fn();
      std::cout << "[PASS] " << tc.name << "\n";
      ++passed;
    } catch (const std::exception& ex) {
      std::cerr << "[FAIL] " << tc.name << ": " << ex.what() << "\n";
      return 1;
    }
  }
  const auto total_t1 = Clock::now();

  std::cout << "SUMMARY: " << passed << "/" << suites.size()
            << " security benchmark suites PASSED (" << g_assertions_checked
            << " runtime assertions verified in " << std::fixed
            << std::setprecision(2) << ElapsedMs(total_t0, total_t1) << " ms).\n";
  return (passed == suites.size()) ? 0 : 1;
}
