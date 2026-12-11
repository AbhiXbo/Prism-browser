// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
//
// Prism Browser v0.0.1-alpha-b06 — Multi-Threaded C++20 Concurrency &
// Race-Free Determinism Test Suite
//
// Links directly against the real C++20 implementations in
// engine/src_overlay/prism/ and spawns 8 std::thread workers across 200
// iterations each to concurrently stress:
//   1. Canvas 2D Farbler (shared immutable farbler, bit-exact determinism)
//   2. WebAudio Farbler (shared immutable farbler, PCM/freq determinism)
//   3. Cursor Biometrics & Keystroke Cadence (shared generators, bit-exact)
//   4. Autofill Isolation Vault (single shared mutex-guarded vault under
//      concurrent reads/writes and origin/profile scope enforcement)
//   5. WebAuthn / FIDO2 Guard (shared AAGUID derivation + parallel per-worker
//      credential/assertion isolation & deterministic signatures)
//   6. Hardware-Bus Guard (shared policy/allowlist queries + parallel
//      lifecycle default-deny & tuple isolation)
//   7. Combined all-6-subsystems simultaneous mixed-workload stress.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "prism/audio/prism_audio_farbler.h"
#include "prism/autofill_vault/prism_autofill_isolation.h"
#include "prism/canvas/prism_canvas_farbler.h"
#include "prism/cursor_biometrics/prism_cursor_biometrics.h"
#include "prism/hardware_bus/prism_nfc_serial_midi_guard.h"
#include "prism/webauthn_fido2/prism_webauthn_fido2_guard.h"

