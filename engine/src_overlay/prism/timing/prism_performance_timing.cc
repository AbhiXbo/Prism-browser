// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_performance_timing.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

namespace prism::timing {

namespace {

constexpr std::uint64_t kDomainPerfThreshold = 0x505249534d5f5054ULL;
constexpr std::uint64_t kDomainPerfJitter = 0x505249534d5f504aULL;
constexpr std::uint64_t kDomainAudioThreshold = 0x505249534d5f4154ULL;
constexpr std::uint64_t kDomainAudioJitter = 0x505249534d5f414aULL;
constexpr std::uint64_t kDomainMemoryBaseline = 0x505249534d5f4d42ULL;
constexpr std::uint64_t kDomainMemoryDrift = 0x505249534d5f4d44ULL;
constexpr std::uint64_t kDomainSubframePhase = 0x505249534d5f5350ULL;

constexpr std::uint64_t kMaxSafeBucketIndex = (1ULL << 53) - 2ULL;
constexpr double kMaxJitterRatio = 0.45;
constexpr double kMinPerfQuantumMs = 0.001;
constexpr double kMaxPerfQuantumMs = 1000.0;
constexpr double kMinAudioQuantumSec = 1e-5;
constexpr double kMaxAudioQuantumSec = 10.0;
constexpr std::uint32_t kMinAudioRenderQuantumFrames = 1U;
constexpr std::uint32_t kMaxAudioRenderQuantumFrames = 65536U;
constexpr double kDefaultRafRefreshHz = 60.0;
constexpr double kMinRafRefreshHz = 1.0;
constexpr double kMaxRafRefreshHz = 1000.0;
constexpr double kMinSubframeCommitResolutionMs = 0.1;
constexpr double kMaxSubframeCommitResolutionMs = 10.0;
constexpr int kDefaultLetterboxStepX = 200;
constexpr int kDefaultLetterboxStepY = 100;

constexpr std::uint64_t kLimit64Bit4Gb = 2172649472ULL;
constexpr std::uint64_t kLimit64Bit8GbPlus = 4294705152ULL;
constexpr std::uint64_t kLimit32Bit4Gb = 1090519040ULL;
constexpr std::uint64_t kLimit32Bit8GbPlus = 1493172224ULL;
constexpr std::uint64_t kMiB = 1024ULL * 1024ULL;
constexpr std::uint64_t kMinHeapBucketBytes = 65536ULL;
constexpr std::uint64_t kMaxHeapBucketBytes = 64ULL * kMiB;

constexpr std::uint64_t SaturatingAddU64(std::uint64_t a,
                                         std::uint64_t b) noexcept {
  return (a > std::numeric_limits<std::uint64_t>::max() - b)
             ? std::numeric_limits<std::uint64_t>::max()
             : (a + b);
}

constexpr std::uint64_t Rotl64(std::uint64_t x, int b) noexcept {
  return (x << b) | (x >> (64 - b));
}

constexpr void SipRound(std::uint64_t& v0,
                        std::uint64_t& v1,
                        std::uint64_t& v2,
                        std::uint64_t& v3) noexcept {
  v0 += v1;
  v1 = Rotl64(v1, 13);
  v1 ^= v0;
  v0 = Rotl64(v0, 32);
  v2 += v3;
  v3 = Rotl64(v3, 16);
  v3 ^= v2;
  v0 += v3;
  v3 = Rotl64(v3, 21);
  v3 ^= v0;
  v2 += v1;
  v1 = Rotl64(v1, 17);
  v1 ^= v2;
  v2 = Rotl64(v2, 32);
}

constexpr std::uint64_t SipHash24(const ProfileSeed& seed,
                                  std::uint64_t domain_tag,
                                  std::uint64_t index) noexcept {
  std::uint64_t v0 = 0x736f6d6570736575ULL ^ seed.k0;
  std::uint64_t v1 = 0x646f72616e646f6dULL ^ seed.k1;
  std::uint64_t v2 = 0x6c7967656e657261ULL ^ seed.k0;
  std::uint64_t v3 = 0x7465646279746573ULL ^ seed.k1;

  v3 ^= domain_tag;
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  v0 ^= domain_tag;

  v3 ^= index;
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  v0 ^= index;

  constexpr std::uint64_t kLenBlock = 16ULL << 56;
  v3 ^= kLenBlock;
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  v0 ^= kLenBlock;

  v2 ^= 0xffULL;
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);
  SipRound(v0, v1, v2, v3);

