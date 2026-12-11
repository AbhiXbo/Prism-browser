// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_audio_farbler.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace prism::audio {
namespace {

constexpr std::string_view DomainSalt(FarbleDomain domain) noexcept {
  switch (domain) {
    case FarbleDomain::kChannelData: return "prism.v6.webaudio.channel_data";
    case FarbleDomain::kFloatFrequencyData: return "prism.v6.webaudio.float_frequency_data";
    case FarbleDomain::kByteFrequencyData: return "prism.v6.webaudio.byte_frequency_data";
  }
  return "prism.v6.webaudio.unknown";
}

std::uint32_t CanonicalizeFloatBits(float value) noexcept {
  if (std::isnan(value)) return 0x7FC00000U;
  if (value == 0.0f) return 0U;
  return std::bit_cast<std::uint32_t>(value);
}

std::uint64_t CanonicalizeDoubleBits(double value) noexcept {
  if (std::isnan(value)) return 0x7FF8000000000000ULL;
  if (value == 0.0) return 0ULL;
  return std::bit_cast<std::uint64_t>(value);
}

FarbleConfig SanitizeConfig(FarbleConfig cfg) noexcept {
  if (!std::isfinite(cfg.max_epsilon) || cfg.max_epsilon < 0.0f) cfg.max_epsilon = 0.0f;
  else if (cfg.max_epsilon > kDefaultMaxEpsilon) cfg.max_epsilon = kDefaultMaxEpsilon;
  if (!std::isfinite(cfg.byte_perturbation_rate) || cfg.byte_perturbation_rate < 0.0) cfg.byte_perturbation_rate = 0.0;
  else if (cfg.byte_perturbation_rate > 1.0) cfg.byte_perturbation_rate = 1.0;
  return cfg;
}

}  // namespace

void Fnv1a64::UpdateBytes(std::span<const std::uint8_t> data) noexcept {
  if (data.data() == nullptr || data.empty()) return;
  for (std::uint8_t byte : data) UpdateByte(byte);
}

void Fnv1a64::UpdateString(std::string_view text) noexcept {
  if (text.data() == nullptr || text.empty()) return;
  for (char ch : text) UpdateByte(static_cast<std::uint8_t>(static_cast<unsigned char>(ch)));
}

void Fnv1a64::UpdateLengthPrefixedString(std::string_view text) noexcept {
  if (text.data() == nullptr || text.empty()) {
    UpdateU64(0ULL);
    return;
  }
  UpdateU64(static_cast<std::uint64_t>(text.size()));
  UpdateString(text);
}

void Fnv1a64::UpdateU32(std::uint32_t value) noexcept {
  UpdateByte(static_cast<std::uint8_t>(value & 0xFFU));
  UpdateByte(static_cast<std::uint8_t>((value >> 8) & 0xFFU));
  UpdateByte(static_cast<std::uint8_t>((value >> 16) & 0xFFU));
  UpdateByte(static_cast<std::uint8_t>((value >> 24) & 0xFFU));
}

void Fnv1a64::UpdateU64(std::uint64_t value) noexcept {
  for (int shift = 0; shift < 64; shift += 8) UpdateByte(static_cast<std::uint8_t>((value >> shift) & 0xFFULL));
}

void Fnv1a64::UpdateCanonicalF32(float value) noexcept { UpdateU32(CanonicalizeFloatBits(value)); }
void Fnv1a64::UpdateCanonicalF64(double value) noexcept { UpdateU64(CanonicalizeDoubleBits(value)); }

AudioFarbler::AudioFarbler(FarbleConfig config) noexcept : config_(SanitizeConfig(config)) {}

std::uint64_t AudioFarbler::DeriveSeed(const FarbleContext& ctx, FarbleDomain domain) noexcept {
  Fnv1a64 hasher;
  hasher.UpdateLengthPrefixedString(DomainSalt(domain));
  hasher.UpdateU64(ctx.profile_seed);
  hasher.UpdateLengthPrefixedString(ctx.origin);
  hasher.UpdateCanonicalF64(ctx.sample_rate);
  hasher.UpdateU32(ctx.channel_index);
  return SplitMix64::Mix(hasher.Finalize());
}