namespace {

constexpr std::size_t kWorkerCount = 8U;
constexpr std::size_t kIterationsPerWorker = 200U;

using Clock = std::chrono::steady_clock;

std::atomic<std::size_t> g_assertions_checked{0};

void CheckImpl(bool condition, const char* expr, int line) {
  g_assertions_checked.fetch_add(1U, std::memory_order_relaxed);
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

// Reusable thread-start barrier so all 8 workers launch simultaneously and
// maximize real multi-core contention.
class StartGate {
 public:
  explicit StartGate(std::size_t expected_threads)
      : expected_(expected_threads) {}

  void ArriveAndWait() {
    std::unique_lock<std::mutex> lock(mutex_);
    ++arrived_;
    if (arrived_ >= expected_) {
      cv_.notify_all();
    } else {
      cv_.wait(lock, [this]() { return arrived_ >= expected_; });
    }
  }

 private:
  std::size_t expected_;
  std::size_t arrived_ = 0;
  std::mutex mutex_;
  std::condition_variable cv_;
};

// Launches kWorkerCount threads behind a StartGate, catches any assertion
// failure per worker without calling std::terminate(), joins all threads, and
// rethrows the first worker error if any occurred.
template <typename WorkerFn>
void RunConcurrentWorkers(WorkerFn&& worker_fn) {
  StartGate gate(kWorkerCount);
  std::array<std::string, kWorkerCount> errors{};
  std::atomic<bool> failed{false};
  std::vector<std::thread> threads;
  threads.reserve(kWorkerCount);

  for (std::size_t tid = 0; tid < kWorkerCount; ++tid) {
    threads.emplace_back([&, tid]() {
      try {
        gate.ArriveAndWait();
        worker_fn(tid);
      } catch (const std::exception& ex) {
        errors[tid] = ex.what();
        failed.store(true, std::memory_order_release);
      } catch (...) {
        errors[tid] = "Unknown non-standard exception";
        failed.store(true, std::memory_order_release);
      }
    });
  }

  for (auto& t : threads) {
    t.join();
  }

  if (failed.load(std::memory_order_acquire)) {
    std::ostringstream oss;
    for (std::size_t tid = 0; tid < kWorkerCount; ++tid) {
      if (!errors[tid].empty()) {
        oss << "[worker " << tid << "] " << errors[tid] << "; ";
      }
    }
    throw std::runtime_error(oss.str());
  }
}

// Builds a deterministic RGBA buffer with a gradient, a transparent pixel,
// a pure black pixel, and a pure white pixel.
std::vector<std::uint8_t> MakeTestRgbaBuffer(std::uint32_t width,
                                             std::uint32_t height) {
  std::vector<std::uint8_t> buf(static_cast<std::size_t>(width) * height * 4U);
  for (std::uint32_t y = 0; y < height; ++y) {
    for (std::uint32_t x = 0; x < width; ++x) {
      const std::size_t idx = (static_cast<std::size_t>(y) * width + x) * 4U;
      buf[idx + 0] = static_cast<std::uint8_t>(20U + (x * 3U + y) % 210U);
      buf[idx + 1] = static_cast<std::uint8_t>(30U + (y * 5U + x * 2U) % 200U);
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

std::vector<float> MakeTestPcmBuffer(std::size_t samples) {
  std::vector<float> pcm(samples);
  for (std::size_t i = 0; i < samples; ++i) {
    pcm[i] = 0.5f * std::sin(static_cast<float>(i) * 0.05f);
  }
  return pcm;
}

std::vector<std::uint8_t> MakeTestByteFreqBuffer(std::size_t bins) {
  std::vector<std::uint8_t> buf(bins);
  for (std::size_t i = 0; i < bins; ++i) {
    buf[i] = static_cast<std::uint8_t>(i & 0xFFU);
  }
  return buf;
}

// -----------------------------------------------------------------------------
// Suite 1: Canvas 2D Farbler — 8 Threads x 200 Iterations Concurrent Determinism
// -----------------------------------------------------------------------------
void TestCanvasConcurrentThreadSafety() {
  using namespace prism::canvas;

  constexpr std::uint32_t kW = 64U;
  constexpr std::uint32_t kH = 32U;
  const auto original = MakeTestRgbaBuffer(kW, kH);
  const CanvasFarbler shared_farbler(FarbleConfig{8U, true});

  constexpr std::uint64_t kSharedSeed = 0xC4A05EED00001234ULL;
  constexpr std::string_view kSharedOrigin = "https://shared-canvas.example";

  // Precompute single-threaded golden baselines.
  auto golden_shared_buf = original;
  const auto golden_shared_stats = shared_farbler.FarbleInPlace(
      MutablePixelBufferView{golden_shared_buf, kW, kH, 0}, kSharedSeed,
      kSharedOrigin, CanvasSurface::kOffscreenCanvas);
  const auto golden_shared_digest = CanvasFarbler::ComputeBufferDigest(
      PixelBufferView{golden_shared_buf, kW, kH, 0});
  PRISM_CHECK(golden_shared_stats.perturbed_pixels > 0U);

  struct WorkerGolden {
    std::uint64_t seed = 0;
    std::string origin;
    std::vector<std::uint8_t> farbled_buf;
    BufferDigest digest{};
    FarbleStats stats{};
  };

  std::array<WorkerGolden, kWorkerCount> goldens{};
  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    goldens[w].seed = 0xA100000000000000ULL + (w + 1U) * 0x9E3779B97F4A7C15ULL;
    goldens[w].origin = "https://canvas-w" + std::to_string(w) + ".example";
    goldens[w].farbled_buf = original;
    goldens[w].stats = shared_farbler.FarbleInPlace(
        MutablePixelBufferView{goldens[w].farbled_buf, kW, kH, 0},
        goldens[w].seed, goldens[w].origin, CanvasSurface::kWebWorker);
    goldens[w].digest = CanvasFarbler::ComputeBufferDigest(
        PixelBufferView{goldens[w].farbled_buf, kW, kH, 0});
    PRISM_CHECK(goldens[w].stats.perturbed_pixels > 0U);
    PRISM_CHECK(!(goldens[w].digest == golden_shared_digest));
  }

  RunConcurrentWorkers([&](std::size_t tid) {
    const auto& g = goldens[tid];
    for (std::size_t iter = 0; iter < kIterationsPerWorker; ++iter) {
      // 1) Worker-specific seed & origin on shared farbler.
      auto local_buf = original;
      const auto stats = shared_farbler.FarbleInPlace(
          MutablePixelBufferView{local_buf, kW, kH, 0}, g.seed, g.origin,
          CanvasSurface::kWebWorker);
      PRISM_CHECK(stats.perturbed_pixels == g.stats.perturbed_pixels);
      PRISM_CHECK(stats.perturbed_channels == g.stats.perturbed_channels);
      PRISM_CHECK(stats.skipped_transparent_pixels ==
                  g.stats.skipped_transparent_pixels);
      PRISM_CHECK(stats.skipped_bw_edge_pixels ==
                  g.stats.skipped_bw_edge_pixels);
      PRISM_CHECK(local_buf == g.farbled_buf);

      const auto digest = CanvasFarbler::ComputeBufferDigest(
          PixelBufferView{local_buf, kW, kH, 0});
      PRISM_CHECK(digest == g.digest);

      const auto delta = CanvasFarbler::VerifyVisualDelta(
          PixelBufferView{original, kW, kH, 0},
          PixelBufferView{local_buf, kW, kH, 0});
      PRISM_CHECK(delta.valid);
      PRISM_CHECK(delta.max_rgb_delta <= 1U);
      PRISM_CHECK(delta.max_alpha_delta == 0U);

      // Transparent & pure B/W edge pixels remain intact.
      PRISM_CHECK(local_buf[3] == 0U);
      PRISM_CHECK(local_buf[4] == 0U && local_buf[5] == 0U &&
                  local_buf[6] == 0U);
      PRISM_CHECK(local_buf[8] == 255U && local_buf[9] == 255U &&
                  local_buf[10] == 255U);

      // 2) Shared seed & origin hammered concurrently by all 8 workers.
      auto shared_buf = original;
      const auto s_stats = shared_farbler.FarbleInPlace(
          MutablePixelBufferView{shared_buf, kW, kH, 0}, kSharedSeed,
          kSharedOrigin, CanvasSurface::kOffscreenCanvas);
      PRISM_CHECK(s_stats.perturbed_pixels ==
                  golden_shared_stats.perturbed_pixels);
      PRISM_CHECK(shared_buf == golden_shared_buf);

      const auto unlink = CanvasFarbler::VerifyCrossOriginUnlinkability(
          PixelBufferView{local_buf, kW, kH, 0},
          PixelBufferView{shared_buf, kW, kH, 0});
      PRISM_CHECK(unlink.valid && unlink.unlinkable);
    }
  });
}

// -----------------------------------------------------------------------------
// Suite 2: WebAudio Farbler — 8 Threads x 200 Iterations Concurrent Determinism
// -----------------------------------------------------------------------------
void TestAudioConcurrentThreadSafety() {
  using namespace prism::audio;

  constexpr std::size_t kPcmSamples = 256U;
  constexpr std::size_t kFreqBins = 128U;
  constexpr std::size_t kByteBins = 128U;

  const auto base_pcm = MakeTestPcmBuffer(kPcmSamples);
  std::vector<float> base_freq(kFreqBins, -48.0f);
  base_freq[0] = -100.0f;
  base_freq[1] = -30.0f;
  const auto base_bytes = MakeTestByteFreqBuffer(kByteBins);

  const AudioFarbler shared_farbler(FarbleConfig{1e-6f, 0.125, true});

  struct AudioGolden {
    std::uint64_t seed = 0;
    std::string origin;
    std::vector<float> pcm;
    std::uint64_t pcm_hash = 0;
    std::vector<float> freq;
    std::uint64_t freq_hash = 0;
    std::vector<std::uint8_t> bytes;
    std::uint64_t bytes_hash = 0;
  };

  std::array<AudioGolden, kWorkerCount> goldens{};
  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    goldens[w].seed = 0xB200000000000000ULL + (w + 1U) * 0xBF58476D1CE4E5B9ULL;
    goldens[w].origin = "https://audio-w" + std::to_string(w) + ".example";
    const FarbleContext ctx{goldens[w].seed, goldens[w].origin, 48000.0,
                            static_cast<std::uint32_t>(w % 2U)};
    goldens[w].pcm = base_pcm;
    shared_farbler.FarbleChannelData(goldens[w].pcm, ctx);
    goldens[w].pcm_hash = HashFloatBuffer(goldens[w].pcm);

    goldens[w].freq = base_freq;
    shared_farbler.FarbleFloatFrequencyData(goldens[w].freq, ctx, -100.0f,
                                            -30.0f);
    goldens[w].freq_hash = HashFloatBuffer(goldens[w].freq);

    goldens[w].bytes = base_bytes;
    shared_farbler.FarbleByteFrequencyData(goldens[w].bytes, ctx);
    goldens[w].bytes_hash = HashByteBuffer(goldens[w].bytes);
  }

  // Ensure all 8 workers have distinct PCM hashes.
  for (std::size_t i = 0; i < kWorkerCount; ++i) {
    for (std::size_t j = i + 1U; j < kWorkerCount; ++j) {
      PRISM_CHECK(goldens[i].pcm_hash != goldens[j].pcm_hash);
    }
  }

  RunConcurrentWorkers([&](std::size_t tid) {
    const auto& g = goldens[tid];
    const FarbleContext ctx{g.seed, g.origin, 48000.0,
                            static_cast<std::uint32_t>(tid % 2U)};
    for (std::size_t iter = 0; iter < kIterationsPerWorker; ++iter) {
      auto pcm = base_pcm;
      shared_farbler.FarbleChannelData(pcm, ctx);
      PRISM_CHECK(HashFloatBuffer(pcm) == g.pcm_hash);
      PRISM_CHECK(pcm == g.pcm);
      for (std::size_t i = 0; i < kPcmSamples; ++i) {
        PRISM_CHECK(std::fabs(pcm[i] - base_pcm[i]) <= 1e-6f + 1e-7f);
      }

      auto freq = base_freq;
      shared_farbler.FarbleFloatFrequencyData(freq, ctx, -100.0f, -30.0f);
      PRISM_CHECK(HashFloatBuffer(freq) == g.freq_hash);
      PRISM_CHECK(freq == g.freq);
      for (float v : freq) {
        PRISM_CHECK(v >= -100.0f && v <= -30.0f);
      }

      auto bytes = base_bytes;
      shared_farbler.FarbleByteFrequencyData(bytes, ctx);
      PRISM_CHECK(HashByteBuffer(bytes) == g.bytes_hash);
      PRISM_CHECK(bytes == g.bytes);
      for (std::size_t i = 0; i < kByteBins; ++i) {
        const int delta = std::abs(static_cast<int>(bytes[i]) -
                                   static_cast<int>(base_bytes[i]));
        PRISM_CHECK(delta <= 1);
      }
    }
  });
}

// -----------------------------------------------------------------------------
// Suite 3: Cursor Biometrics — 8 Threads x 200 Iterations Concurrent Determinism
// -----------------------------------------------------------------------------
void TestCursorBiometricsConcurrentThreadSafety() {
  using namespace prism::cursor_biometrics;

  const CursorTrajectoryGenerator shared_traj;
  const KeystrokeCadenceGenerator shared_keys;

  struct BiometricsGolden {
    std::uint64_t seed = 0;
    Point2D start{};
    Point2D end{};
    std::string text;
    std::vector<CursorSample> path;
    std::vector<KeystrokeEvent> events;
  };

  std::array<BiometricsGolden, kWorkerCount> goldens{};
  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    goldens[w].seed = 0xC300000000000000ULL + (w + 1U) * 0x94D049BB133111EBULL;
    goldens[w].start = {20.0 + static_cast<double>(w) * 15.0,
                        30.0 + static_cast<double>(w) * 10.0};
    goldens[w].end = {620.0 + static_cast<double>(w) * 25.0,
                      410.0 + static_cast<double>(w) * 18.0};
    goldens[w].text = "PrismWorker" + std::to_string(w) + "!";

    SessionRng rng_t(goldens[w].seed, static_cast<std::uint64_t>(w + 1U));
    goldens[w].path = shared_traj.Generate(goldens[w].start, goldens[w].end,
                                           rng_t, 100.0, 28.0);
    PRISM_CHECK(goldens[w].path.size() >= 15U);

    SessionRng rng_k(goldens[w].seed ^ 0x55AA55AAULL,
                     static_cast<std::uint64_t>(w + 17U));
    goldens[w].events =
        shared_keys.GenerateSequence(goldens[w].text, rng_k, 50.0);
    PRISM_CHECK(goldens[w].events.size() == goldens[w].text.size());
  }

  RunConcurrentWorkers([&](std::size_t tid) {
    const auto& g = goldens[tid];
    for (std::size_t iter = 0; iter < kIterationsPerWorker; ++iter) {
      SessionRng rng_t(g.seed, static_cast<std::uint64_t>(tid + 1U));
      const auto path =
          shared_traj.Generate(g.start, g.end, rng_t, 100.0, 28.0);
      PRISM_CHECK(path.size() == g.path.size());
      for (std::size_t i = 0; i < path.size(); ++i) {
        PRISM_CHECK(path[i].x == g.path[i].x);
        PRISM_CHECK(path[i].y == g.path[i].y);
        PRISM_CHECK(path[i].timestamp_ms == g.path[i].timestamp_ms);
        PRISM_CHECK(path[i].velocity_px_per_s == g.path[i].velocity_px_per_s);
        if (i > 0U) {
          PRISM_CHECK(path[i].timestamp_ms > path[i - 1U].timestamp_ms);
        }
      }
      PRISM_CHECK(std::fabs(path.front().x - g.start.x) < 1e-9);
      PRISM_CHECK(std::fabs(path.front().y - g.start.y) < 1e-9);
      PRISM_CHECK(std::fabs(path.back().x - g.end.x) < 1e-9);
      PRISM_CHECK(std::fabs(path.back().y - g.end.y) < 1e-9);

      SessionRng rng_k(g.seed ^ 0x55AA55AAULL,
                       static_cast<std::uint64_t>(tid + 17U));
      const auto events = shared_keys.GenerateSequence(g.text, rng_k, 50.0);
      PRISM_CHECK(events.size() == g.events.size());
      for (std::size_t i = 0; i < events.size(); ++i) {
        PRISM_CHECK(events[i].key == g.events[i].key);
        PRISM_CHECK(events[i].key_down_ms == g.events[i].key_down_ms);
        PRISM_CHECK(events[i].key_up_ms == g.events[i].key_up_ms);
        PRISM_CHECK(events[i].dwell_ms == g.events[i].dwell_ms);
        PRISM_CHECK(events[i].flight_ms == g.events[i].flight_ms);
        PRISM_CHECK(events[i].key_up_ms > events[i].key_down_ms);
        if (i > 0U) {
          PRISM_CHECK(events[i].key_down_ms > events[i - 1U].key_down_ms);
        }
      }
    }
  });
}

// -----------------------------------------------------------------------------
// Suite 4: Autofill Vault — Single Shared Vault Hammered by 8 Threads x 200
// -----------------------------------------------------------------------------
void TestAutofillVaultConcurrentThreadSafety() {
  using namespace prism::autofill_vault;

  IsolationPolicy policy{};
  policy.max_audit_entries = 2048U;
  AutofillIsolationVault shared_vault(policy);

  std::array<std::string, kWorkerCount> profiles{};
  std::array<std::string, kWorkerCount> hosts{};
  std::array<std::string, kWorkerCount> secrets{};
  std::array<std::string, kWorkerCount> usernames{};

  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    profiles[w] = "prof-thread-" + std::to_string(w);
    hosts[w] = "vault-w" + std::to_string(w) + ".bank.example";
    secrets[w] = "Secret#Pass!Worker" + std::to_string(w) + "_2026";
    usernames[w] = "user_worker_" + std::to_string(w);

    CredentialEntry entry;
    entry.record_id = "perm-rec-" + std::to_string(w);
    entry.scope = {profiles[w], "HTTPS", hosts[w], 443U};
    entry.username = SecureString(usernames[w]);
    entry.email = SecureString("w" + std::to_string(w) + "@bank.example");
    entry.password = SecureString(secrets[w]);
    entry.otp = SecureString("10000" + std::to_string(w));
    PRISM_CHECK(shared_vault.StoreCredential(std::move(entry), 1000));
  }

  RunConcurrentWorkers([&](std::size_t tid) {
    const std::size_t peer = (tid + 1U) % kWorkerCount;
    const std::string& my_prof = profiles[tid];
    const std::string& my_host = hosts[tid];
    const std::string& my_secret = secrets[tid];
    const std::string& peer_host = hosts[peer];
    const std::string& peer_secret = secrets[peer];

    for (std::size_t iter = 0; iter < kIterationsPerWorker; ++iter) {
      const std::uint64_t base_req_id =
          static_cast<std::uint64_t>(tid * 10000U + iter * 10U);

      // 1) Valid same-profile, same-origin, explicit-gesture fill.
      FillRequest req_ok;
      req_ok.request_id = base_req_id + 1U;
      req_ok.target_scope = {my_prof, "https", my_host, 443U};
      req_ok.field = {"password", "current-password", "password"};
      req_ok.has_explicit_user_gesture = true;
      req_ok.user_gesture_token = base_req_id + 1U;
      req_ok.preferred_record_id = "perm-rec-" + std::to_string(tid);
      const auto res_ok = shared_vault.RequestAutofill(req_ok);
      PRISM_CHECK(res_ok.Allowed());
      PRISM_CHECK(ConstantTimeEquals(res_ok.value.View(), my_secret));
      PRISM_CHECK(!ConstantTimeEquals(res_ok.value.View(), peer_secret));

      // 2) Cross-profile request for peer's origin MUST be denied.
      FillRequest req_cross_prof = req_ok;
      req_cross_prof.request_id = base_req_id + 2U;
      req_cross_prof.target_scope = {my_prof, "https", peer_host, 443U};
      req_cross_prof.preferred_record_id.clear();
      const auto res_cross = shared_vault.RequestAutofill(req_cross_prof);
      PRISM_CHECK(!res_cross.Allowed());
      PRISM_CHECK(res_cross.value.Empty());

      // 3) Cross-port request MUST be denied.
      FillRequest req_port = req_ok;
      req_port.request_id = base_req_id + 3U;
      req_port.target_scope = {my_prof, "https", my_host, 8443U};
      req_port.preferred_record_id.clear();
      const auto res_port = shared_vault.RequestAutofill(req_port);
      PRISM_CHECK(res_port.status == FillStatus::kDeniedCrossOrigin);
      PRISM_CHECK(res_port.value.Empty());

      // 4) Insecure HTTP for sensitive password field MUST be denied.
      FillRequest req_http = req_ok;
      req_http.request_id = base_req_id + 4U;
      req_http.target_scope = {my_prof, "http", my_host, 80U};
      req_http.preferred_record_id.clear();
      PRISM_CHECK(shared_vault.RequestAutofill(req_http).status ==
                  FillStatus::kDeniedInsecureOrigin);

      // 5) Missing user gesture MUST be denied.
      FillRequest req_no_gesture = req_ok;
      req_no_gesture.request_id = base_req_id + 5U;
      req_no_gesture.has_explicit_user_gesture = false;
      PRISM_CHECK(shared_vault.RequestAutofill(req_no_gesture).status ==
                  FillStatus::kDeniedMissingUserGesture);

      // 6) Cross-origin subframe MUST be denied.
      FillRequest req_subframe = req_ok;
      req_subframe.request_id = base_req_id + 6U;
      req_subframe.field.is_cross_origin_subframe = true;
      PRISM_CHECK(!shared_vault.RequestAutofill(req_subframe).Allowed());

      // 7) Concurrent store -> fill -> remove of an ephemeral credential on the
      //    shared vault to stress write/read lock contention.
      const std::string eph_id =
          "eph-w" + std::to_string(tid) + "-i" + std::to_string(iter);
      const std::string eph_host =
          "ephemeral-w" + std::to_string(tid) + ".example";
      const std::string eph_secret =
          "EphPass_" + std::to_string(tid) + "_" + std::to_string(iter);

      CredentialEntry eph;
      eph.record_id = eph_id;
      eph.scope = {my_prof, "https", eph_host, 443U};
      eph.password = SecureString(eph_secret);
      PRISM_CHECK(shared_vault.StoreCredential(
          std::move(eph), static_cast<std::int64_t>(2000U + iter)));

      FillRequest req_eph;
      req_eph.request_id = base_req_id + 7U;
      req_eph.target_scope = {my_prof, "https", eph_host, 443U};
      req_eph.field = {"password", "current-password", "password"};
      req_eph.has_explicit_user_gesture = true;
      req_eph.user_gesture_token = base_req_id + 7U;
      req_eph.preferred_record_id = eph_id;
      const auto res_eph = shared_vault.RequestAutofill(req_eph);
      PRISM_CHECK(res_eph.Allowed());
      PRISM_CHECK(ConstantTimeEquals(res_eph.value.View(), eph_secret));

      PRISM_CHECK(shared_vault.RemoveCredential(
          my_prof, eph_id, static_cast<std::int64_t>(3000U + iter)));
    }
  });

  // Post-contention integrity verification: every worker's permanent credential
  // must remain intact and zero secrets may appear in the audit log.
  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    PRISM_CHECK(shared_vault.CountForProfile(profiles[w]) == 1U);
  }
  const auto audit_log = shared_vault.GetAuditLog();
  PRISM_CHECK(!audit_log.empty());
  for (const auto& rec : audit_log) {
    const std::string line = FormatAuditRecord(rec);
    for (std::size_t w = 0; w < kWorkerCount; ++w) {
      PRISM_CHECK(line.find(secrets[w]) == std::string::npos);
      PRISM_CHECK(line.find(usernames[w]) == std::string::npos);
    }
  }
}