  return v0 ^ v1 ^ v2 ^ v3;
}

constexpr double HashToUnitDouble(std::uint64_t h) noexcept {
  return static_cast<double>(h >> 11) * 0x1.0p-53;
}

double SanitizePositive(double value, double fallback) noexcept {
  return (!std::isfinite(value) || value <= 0.0) ? fallback : value;
}

double SanitizeJitter(double jitter, double quantum) noexcept {
  if (!std::isfinite(jitter) || jitter <= 0.0) return 0.0;
  return std::min(jitter, quantum * kMaxJitterRatio);
}

double SanitizeTorRfpGranularityMs(double granularity_ms) noexcept {
  if (std::isfinite(granularity_ms)) {
    if (granularity_ms <= 0.0) return kTorRfpDefaultGranularityMs;
    return std::clamp(granularity_ms, kTorRfpMinGranularityMs, kTorRfpMaxGranularityMs);
  }
  if (std::isinf(granularity_ms) && granularity_ms > 0.0) {
    return kTorRfpMaxGranularityMs;
  }
  return kTorRfpDefaultGranularityMs;
}

}  // namespace

DeviceMemoryTierGb NormalizeDeviceMemoryGb(std::uint32_t raw_gb) noexcept {
  if (raw_gb <= 6U) return DeviceMemoryTierGb::k4Gb;
  if (raw_gb <= 12U) return DeviceMemoryTierGb::k8Gb;
  if (raw_gb <= 24U) return DeviceMemoryTierGb::k16Gb;
  return DeviceMemoryTierGb::k32Gb;
}

std::uint64_t ComputeCoherentHeapSizeLimit(
    DeviceMemoryTierGb device_memory_gb, OsBitness os_bitness) noexcept {
  if (os_bitness == OsBitness::k32Bit) {
    return (device_memory_gb == DeviceMemoryTierGb::k4Gb) ? kLimit32Bit4Gb
                                                          : kLimit32Bit8GbPlus;
  }
  return (device_memory_gb == DeviceMemoryTierGb::k4Gb) ? kLimit64Bit4Gb
                                                        : kLimit64Bit8GbPlus;
}

double QuantizeRafTimestampMs(double raw_ms, double refresh_hz) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  const double safe_hz = std::clamp(
      SanitizePositive(refresh_hz, kDefaultRafRefreshHz),
      kMinRafRefreshHz,
      kMaxRafRefreshHz);
  const double frame_period_ms = 1000.0 / safe_hz;

  const double scaled = raw_ms / frame_period_ms;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    return static_cast<double>(kMaxSafeBucketIndex) * frame_period_ms;
  }

  const auto bucket = static_cast<std::uint64_t>(std::floor(scaled));
  const double quantized = static_cast<double>(bucket) * frame_period_ms;
  return (!std::isfinite(quantized) || quantized <= 0.0) ? 0.0 : quantized;
}

double CoarsenSubframeCommitMs(double raw_ms, double resolution_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  double safe_resolution = kMinSubframeCommitResolutionMs;
  if (std::isfinite(resolution_ms)) {
    safe_resolution = std::clamp(resolution_ms,
                                 kMinSubframeCommitResolutionMs,
                                 kMaxSubframeCommitResolutionMs);
  } else if (std::isinf(resolution_ms) && resolution_ms > 0.0) {
    safe_resolution = kMaxSubframeCommitResolutionMs;
  }

  const double scaled = raw_ms / safe_resolution;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    return static_cast<double>(kMaxSafeBucketIndex) * safe_resolution;
  }

  const auto bucket = static_cast<std::uint64_t>(std::floor(scaled));
  const double quantized = static_cast<double>(bucket) * safe_resolution;
  return (!std::isfinite(quantized) || quantized <= 0.0) ? 0.0 : quantized;
}

double CoarsenIntersectionObserverTimeMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  constexpr double kBucketsPerMs = 1.0 / kTorRfpMinGranularityMs;
  const double scaled = raw_ms * kBucketsPerMs;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    return static_cast<double>(kMaxSafeBucketIndex) / kBucketsPerMs;
  }

  const auto bucket = static_cast<std::uint64_t>(std::floor(scaled));
  const double coarsened = static_cast<double>(bucket) / kBucketsPerMs;
  return (!std::isfinite(coarsened) || coarsened <= 0.0) ? 0.0 : coarsened;
}

double CoarsenLoafDurationMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  constexpr double kLoafBucketMs = 5.0;
  const double scaled = raw_ms / kLoafBucketMs;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    return static_cast<double>(kMaxSafeBucketIndex) * kLoafBucketMs;
  }

  const double coarsened = std::round(scaled) * kLoafBucketMs;
  return (!std::isfinite(coarsened) || coarsened <= 0.0) ? 0.0 : coarsened;
}

double CoarsenNavigationActivationMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  constexpr double kNavigationActivationBucketMs = 5.0;
  const double scaled = raw_ms / kNavigationActivationBucketMs;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    return static_cast<double>(kMaxSafeBucketIndex) * kNavigationActivationBucketMs;
  }

  const auto bucket = static_cast<std::uint64_t>(std::floor(scaled));
  const double coarsened =
      static_cast<double>(bucket) * kNavigationActivationBucketMs;
  return (!std::isfinite(coarsened) || coarsened <= 0.0) ? 0.0 : coarsened;
}

double CoarsenSoftNavigationMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  constexpr double kSoftNavigationBucketMs = 2.0;
  const double scaled = raw_ms / kSoftNavigationBucketMs;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    return static_cast<double>(kMaxSafeBucketIndex) * kSoftNavigationBucketMs;
  }

  const auto bucket = static_cast<std::uint64_t>(std::floor(scaled));
  const double coarsened =
      static_cast<double>(bucket) * kSoftNavigationBucketMs;
  return (!std::isfinite(coarsened) || coarsened <= 0.0) ? 0.0 : coarsened;
}

double CoarsenElementRenderTimeMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  constexpr double kMaxElementRenderTimeMs = 86400000.0;
  constexpr double kElementRenderBucketMs = 4.0;
  const double clamped = std::min(raw_ms, kMaxElementRenderTimeMs);
  const double coarsened =
      std::floor(clamped / kElementRenderBucketMs) * kElementRenderBucketMs;
  return (!std::isfinite(coarsened) || coarsened <= 0.0) ? 0.0 : coarsened;
}

double ComputeSubframePhaseOffsetMs(const ProfileSeed& seed,
                                    double granularity_ms,
                                    std::uint64_t subframe_id) noexcept {
  const double safe_granularity = SanitizeTorRfpGranularityMs(granularity_ms);
  const double phase_unit =
      HashToUnitDouble(SipHash24(seed, kDomainSubframePhase, subframe_id));
  const double offset = phase_unit * safe_granularity;
  const double max_offset = std::nextafter(safe_granularity, 0.0);
  return std::clamp(offset, 0.0, max_offset);
}

double AlignSubframeCommitTimestamp(double raw_ms,
                                    const ProfileSeed& seed,
                                    double granularity_ms,
                                    std::uint64_t subframe_id) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;

  const double safe_granularity = SanitizeTorRfpGranularityMs(granularity_ms);
  const double phase_offset =
      ComputeSubframePhaseOffsetMs(seed, safe_granularity, subframe_id);
  if (raw_ms < phase_offset) return 0.0;

  const double shifted = raw_ms - phase_offset;
  const double scaled = shifted / safe_granularity;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    return (static_cast<double>(kMaxSafeBucketIndex) * safe_granularity) + phase_offset;
  }

  const auto bucket = static_cast<std::uint64_t>(std::floor(scaled));
  const double aligned = (static_cast<double>(bucket) * safe_granularity) + phase_offset;
  if (!std::isfinite(aligned) || aligned <= 0.0) return 0.0;
  return std::min(aligned, raw_ms);
}

bool ShouldClampResourceTimingCrossOrigin(bool same_origin,
                                          bool timing_allow_origin) noexcept {
  return !same_origin || !timing_allow_origin;
}