float AudioFarbler::PerturbFloat(float sample, std::uint64_t seed, std::uint64_t index, float clamp_min, float clamp_max) const noexcept {
  if (!std::isfinite(sample) || sample == 0.0f) return sample;
  float lo = clamp_min;
  float hi = clamp_max;
  if (!std::isfinite(lo) || !std::isfinite(hi) || lo > hi) {
    lo = std::numeric_limits<float>::lowest();
    hi = std::numeric_limits<float>::max();
  }
  const std::uint64_t bits = SplitMix64::At(seed, index);
  const double unit = SplitMix64::ToSignedUnitDouble(bits);
  const double eps = std::clamp(static_cast<double>(config_.max_epsilon), 0.0, static_cast<double>(kDefaultMaxEpsilon));
  const double delta = std::clamp(unit * eps, -eps, eps);
  const double perturbed = std::clamp(static_cast<double>(sample) + delta, static_cast<double>(lo), static_cast<double>(hi));
  if (!std::isfinite(perturbed)) return std::clamp(sample, lo, hi);
  const float out = std::clamp(static_cast<float>(perturbed), lo, hi);
  return out == 0.0f ? 0.0f : out;
}

void AudioFarbler::FarbleChannelData(std::span<float> samples, const FarbleContext& ctx, std::size_t sample_offset) const noexcept {
  if (!config_.enabled || config_.max_epsilon <= 0.0f || samples.data() == nullptr || samples.empty()) return;
  const std::uint64_t seed = DeriveSeed(ctx, FarbleDomain::kChannelData);
  const std::uint64_t base_index = static_cast<std::uint64_t>(sample_offset);
  for (std::size_t i = 0; i < samples.size(); ++i) {
    samples[i] = PerturbFloat(samples[i], seed, base_index + i, -1.0f, 1.0f);
  }
}

void AudioFarbler::FarbleFloatFrequencyData(std::span<float> frequency_bins, const FarbleContext& ctx, float min_decibels, float max_decibels) const noexcept {
  if (!config_.enabled || config_.max_epsilon <= 0.0f || frequency_bins.data() == nullptr || frequency_bins.empty()) return;
  float lo = std::numeric_limits<float>::lowest();
  float hi = std::numeric_limits<float>::max();
  if (std::isfinite(min_decibels) && std::isfinite(max_decibels) && min_decibels <= max_decibels) {
    lo = min_decibels;
    hi = max_decibels;
  }
  const std::uint64_t seed = DeriveSeed(ctx, FarbleDomain::kFloatFrequencyData);
  for (std::size_t i = 0; i < frequency_bins.size(); ++i) {
    frequency_bins[i] = PerturbFloat(frequency_bins[i], seed, static_cast<std::uint64_t>(i), lo, hi);
  }
}

void AudioFarbler::FarbleByteFrequencyData(std::span<std::uint8_t> frequency_bins, const FarbleContext& ctx) const noexcept {
  if (!config_.enabled || config_.byte_perturbation_rate <= 0.0 || frequency_bins.data() == nullptr || frequency_bins.empty()) return;
  const std::uint64_t seed = DeriveSeed(ctx, FarbleDomain::kByteFrequencyData);
  for (std::size_t i = 0; i < frequency_bins.size(); ++i) {
    const std::uint8_t bin = frequency_bins[i];
    if (bin == 0U) continue;
    const std::uint64_t bits = SplitMix64::At(seed, static_cast<std::uint64_t>(i));
    if (SplitMix64::ToUnitDouble(bits) >= config_.byte_perturbation_rate) continue;
    const bool inc = (bits & 1ULL) != 0ULL;
    frequency_bins[i] = inc ? (bin < 255U ? static_cast<std::uint8_t>(bin + 1U) : static_cast<std::uint8_t>(254U))
                            : (bin > 1U ? static_cast<std::uint8_t>(bin - 1U) : static_cast<std::uint8_t>(2U));
  }
}

std::uint64_t HashFloatBuffer(std::span<const float> samples) noexcept {
  Fnv1a64 hasher;
  hasher.UpdateLengthPrefixedString("prism.v6.webaudio.hash.f32");
  if (samples.data() == nullptr || samples.empty()) {
    hasher.UpdateU64(0ULL);
    return hasher.Finalize();
  }
  hasher.UpdateU64(static_cast<std::uint64_t>(samples.size()));
  for (float s : samples) hasher.UpdateCanonicalF32(s);
  return hasher.Finalize();
}

std::uint64_t HashByteBuffer(std::span<const std::uint8_t> bytes) noexcept {
  Fnv1a64 hasher;
  hasher.UpdateLengthPrefixedString("prism.v6.webaudio.hash.u8");
  if (bytes.data() == nullptr || bytes.empty()) {
    hasher.UpdateU64(0ULL);
    return hasher.Finalize();
  }
  hasher.UpdateU64(static_cast<std::uint64_t>(bytes.size()));
  hasher.UpdateBytes(bytes);
  return hasher.Finalize();
}

double QuantizeAudioBaseLatencyMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) {
    return 0.0;
  }
  constexpr double kBucketMs = 2.5;
  const double quantized = std::round(raw_ms / kBucketMs) * kBucketMs;
  if (!std::isfinite(quantized) || quantized <= 0.0) {
    return 0.0;
  }
  return quantized;
}

double ComputeDeterministicFftFloorDb(std::uint64_t profile_seed) noexcept {
  constexpr double kMinFloorDb = -100.0;
  constexpr double kMaxFloorDb = -96.0;
  Fnv1a64 hasher;
  hasher.UpdateLengthPrefixedString("prism.v6.webaudio.fft_floor_db");
  hasher.UpdateU64(profile_seed);
  const std::uint64_t mixed = SplitMix64::Mix(hasher.Finalize());
  const double unit = SplitMix64::ToUnitDouble(mixed);
  return std::clamp(kMinFloorDb + unit * (kMaxFloorDb - kMinFloorDb), kMinFloorDb, kMaxFloorDb);
}

double QuantizeBiquadGainDb(double raw_db) noexcept {
  if (!std::isfinite(raw_db)) {
    return 0.0;
  }
  constexpr double kMinDb = -40.0;
  constexpr double kMaxDb = 40.0;
  constexpr double kScale = 100.0;
  const double clamped = std::clamp(raw_db, kMinDb, kMaxDb);
  const double quantized = std::round(clamped * kScale) / kScale;
  if (!std::isfinite(quantized) || quantized == 0.0) {
    return 0.0;
  }
  return std::clamp(quantized, kMinDb, kMaxDb);
}

double QuantizeBiquadFrequencyResponseDb(double raw_db) noexcept {
  if (!std::isfinite(raw_db)) {
    return 0.0;
  }
  constexpr double kScale = 100.0;
  if (std::abs(raw_db) > std::numeric_limits<double>::max() / kScale) {
    return raw_db;
  }
  const double quantized = std::round(raw_db * kScale) / kScale;
  if (!std::isfinite(quantized) || quantized == 0.0) {
    return 0.0;
  }
  return quantized;
}

float ClampCompressorReductionDb(float raw_reduction_db) noexcept {
  if (!std::isfinite(raw_reduction_db)) {
    return 0.0f;
  }
  constexpr float kMinReductionDb = -20.0f;
  constexpr float kMaxReductionDb = 0.0f;
  constexpr double kScale = 100.0;
  const float clamped = std::clamp(raw_reduction_db, kMinReductionDb, kMaxReductionDb);
  const float quantized = static_cast<float>(std::round(static_cast<double>(clamped) * kScale) / kScale);
  if (!std::isfinite(quantized) || quantized == 0.0f) {
    return 0.0f;
  }
  return std::clamp(quantized, kMinReductionDb, kMaxReductionDb);
}

double ClampCompressorReductionDb(double raw_db) noexcept {
  if (!std::isfinite(raw_db)) {
    return 0.0;
  }
  constexpr double kMinReductionDb = -40.0;
  constexpr double kMaxReductionDb = 0.0;
  constexpr double kScale = 100.0;
  const double clamped = std::clamp(raw_db, kMinReductionDb, kMaxReductionDb);
  const double quantized = std::round(clamped * kScale) / kScale;
  if (!std::isfinite(quantized) || quantized == 0.0) {
    return 0.0;
  }
  return std::clamp(quantized, kMinReductionDb, kMaxReductionDb);
}

bool VerifyWaveShaperOversampleCoherence(std::int32_t oversample_factor,
                                         std::int32_t sample_rate) noexcept {
  const bool valid_oversample =
      oversample_factor == 1 || oversample_factor == 2 || oversample_factor == 4;
  const bool valid_sample_rate = sample_rate == 44100 || sample_rate == 48000;
  return valid_oversample && valid_sample_rate;
}

float ClampAnalyserFftBinDb(float raw_db) noexcept {
  constexpr float kMinDb = -100.0f;
  constexpr float kMaxDb = -30.0f;
  if (!std::isfinite(raw_db)) {
    return kMinDb;
  }
  const float clamped = std::clamp(raw_db, kMinDb, kMaxDb);
  const float quantized = std::round(clamped * 2.0f) * 0.5f;
  if (!std::isfinite(quantized)) {
    return kMinDb;
  }
  return std::clamp(quantized, kMinDb, kMaxDb);
}

}  // namespace prism::audio