// -----------------------------------------------------------------------------
// Suite 5: WebAuthn / FIDO2 Guard — 8 Threads x 200 Isolation & Determinism
// -----------------------------------------------------------------------------
void TestWebAuthnConcurrentThreadSafety() {
  using namespace prism::webauthn_fido2;

  const WebAuthnFido2Guard shared_aaguid_guard(0xF1D0202600000001ULL);

  struct WebAuthnGolden {
    std::uint64_t device_seed = 0;
    std::string profile_id;
    std::string rp_id;
    std::array<std::uint8_t, 16> shared_aaguid{};
    std::array<std::uint8_t, 16> local_aaguid{};
    std::string cred_id_hex;
    std::string sig_1_hex;
    std::string sig_2_hex;
  };

  std::array<WebAuthnGolden, kWorkerCount> goldens{};
  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    goldens[w].device_seed =
        0xF1D0000000000000ULL + (w + 1U) * 0x9E3779B97F4A7C15ULL;
    goldens[w].profile_id = "webauthn-prof-" + std::to_string(w);
    goldens[w].rp_id = "auth-w" + std::to_string(w) + ".example";
    goldens[w].shared_aaguid =
        shared_aaguid_guard.DeriveProfileAaguid(goldens[w].profile_id);

    WebAuthnFido2Guard g(goldens[w].device_seed);
    goldens[w].local_aaguid = g.DeriveProfileAaguid(goldens[w].profile_id);
    const auto mk = g.MakeCredential(MakeCredentialRequest{
        goldens[w].profile_id, goldens[w].rp_id, "user_hex_" + std::to_string(w),
        "client_hash_" + std::to_string(w), true, true,
        UserVerificationPolicy::kRequired, ResidentKeyPolicy::kRequired});
    PRISM_CHECK(mk.Ok());
    PRISM_CHECK(mk.attestation_format == "none");
    PRISM_CHECK(mk.sign_count == 1U);
    goldens[w].cred_id_hex = mk.credential_id_hex;

    const auto a1 = g.GetAssertion(GetAssertionRequest{
        goldens[w].profile_id, goldens[w].rp_id, mk.credential_id_hex,
        "challenge_alpha", true, true, UserVerificationPolicy::kRequired});
    const auto a2 = g.GetAssertion(GetAssertionRequest{
        goldens[w].profile_id, goldens[w].rp_id, mk.credential_id_hex,
        "challenge_alpha", true, true, UserVerificationPolicy::kRequired});
    PRISM_CHECK(a1.Ok() && a2.Ok());
    PRISM_CHECK(a1.sign_count == 2U && a2.sign_count == 3U);
    PRISM_CHECK(a1.signature_hex != a2.signature_hex);
    goldens[w].sig_1_hex = a1.signature_hex;
    goldens[w].sig_2_hex = a2.signature_hex;
  }

  for (std::size_t i = 0; i < kWorkerCount; ++i) {
    for (std::size_t j = i + 1U; j < kWorkerCount; ++j) {
      PRISM_CHECK(goldens[i].shared_aaguid != goldens[j].shared_aaguid);
      PRISM_CHECK(goldens[i].cred_id_hex != goldens[j].cred_id_hex);
    }
  }

  RunConcurrentWorkers([&](std::size_t tid) {
    const auto& g = goldens[tid];
    const auto& peer = goldens[(tid + 1U) % kWorkerCount];

    for (std::size_t iter = 0; iter < kIterationsPerWorker; ++iter) {
      // 1) Shared immutable AAGUID derivation hammered concurrently.
      const auto aaguid =
          shared_aaguid_guard.DeriveProfileAaguid(g.profile_id);
      PRISM_CHECK(aaguid == g.shared_aaguid);
      PRISM_CHECK(aaguid != peer.shared_aaguid);

      // 2) Per-worker isolated authenticator lifecycle with exact determinism.
      WebAuthnFido2Guard local_guard(g.device_seed);

      // User presence & verification enforcement.
      PRISM_CHECK(local_guard
                      .MakeCredential(MakeCredentialRequest{
                          g.profile_id, g.rp_id, "u", "h", false, true})
                      .status == CtapStatus::kDeniedUserPresenceRequired);
      PRISM_CHECK(local_guard
                      .MakeCredential(MakeCredentialRequest{
                          g.profile_id, g.rp_id, "u", "h", true, false,
                          UserVerificationPolicy::kRequired})
                      .status == CtapStatus::kDeniedUserVerificationRequired);

      const auto mk = local_guard.MakeCredential(MakeCredentialRequest{
          g.profile_id, g.rp_id, "user_hex_" + std::to_string(tid),
          "client_hash_" + std::to_string(tid), true, true,
          UserVerificationPolicy::kRequired, ResidentKeyPolicy::kRequired});
      PRISM_CHECK(mk.Ok());
      PRISM_CHECK(mk.attestation_format == "none");
      PRISM_CHECK(mk.aaguid == g.local_aaguid);
      PRISM_CHECK(mk.credential_id_hex == g.cred_id_hex);
      PRISM_CHECK(mk.sign_count == 1U);
      PRISM_CHECK(local_guard.CountCredentialsForProfile(g.profile_id) == 1U);

      // Cross-profile & cross-RP assertions MUST be denied.
      PRISM_CHECK(local_guard
                      .GetAssertion(GetAssertionRequest{
                          peer.profile_id, g.rp_id, mk.credential_id_hex,
                          "challenge_alpha", true, true})
                      .status == CtapStatus::kDeniedCrossProfile);
      PRISM_CHECK(local_guard
                      .GetAssertion(GetAssertionRequest{
                          g.profile_id, peer.rp_id, mk.credential_id_hex,
                          "challenge_alpha", true, true})
                      .status == CtapStatus::kDeniedCrossRpId);

      // Valid assertions match single-threaded golden signatures bit-for-bit.
      const auto a1 = local_guard.GetAssertion(GetAssertionRequest{
          g.profile_id, g.rp_id, mk.credential_id_hex, "challenge_alpha", true,
          true, UserVerificationPolicy::kRequired});
      const auto a2 = local_guard.GetAssertion(GetAssertionRequest{
          g.profile_id, g.rp_id, mk.credential_id_hex, "challenge_alpha", true,
          true, UserVerificationPolicy::kRequired});
      PRISM_CHECK(a1.Ok() && a2.Ok());
      PRISM_CHECK(a1.sign_count == 2U && a2.sign_count == 3U);
      PRISM_CHECK((a1.flags & 0x05U) == 0x05U);
      PRISM_CHECK(a1.signature_hex == g.sig_1_hex);
      PRISM_CHECK(a2.signature_hex == g.sig_2_hex);

      PRISM_CHECK(local_guard.PurgeProfile(g.profile_id) == 1U);
      PRISM_CHECK(local_guard.CountCredentialsForProfile(g.profile_id) == 0U);
    }
  });
}