std::pair<int, int> ComputeLetterboxedViewport(int inner_width,
                                               int inner_height,
                                               int step_x,
                                               int step_y) noexcept {
  const int safe_step_x = (step_x > 0) ? step_x : kDefaultLetterboxStepX;
  const int safe_step_y = (step_y > 0) ? step_y : kDefaultLetterboxStepY;

  const int clamped_width = std::max(inner_width, safe_step_x);
  const int clamped_height = std::max(inner_height, safe_step_y);

  const int letterboxed_width = (clamped_width / safe_step_x) * safe_step_x;
  const int letterboxed_height = (clamped_height / safe_step_y) * safe_step_y;
  return {letterboxed_width, letterboxed_height};
}

MonotonicTimingClamper::MonotonicTimingClamper(const TimingConfig& config) noexcept
    : seed_(config.seed),
      perf_quantum_ms_(std::clamp(
          SanitizePositive(config.perf_quantum_ms, 0.1),
          kMinPerfQuantumMs,
          kMaxPerfQuantumMs)),
      perf_max_jitter_ms_(SanitizeJitter(config.perf_max_jitter_ms, perf_quantum_ms_)),
      preserve_zero_origin_(config.preserve_zero_origin) {
  const double sample_rate =
      std::clamp(SanitizePositive(config.audio_sample_rate_hz, 48000.0), 8000.0, 384000.0);
  const std::uint32_t frames =
      (config.audio_render_quantum_frames == 0U)
          ? 128U
          : std::clamp(config.audio_render_quantum_frames,
                       kMinAudioRenderQuantumFrames,
                       kMaxAudioRenderQuantumFrames);
  const double render_quantum_sec = static_cast<double>(frames) / sample_rate;
  const double min_floor_sec = std::clamp(
      SanitizePositive(config.audio_min_quantum_sec, 0.001),
      kMinAudioQuantumSec,
      kMaxAudioQuantumSec);

  audio_quantum_sec_ = std::clamp(
      std::max(render_quantum_sec, min_floor_sec),
      kMinAudioQuantumSec,
      kMaxAudioQuantumSec);
  audio_max_jitter_sec_ = SanitizeJitter(config.audio_max_jitter_sec, audio_quantum_sec_);
}

double MonotonicTimingClamper::EvaluateQuantized(
    double raw_value,
    double quantum,
    double max_jitter,
    std::uint64_t domain_tag) const noexcept {
  if (!std::isfinite(raw_value) || raw_value <= 0.0) return 0.0;

  const double scaled = raw_value / quantum;
  if (!std::isfinite(scaled) || scaled >= static_cast<double>(kMaxSafeBucketIndex)) {
    const double saturated = static_cast<double>(kMaxSafeBucketIndex) * quantum;
    return std::isfinite(saturated) ? saturated : 0.0;
  }

  const auto bucket = static_cast<std::uint64_t>(std::floor(scaled));
  const double bucket_base = static_cast<double>(bucket) * quantum;
  const double offset_in_bucket = std::max(0.0, raw_value - bucket_base);

  const std::uint64_t threshold_domain =
      (domain_tag == kDomainPerfThreshold) ? kDomainPerfThreshold : kDomainAudioThreshold;
  const std::uint64_t jitter_domain =
      (domain_tag == kDomainPerfThreshold) ? kDomainPerfJitter : kDomainAudioJitter;

  const double threshold =
      HashToUnitDouble(SipHash24(seed_, threshold_domain, bucket)) * quantum;
  const std::uint64_t effective_bucket =
      (offset_in_bucket >= threshold) ? (bucket + 1ULL) : bucket;

  if (effective_bucket == 0ULL && preserve_zero_origin_) return 0.0;

  const double micro_jitter =
      (max_jitter > 0.0)
          ? (HashToUnitDouble(SipHash24(seed_, jitter_domain, effective_bucket)) * max_jitter)
          : 0.0;

  const double result = (static_cast<double>(effective_bucket) * quantum) + micro_jitter;
  return (!std::isfinite(result) || result <= 0.0) ? 0.0 : result;
}

