// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_AUDIO_FARBLER_H_
#define PRISM_AUDIO_FARBLER_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace prism::audio {

inline constexpr float kDefaultMaxEpsilon = 1e-6f;
inline constexpr double kDefaultBytePerturbationRate = 0.0625;

enum class FarbleDomain : std::uint8_t {
  kChannelData = 0,
  kFloatFrequencyData = 1,
  kByteFrequencyData = 2,
};

struct FarbleContext {
  std::uint64_t profile_seed = 0;
  std::string_view origin;
  double sample_rate = 48000.0;
  std::uint32_t channel_index = 0;
};

struct FarbleConfig {
  float max_epsilon = kDefaultMaxEpsilon;
  double byte_perturbation_rate = kDefaultBytePerturbationRate;
  bool enabled = true;
};

class Fnv1a64 {
 public:
  static constexpr std::uint64_t kOffsetBasis = 14695981039346656037ULL;
  static constexpr std::uint64_t kPrime = 1099511628211ULL;

  constexpr Fnv1a64() noexcept = default;
  constexpr void UpdateByte(std::uint8_t byte) noexcept {
    hash_ ^= static_cast<std::uint64_t>(byte);
    hash_ *= kPrime;
  }
  void UpdateBytes(std::span<const std::uint8_t> data) noexcept;
  void UpdateString(std::string_view text) noexcept;
  void UpdateLengthPrefixedString(std::string_view text) noexcept;
  void UpdateU32(std::uint32_t value) noexcept;
  void UpdateU64(std::uint64_t value) noexcept;
  void UpdateCanonicalF32(float value) noexcept;
  void UpdateCanonicalF64(double value) noexcept;
  [[nodiscard]] constexpr std::uint64_t Finalize() const noexcept { return hash_; }

 private:
  std::uint64_t hash_ = kOffsetBasis;
};

class SplitMix64 {
 public:
  static constexpr std::uint64_t kGamma = 0x9E3779B97F4A7C15ULL;
  explicit constexpr SplitMix64(std::uint64_t seed) noexcept : state_(seed) {}

  [[nodiscard]] static constexpr std::uint64_t Mix(std::uint64_t z) noexcept {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }
  [[nodiscard]] constexpr std::uint64_t NextU64() noexcept {
    state_ += kGamma;
    return Mix(state_);
  }
  [[nodiscard]] static constexpr std::uint64_t At(std::uint64_t seed, std::uint64_t index) noexcept {
    return Mix(seed + (index + 1ULL) * kGamma);
  }
  [[nodiscard]] static constexpr double ToSignedUnitDouble(std::uint64_t bits) noexcept {
    constexpr double kInvMax53 = 2.0 / 9007199254740991.0;
    return (static_cast<double>(bits >> 11) * kInvMax53) - 1.0;
  }
  [[nodiscard]] static constexpr double ToUnitDouble(std::uint64_t bits) noexcept {
    constexpr double kInvPow53 = 1.0 / 9007199254740992.0;
    return static_cast<double>(bits >> 11) * kInvPow53;
  }

 private:
  std::uint64_t state_;
};

class AudioFarbler {
 public:
  explicit AudioFarbler(FarbleConfig config = {}) noexcept;
  [[nodiscard]] const FarbleConfig& config() const noexcept { return config_; }
  [[nodiscard]] static std::uint64_t DeriveSeed(const FarbleContext& ctx, FarbleDomain domain) noexcept;

  void FarbleChannelData(std::span<float> samples, const FarbleContext& ctx, std::size_t sample_offset = 0) const noexcept;
  void FarbleFloatFrequencyData(
      std::span<float> frequency_bins,
      const FarbleContext& ctx,
      float min_decibels = std::numeric_limits<float>::lowest(),
      float max_decibels = std::numeric_limits<float>::max()) const noexcept;
  void FarbleByteFrequencyData(std::span<std::uint8_t> frequency_bins, const FarbleContext& ctx) const noexcept;

 private:
  [[nodiscard]] float PerturbFloat(float sample, std::uint64_t seed, std::uint64_t index, float clamp_min, float clamp_max) const noexcept;
  FarbleConfig config_;
};

[[nodiscard]] std::uint64_t HashFloatBuffer(std::span<const float> samples) noexcept;
[[nodiscard]] std::uint64_t HashByteBuffer(std::span<const std::uint8_t> bytes) noexcept;

[[nodiscard]] double QuantizeAudioBaseLatencyMs(double raw_ms) noexcept;
[[nodiscard]] double ComputeDeterministicFftFloorDb(std::uint64_t profile_seed) noexcept;
[[nodiscard]] double QuantizeBiquadGainDb(double raw_db) noexcept;
[[nodiscard]] double QuantizeBiquadFrequencyResponseDb(double raw_db) noexcept;
[[nodiscard]] float ClampCompressorReductionDb(float raw_reduction_db) noexcept;
[[nodiscard]] double ClampCompressorReductionDb(double raw_db) noexcept;
[[nodiscard]] bool VerifyWaveShaperOversampleCoherence(std::int32_t oversample_factor,
                                                       std::int32_t sample_rate) noexcept;
[[nodiscard]] float ClampAnalyserFftBinDb(float raw_db) noexcept;

}  // namespace prism::audio

#endif  // PRISM_AUDIO_FARBLER_H_