// -----------------------------------------------------------------------------
// Suite 6: Hardware-Bus Guard — 8 Threads x 200 Default-Deny & Tuple Isolation
// -----------------------------------------------------------------------------
void TestHardwareBusConcurrentThreadSafety() {
  using namespace prism::hardware_bus;

  HardwareBusIsolationGuard shared_guard(BusPolicyMode::kBlockAll);
  shared_guard.SetSurfacePolicy(BusSurface::kWebXr,
                                BusPolicyMode::kVirtualizeEmpty);
  shared_guard.SetSurfacePolicy(BusSurface::kWebSerial,
                                BusPolicyMode::kAllowlistedOnly);
  shared_guard.SetSurfacePolicy(BusSurface::kWebMidi,
                                BusPolicyMode::kAllowlistedOnly);

  std::array<std::string, kWorkerCount> profiles{};
  std::array<std::string, kWorkerCount> serial_origins{};
  std::array<std::string, kWorkerCount> midi_origins{};
  std::array<std::string, kWorkerCount> golden_serial_ids{};

  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    profiles[w] = "hw-prof-" + std::to_string(w);
    serial_origins[w] = "https://serial-w" + std::to_string(w) + ".example";
    midi_origins[w] = "https://midi-w" + std::to_string(w) + ".example";
    shared_guard.AllowOriginForProfile(profiles[w], serial_origins[w],
                                       BusSurface::kWebSerial);
    shared_guard.AllowOriginForProfile(profiles[w], midi_origins[w],
                                       BusSurface::kWebMidi);

    const auto devs = shared_guard.EnumerateDevices(
        profiles[w], serial_origins[w], BusSurface::kWebSerial);
    PRISM_CHECK(devs.size() == 1U);
    golden_serial_ids[w] = devs[0].opaque_id;
  }

  const HardwareBusIsolationGuard& const_shared_guard = shared_guard;

  RunConcurrentWorkers([&](std::size_t tid) {
    const std::size_t peer = (tid + 1U) % kWorkerCount;
    const std::string& my_prof = profiles[tid];
    const std::string& my_serial = serial_origins[tid];
    const std::string& my_midi = midi_origins[tid];
    const std::string& peer_prof = profiles[peer];
    const std::string& peer_serial = serial_origins[peer];

    for (std::size_t iter = 0; iter < kIterationsPerWorker; ++iter) {
      // 1) Shared guard: WebNFC remains strictly kBlockAll.
      PRISM_CHECK(const_shared_guard.GetSurfacePolicy(BusSurface::kWebNfc) ==
                  BusPolicyMode::kBlockAll);
      const auto nfc_dec = const_shared_guard.EvaluateRequest(
          my_prof, my_serial, BusSurface::kWebNfc, true, true);
      PRISM_CHECK(!nfc_dec.allowed && !nfc_dec.expose_virtual_empty);
      PRISM_CHECK(const_shared_guard
                      .EnumerateDevices(my_prof, my_serial, BusSurface::kWebNfc)
                      .empty());

      // 2) Shared guard: WebXR virtualizes empty safely.
      const auto xr_dec = const_shared_guard.EvaluateRequest(
          my_prof, my_serial, BusSurface::kWebXr, false, true);
      PRISM_CHECK(xr_dec.allowed && xr_dec.expose_virtual_empty);
      PRISM_CHECK(const_shared_guard
                      .EnumerateDevices(my_prof, my_serial, BusSurface::kWebXr)
                      .empty());

      // 3) Shared guard: WebSerial / WebMIDI allow only exact
      //    (profile, origin, surface) + gesture + secure context.
      PRISM_CHECK(const_shared_guard
                      .EvaluateRequest(my_prof, my_serial,
                                       BusSurface::kWebSerial, true, true)
                      .allowed);
      PRISM_CHECK(const_shared_guard
                      .EvaluateRequest(my_prof, my_midi, BusSurface::kWebMidi,
                                       true, true)
                      .allowed);
      PRISM_CHECK(!const_shared_guard
                       .EvaluateRequest(my_prof, my_serial,
                                        BusSurface::kWebSerial, false, true)
                       .allowed);
      PRISM_CHECK(!const_shared_guard
                       .EvaluateRequest(my_prof, my_serial,
                                        BusSurface::kWebSerial, true, false)
                       .allowed);
      // Cross-profile, cross-origin, and cross-surface denials.
      PRISM_CHECK(!const_shared_guard
                       .EvaluateRequest(peer_prof, my_serial,
                                        BusSurface::kWebSerial, true, true)
                       .allowed);
      PRISM_CHECK(!const_shared_guard
                       .EvaluateRequest(my_prof, peer_serial,
                                        BusSurface::kWebSerial, true, true)
                       .allowed);
      PRISM_CHECK(!const_shared_guard
                       .EvaluateRequest(my_prof, my_serial,
                                        BusSurface::kWebMidi, true, true)
                       .allowed);

      const auto devs = const_shared_guard.EnumerateDevices(
          my_prof, my_serial, BusSurface::kWebSerial);
      PRISM_CHECK(devs.size() == 1U);
      PRISM_CHECK(devs[0].opaque_id == golden_serial_ids[tid]);
      PRISM_CHECK(const_shared_guard
                      .EnumerateDevices(peer_prof, my_serial,
                                        BusSurface::kWebSerial)
                      .empty());

      // 4) Per-worker local lifecycle: default-deny -> allow -> revoke.
      HardwareBusIsolationGuard local_guard;
      PRISM_CHECK(!local_guard
                       .EvaluateRequest(my_prof, my_serial,
                                        BusSurface::kWebSerial, true, true)
                       .allowed);
      local_guard.SetSurfacePolicy(BusSurface::kWebSerial,
                                   BusPolicyMode::kAllowlistedOnly);
      local_guard.AllowOriginForProfile(my_prof, my_serial,
                                        BusSurface::kWebSerial);
      PRISM_CHECK(local_guard
                      .EvaluateRequest(my_prof, my_serial,
                                       BusSurface::kWebSerial, true, true)
                      .allowed);
      local_guard.RevokeProfile(my_prof);
      PRISM_CHECK(!local_guard
                       .EvaluateRequest(my_prof, my_serial,
                                        BusSurface::kWebSerial, true, true)
                       .allowed);
    }
  });
}