double MonotonicTimingClamper::UpdateMonotonicFloor(
    std::atomic<std::uint64_t>& floor_bits, double candidate) noexcept {
  if (!std::isfinite(candidate) || candidate <= 0.0) candidate = 0.0;
  std::uint64_t current_bits = floor_bits.load(std::memory_order_relaxed);
  for (;;) {
    const double current_val = std::bit_cast<double>(current_bits);
    if (candidate <= current_val) return current_val;
    const std::uint64_t next_bits = std::bit_cast<std::uint64_t>(candidate);
    if (floor_bits.compare_exchange_weak(current_bits, next_bits,
                                         std::memory_order_acq_rel,
                                         std::memory_order_relaxed)) {
      return candidate;
    }
  }
}

double MonotonicTimingClamper::EvaluatePerformanceNowMs(double raw_ms) const noexcept {
  return EvaluateQuantized(raw_ms, perf_quantum_ms_, perf_max_jitter_ms_, kDomainPerfThreshold);
}

double MonotonicTimingClamper::EvaluateAudioCurrentTimeSec(double raw_sec) const noexcept {
  return EvaluateQuantized(raw_sec, audio_quantum_sec_, audio_max_jitter_sec_, kDomainAudioThreshold);
}

double MonotonicTimingClamper::ClampPerformanceNowMs(double raw_ms) noexcept {
  return UpdateMonotonicFloor(last_perf_ms_bits_, EvaluatePerformanceNowMs(raw_ms));
}

double MonotonicTimingClamper::ClampAudioCurrentTimeSec(double raw_sec) noexcept {
  return UpdateMonotonicFloor(last_audio_sec_bits_, EvaluateAudioCurrentTimeSec(raw_sec));
}

void MonotonicTimingClamper::ResetPerformanceClock() noexcept {
  last_perf_ms_bits_.store(std::bit_cast<std::uint64_t>(0.0), std::memory_order_release);
}

void MonotonicTimingClamper::ResetAudioClock() noexcept {
  last_audio_sec_bits_.store(std::bit_cast<std::uint64_t>(0.0), std::memory_order_release);
}

void MonotonicTimingClamper::ResetAll() noexcept {
  ResetPerformanceClock();
  ResetAudioClock();
}

PerformanceMemorySynthesizer::PerformanceMemorySynthesizer(
    const MemoryConfig& config) noexcept
    : seed_(config.seed),
      device_memory_gb_(config.device_memory_gb),
      os_bitness_(config.os_bitness),
      heap_bucket_bytes_(std::clamp<std::uint64_t>(
          config.heap_bucket_bytes, kMinHeapBucketBytes, kMaxHeapBucketBytes)),
      js_heap_size_limit_(ComputeCoherentHeapSizeLimit(device_memory_gb_, os_bitness_)) {
  const std::uint64_t h_used = SipHash24(seed_, kDomainMemoryBaseline, 0ULL);
  const std::uint64_t h_head = SipHash24(seed_, kDomainMemoryBaseline, 1ULL);

  std::uint64_t tier_bonus_mib = 0ULL;
  switch (device_memory_gb_) {
    case DeviceMemoryTierGb::k4Gb: tier_bonus_mib = 0ULL; break;
    case DeviceMemoryTierGb::k8Gb: tier_bonus_mib = 2ULL; break;
    case DeviceMemoryTierGb::k16Gb: tier_bonus_mib = 4ULL; break;
    case DeviceMemoryTierGb::k32Gb: tier_bonus_mib = 6ULL; break;
    default: tier_bonus_mib = 2ULL; break;
  }

  const std::uint64_t raw_used =
      ((10ULL + tier_bonus_mib) * kMiB) +
      static_cast<std::uint64_t>(HashToUnitDouble(h_used) * static_cast<double>(12ULL * kMiB));
  const std::uint64_t raw_headroom =
      (6ULL * kMiB) +
      static_cast<std::uint64_t>(HashToUnitDouble(h_head) * static_cast<double>(10ULL * kMiB));

  baseline_used_bytes_ = BucketizeBytes(raw_used);
  baseline_headroom_bytes_ = BucketizeBytes(raw_headroom);
}

