// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_TIMING_PRISM_PERFORMANCE_TIMING_H_
#define PRISM_TIMING_PRISM_PERFORMANCE_TIMING_H_

#include <atomic>
#include <cstdint>
#include <utility>

namespace prism::timing {

inline constexpr double kTorRfpMinGranularityMs = 0.1;
inline constexpr double kTorRfpDefaultGranularityMs = 1000.0 / 60.0;
inline constexpr double kTorRfpMaxGranularityMs = 100.0;

struct ProfileSeed {
  std::uint64_t k0 = 0x707269736d5f7631ULL;
  std::uint64_t k1 = 0x305f77617665375fULL;
};

enum class OsBitness : std::uint8_t {
  k32Bit = 32,
  k64Bit = 64,
};

enum class DeviceMemoryTierGb : std::uint8_t {
  k4Gb = 4,
  k8Gb = 8,
  k16Gb = 16,
  k32Gb = 32,
};

struct TimingConfig {
  ProfileSeed seed{};
  double perf_quantum_ms = 0.1;
  double perf_max_jitter_ms = 0.025;
  double audio_sample_rate_hz = 48000.0;
  std::uint32_t audio_render_quantum_frames = 128;
  double audio_min_quantum_sec = 0.001;
  double audio_max_jitter_sec = 0.00025;
  bool preserve_zero_origin = true;
};

struct MemoryConfig {
  ProfileSeed seed{};
  DeviceMemoryTierGb device_memory_gb = DeviceMemoryTierGb::k8Gb;
  OsBitness os_bitness = OsBitness::k64Bit;
  std::uint64_t heap_bucket_bytes = 262144ULL;
};

struct PerformanceMemoryInfo {
  std::uint64_t js_heap_size_limit = 0;
  std::uint64_t total_js_heap_size = 0;
  std::uint64_t used_js_heap_size = 0;
};

[[nodiscard]] DeviceMemoryTierGb NormalizeDeviceMemoryGb(std::uint32_t raw_gb) noexcept;
[[nodiscard]] std::uint64_t ComputeCoherentHeapSizeLimit(
    DeviceMemoryTierGb device_memory_gb, OsBitness os_bitness) noexcept;
[[nodiscard]] double QuantizeRafTimestampMs(double raw_ms, double refresh_hz) noexcept;
[[nodiscard]] double CoarsenSubframeCommitMs(double raw_ms, double resolution_ms) noexcept;
[[nodiscard]] double CoarsenIntersectionObserverTimeMs(double raw_ms) noexcept;
[[nodiscard]] double CoarsenLoafDurationMs(double raw_ms) noexcept;
[[nodiscard]] double CoarsenNavigationActivationMs(double raw_ms) noexcept;
[[nodiscard]] double CoarsenSoftNavigationMs(double raw_ms) noexcept;
// Coarsens PerformanceElementTiming / LargestContentfulPaint subframe render
// timestamps to 4.0 ms buckets (clamped to [0, 86400000] ms) to mitigate GPU
// compositing-pipeline side channels.
[[nodiscard]] double CoarsenElementRenderTimeMs(double raw_ms) noexcept;
[[nodiscard]] double ComputeSubframePhaseOffsetMs(
    const ProfileSeed& seed,
    double granularity_ms = kTorRfpDefaultGranularityMs,
    std::uint64_t subframe_id = 0ULL) noexcept;
[[nodiscard]] double AlignSubframeCommitTimestamp(
    double raw_ms,
    const ProfileSeed& seed = {},
    double granularity_ms = kTorRfpDefaultGranularityMs,
    std::uint64_t subframe_id = 0ULL) noexcept;
[[nodiscard]] bool ShouldClampResourceTimingCrossOrigin(
    bool same_origin, bool timing_allow_origin) noexcept;
[[nodiscard]] std::pair<int, int> ComputeLetterboxedViewport(
    int inner_width, int inner_height, int step_x = 200, int step_y = 100) noexcept;

class MonotonicTimingClamper {
 public:
  explicit MonotonicTimingClamper(const TimingConfig& config = {}) noexcept;

  MonotonicTimingClamper(const MonotonicTimingClamper&) = delete;
  MonotonicTimingClamper& operator=(const MonotonicTimingClamper&) = delete;