// -----------------------------------------------------------------------------
// Suite 7: Combined All-6-Subsystems Simultaneous Mixed Stress (8 x 200)
// -----------------------------------------------------------------------------
void TestCombinedAllSubsystemsMixedStress() {
  using namespace prism;

  constexpr std::uint32_t kW = 32U;
  constexpr std::uint32_t kH = 16U;
  const auto base_rgba = MakeTestRgbaBuffer(kW, kH);
  const auto base_pcm = MakeTestPcmBuffer(128U);

  const canvas::CanvasFarbler canvas_farbler(canvas::FarbleConfig{4U, true});
  const audio::AudioFarbler audio_farbler(audio::FarbleConfig{1e-6f, 0.125, true});
  const cursor_biometrics::CursorTrajectoryGenerator traj_gen;
  autofill_vault::AutofillIsolationVault vault;
  const webauthn_fido2::WebAuthnFido2Guard webauthn_shared(0xCAFEBABE2026ULL);
  hardware_bus::HardwareBusIsolationGuard hw_guard(
      hardware_bus::BusPolicyMode::kBlockAll);
  hw_guard.SetSurfacePolicy(hardware_bus::BusSurface::kWebSerial,
                            hardware_bus::BusPolicyMode::kAllowlistedOnly);

  struct MixedGolden {
    std::uint64_t seed = 0;
    std::string profile_id;
    std::string origin;
    std::string host;
    std::string secret;
    canvas::BufferDigest canvas_digest{};
    std::uint64_t audio_hash = 0;
    std::vector<cursor_biometrics::CursorSample> path;
    std::array<std::uint8_t, 16> aaguid{};
  };

  std::array<MixedGolden, kWorkerCount> goldens{};
  for (std::size_t w = 0; w < kWorkerCount; ++w) {
    goldens[w].seed = 0xD400000000000000ULL + (w + 1U) * 0x9E3779B97F4A7C15ULL;
    goldens[w].profile_id = "mixed-prof-" + std::to_string(w);
    goldens[w].host = "mixed-w" + std::to_string(w) + ".example";
    goldens[w].origin = "https://" + goldens[w].host;
    goldens[w].secret = "MixedSecret!W" + std::to_string(w);

    auto rgba = base_rgba;
    (void)canvas_farbler.FarbleInPlace(
        canvas::MutablePixelBufferView{rgba, kW, kH, 0}, goldens[w].seed,
        goldens[w].origin);
    goldens[w].canvas_digest = canvas::CanvasFarbler::ComputeBufferDigest(
        canvas::PixelBufferView{rgba, kW, kH, 0});

    auto pcm = base_pcm;
    audio_farbler.FarbleChannelData(
        pcm, audio::FarbleContext{goldens[w].seed, goldens[w].origin, 48000.0, 0});
    goldens[w].audio_hash = audio::HashFloatBuffer(pcm);

    cursor_biometrics::SessionRng rng(goldens[w].seed, w + 1U);
    goldens[w].path = traj_gen.Generate({10.0, 20.0}, {310.0, 220.0}, rng,
                                        0.0, 24.0);

    autofill_vault::CredentialEntry entry;
    entry.record_id = "mixed-rec-" + std::to_string(w);
    entry.scope = {goldens[w].profile_id, "https", goldens[w].host, 443U};
    entry.password = autofill_vault::SecureString(goldens[w].secret);
    PRISM_CHECK(vault.StoreCredential(std::move(entry), 100));

    goldens[w].aaguid =
        webauthn_shared.DeriveProfileAaguid(goldens[w].profile_id);
    hw_guard.AllowOriginForProfile(goldens[w].profile_id, goldens[w].origin,
                                   hardware_bus::BusSurface::kWebSerial);
  }

  const hardware_bus::HardwareBusIsolationGuard& const_hw_guard = hw_guard;

  RunConcurrentWorkers([&](std::size_t tid) {
    const auto& g = goldens[tid];
    const auto& peer = goldens[(tid + 1U) % kWorkerCount];

    for (std::size_t iter = 0; iter < kIterationsPerWorker; ++iter) {
      // 1. Canvas
      auto rgba = base_rgba;
      (void)canvas_farbler.FarbleInPlace(
          canvas::MutablePixelBufferView{rgba, kW, kH, 0}, g.seed, g.origin);
      PRISM_CHECK(canvas::CanvasFarbler::ComputeBufferDigest(
                      canvas::PixelBufferView{rgba, kW, kH, 0}) ==
                  g.canvas_digest);

      // 2. Audio
      auto pcm = base_pcm;
      audio_farbler.FarbleChannelData(
          pcm, audio::FarbleContext{g.seed, g.origin, 48000.0, 0});
      PRISM_CHECK(audio::HashFloatBuffer(pcm) == g.audio_hash);

      // 3. Cursor Biometrics
      cursor_biometrics::SessionRng rng(g.seed, tid + 1U);
      const auto path =
          traj_gen.Generate({10.0, 20.0}, {310.0, 220.0}, rng, 0.0, 24.0);
      PRISM_CHECK(path.size() == g.path.size());
      PRISM_CHECK(path.back().x == g.path.back().x &&
                  path.back().y == g.path.back().y);

      // 4. Autofill
      autofill_vault::FillRequest req;
      req.request_id = static_cast<std::uint64_t>(tid * 1000U + iter);
      req.target_scope = {g.profile_id, "https", g.host, 443U};
      req.field = {"password", "current-password", "password"};
      req.has_explicit_user_gesture = true;
      req.user_gesture_token = req.request_id + 1U;
      const auto fill = vault.RequestAutofill(req);
      PRISM_CHECK(fill.Allowed());
      PRISM_CHECK(
          autofill_vault::ConstantTimeEquals(fill.value.View(), g.secret));

      // 5. WebAuthn
      PRISM_CHECK(webauthn_shared.DeriveProfileAaguid(g.profile_id) == g.aaguid);
      webauthn_fido2::WebAuthnFido2Guard local_wa(g.seed);
      const auto mk = local_wa.MakeCredential(
          webauthn_fido2::MakeCredentialRequest{g.profile_id, g.host, "u", "h",
                                                true, true});
      PRISM_CHECK(mk.Ok());
      PRISM_CHECK(local_wa
                      .GetAssertion(webauthn_fido2::GetAssertionRequest{
                          peer.profile_id, g.host, mk.credential_id_hex, "c",
                          true, true})
                      .status ==
                  webauthn_fido2::CtapStatus::kDeniedCrossProfile);

      // 6. Hardware-Bus
      PRISM_CHECK(const_hw_guard
                      .EvaluateRequest(g.profile_id, g.origin,
                                       hardware_bus::BusSurface::kWebSerial,
                                       true, true)
                      .allowed);
      PRISM_CHECK(!const_hw_guard
                       .EvaluateRequest(peer.profile_id, g.origin,
                                        hardware_bus::BusSurface::kWebSerial,
                                        true, true)
                       .allowed);
      PRISM_CHECK(!const_hw_guard
                       .EvaluateRequest(g.profile_id, g.origin,
                                        hardware_bus::BusSurface::kWebNfc, true,
                                        true)
                       .allowed);
    }
  });
}