std::uint64_t PerformanceMemorySynthesizer::BucketizeBytes(std::uint64_t value) const noexcept {
  const std::uint64_t step = heap_bucket_bytes_;
  if (value <= step) return step;
  const std::uint64_t half = step / 2ULL;
  if (value > std::numeric_limits<std::uint64_t>::max() - half) {
    return (value / step) * step;
  }
  return ((value + half) / step) * step;
}

PerformanceMemoryInfo PerformanceMemorySynthesizer::SynthesizeFromActual(
    std::uint64_t actual_used_bytes,
    std::uint64_t actual_total_bytes) const noexcept {
  const std::uint64_t limit = js_heap_size_limit_;
  const std::uint64_t max_total = std::min<std::uint64_t>(limit, BucketizeBytes((limit / 20ULL) * 17ULL));
  const std::uint64_t max_used = std::min<std::uint64_t>(max_total, BucketizeBytes((limit / 20ULL) * 15ULL));

  const std::uint64_t profile_offset = BucketizeBytes(static_cast<std::uint64_t>(
      HashToUnitDouble(SipHash24(seed_, kDomainMemoryBaseline, 2ULL)) *
      static_cast<double>(4ULL * kMiB)));

  const std::uint64_t floored_used = std::max<std::uint64_t>(actual_used_bytes, baseline_used_bytes_);
  const std::uint64_t shifted_used = SaturatingAddU64(floored_used, profile_offset);
  const std::uint64_t used = std::clamp<std::uint64_t>(
      BucketizeBytes(shifted_used), std::min(heap_bucket_bytes_, max_used), max_used);

  const std::uint64_t min_total_for_used =
      (baseline_headroom_bytes_ >= limit || used > limit - baseline_headroom_bytes_)
          ? limit
          : (used + baseline_headroom_bytes_);
  const std::uint64_t candidate_total = std::max<std::uint64_t>(actual_total_bytes, min_total_for_used);
  const std::uint64_t total = std::clamp<std::uint64_t>(BucketizeBytes(candidate_total), used, max_total);

  return PerformanceMemoryInfo{
      .js_heap_size_limit = limit,
      .total_js_heap_size = total,
      .used_js_heap_size = used,
  };
}

PerformanceMemoryInfo PerformanceMemorySynthesizer::SynthesizeDeterministic(
    double elapsed_ms) const noexcept {
  const double safe_ms = (std::isfinite(elapsed_ms) && elapsed_ms > 0.0) ? elapsed_ms : 0.0;
  const std::uint64_t window =
      (safe_ms >= static_cast<double>(kMaxSafeBucketIndex) * 5000.0)
          ? kMaxSafeBucketIndex
          : static_cast<std::uint64_t>(std::floor(safe_ms / 5000.0));

  const double drift_unit = HashToUnitDouble(SipHash24(seed_, kDomainMemoryDrift, window));
  const double headroom_unit = HashToUnitDouble(SipHash24(seed_, kDomainMemoryDrift, window ^ 0x5a5aULL));

  const std::uint64_t drift_bytes = static_cast<std::uint64_t>(drift_unit * static_cast<double>(8ULL * kMiB));
  const std::uint64_t extra_headroom = static_cast<std::uint64_t>(headroom_unit * static_cast<double>(6ULL * kMiB));

  const std::uint64_t limit = js_heap_size_limit_;
  const std::uint64_t used = std::clamp<std::uint64_t>(
      BucketizeBytes(SaturatingAddU64(baseline_used_bytes_, drift_bytes)),
      std::min(heap_bucket_bytes_, limit),
      limit);
  const std::uint64_t total_raw =
      SaturatingAddU64(SaturatingAddU64(used, baseline_headroom_bytes_), extra_headroom);
  const std::uint64_t total = std::clamp<std::uint64_t>(
      BucketizeBytes(total_raw), used, limit);

  return PerformanceMemoryInfo{
      .js_heap_size_limit = limit,
      .total_js_heap_size = total,
      .used_js_heap_size = used,
  };
}

PrismPerformanceTiming::PrismPerformanceTiming(
    const TimingConfig& timing_config,
    const MemoryConfig& memory_config) noexcept
    : clamper_(timing_config), memory_(memory_config) {}

}  // namespace prism::timing