  [[nodiscard]] double ClampPerformanceNowMs(double raw_ms) noexcept;
  [[nodiscard]] double ClampAudioCurrentTimeSec(double raw_sec) noexcept;

  [[nodiscard]] double EvaluatePerformanceNowMs(double raw_ms) const noexcept;
  [[nodiscard]] double EvaluateAudioCurrentTimeSec(double raw_sec) const noexcept;

  void ResetPerformanceClock() noexcept;
  void ResetAudioClock() noexcept;
  void ResetAll() noexcept;

  [[nodiscard]] double effective_perf_quantum_ms() const noexcept { return perf_quantum_ms_; }
  [[nodiscard]] double effective_audio_quantum_sec() const noexcept { return audio_quantum_sec_; }

 private:
  [[nodiscard]] double EvaluateQuantized(double raw_value,
                                         double quantum,
                                         double max_jitter,
                                         std::uint64_t domain_tag) const noexcept;
  static double UpdateMonotonicFloor(std::atomic<std::uint64_t>& floor_bits,
                                     double candidate) noexcept;

  ProfileSeed seed_{};
  double perf_quantum_ms_ = 0.1;
  double perf_max_jitter_ms_ = 0.025;
  double audio_quantum_sec_ = 128.0 / 48000.0;
  double audio_max_jitter_sec_ = 0.00025;
  bool preserve_zero_origin_ = true;

  std::atomic<std::uint64_t> last_perf_ms_bits_{0};
  std::atomic<std::uint64_t> last_audio_sec_bits_{0};
};

class PerformanceMemorySynthesizer {
 public:
  explicit PerformanceMemorySynthesizer(const MemoryConfig& config = {}) noexcept;

  [[nodiscard]] PerformanceMemoryInfo SynthesizeFromActual(
      std::uint64_t actual_used_bytes,
      std::uint64_t actual_total_bytes) const noexcept;

  [[nodiscard]] PerformanceMemoryInfo SynthesizeDeterministic(double elapsed_ms) const noexcept;

  [[nodiscard]] std::uint64_t js_heap_size_limit() const noexcept { return js_heap_size_limit_; }
  [[nodiscard]] DeviceMemoryTierGb device_memory_gb() const noexcept { return device_memory_gb_; }
  [[nodiscard]] OsBitness os_bitness() const noexcept { return os_bitness_; }

 private:
  [[nodiscard]] std::uint64_t BucketizeBytes(std::uint64_t value) const noexcept;

  ProfileSeed seed_{};
  DeviceMemoryTierGb device_memory_gb_ = DeviceMemoryTierGb::k8Gb;
  OsBitness os_bitness_ = OsBitness::k64Bit;
  std::uint64_t heap_bucket_bytes_ = 262144ULL;
  std::uint64_t js_heap_size_limit_ = 0;
  std::uint64_t baseline_used_bytes_ = 0;
  std::uint64_t baseline_headroom_bytes_ = 0;
};

class PrismPerformanceTiming {
 public:
  PrismPerformanceTiming(const TimingConfig& timing_config = {},
                         const MemoryConfig& memory_config = {}) noexcept;

  [[nodiscard]] double NowMs(double raw_perf_ms) noexcept {
    return clamper_.ClampPerformanceNowMs(raw_perf_ms);
  }
  [[nodiscard]] double AudioCurrentTimeSec(double raw_audio_sec) noexcept {
    return clamper_.ClampAudioCurrentTimeSec(raw_audio_sec);
  }
  [[nodiscard]] PerformanceMemoryInfo MemoryFromActual(
      std::uint64_t actual_used_bytes,
      std::uint64_t actual_total_bytes) const noexcept {
    return memory_.SynthesizeFromActual(actual_used_bytes, actual_total_bytes);
  }
  [[nodiscard]] PerformanceMemoryInfo MemoryDeterministic(double elapsed_ms) const noexcept {
    return memory_.SynthesizeDeterministic(elapsed_ms);
  }

  [[nodiscard]] MonotonicTimingClamper& clamper() noexcept { return clamper_; }
  [[nodiscard]] const PerformanceMemorySynthesizer& memory() const noexcept { return memory_; }

 private:
  MonotonicTimingClamper clamper_;
  PerformanceMemorySynthesizer memory_;
};

}  // namespace prism::timing

#endif  // PRISM_TIMING_PRISM_PERFORMANCE_TIMING_H_