struct TestSuite {
  const char* name;
  void (*fn)();
};

}  // namespace

int main() {
  const std::array<TestSuite, 7> suites = {{
      {"01_canvas_farbler_8x200_concurrent_determinism",
       TestCanvasConcurrentThreadSafety},
      {"02_audio_farbler_8x200_concurrent_determinism",
       TestAudioConcurrentThreadSafety},
      {"03_cursor_biometrics_8x200_concurrent_determinism",
       TestCursorBiometricsConcurrentThreadSafety},
      {"04_autofill_vault_8x200_concurrent_origin_scope_isolation",
       TestAutofillVaultConcurrentThreadSafety},
      {"05_webauthn_fido2_8x200_concurrent_isolation_and_determinism",
       TestWebAuthnConcurrentThreadSafety},
      {"06_hardware_bus_guard_8x200_concurrent_default_deny_and_isolation",
       TestHardwareBusConcurrentThreadSafety},
      {"07_combined_all_6_subsystems_8x200_mixed_stress",
       TestCombinedAllSubsystemsMixedStress},
  }};

  std::size_t passed = 0;
  const auto total_start = Clock::now();
  for (const auto& suite : suites) {
    const auto t0 = Clock::now();
    try {
      suite.fn();
      const auto t1 = Clock::now();
      std::cout << "[PASS] " << suite.name << " (" << std::fixed
                << std::setprecision(2) << ElapsedMs(t0, t1) << " ms)\n";
      ++passed;
    } catch (const std::exception& ex) {
      std::cerr << "[FAIL] " << suite.name << ": " << ex.what() << "\n";
      return 1;
    }
  }
  const auto total_end = Clock::now();

  std::cout << "SUMMARY: " << passed << "/" << suites.size()
            << " thread-safety suites PASSED (" << kWorkerCount
            << " threads x " << kIterationsPerWorker << " iterations/suite, "
            << g_assertions_checked.load(std::memory_order_relaxed)
            << " runtime assertions verified in " << std::fixed
            << std::setprecision(2) << ElapsedMs(total_start, total_end)
            << " ms).\n";
  return (passed == suites.size()) ? 0 : 1;
}
