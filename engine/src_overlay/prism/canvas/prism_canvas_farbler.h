// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_CANVAS_FARBLER_H_
#define PRISM_CANVAS_FARBLER_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>

namespace prism::canvas {

enum class CanvasSurface : std::uint8_t {
  kMainThreadCanvas = 0,
  kOffscreenCanvas = 1,
  kWebWorker = 2,
};

struct FarbleConfig {
  std::uint32_t sample_period = 64;
  bool skip_pure_black_and_white = true;
};

struct FarbleKey {
  std::uint64_t k0 = 0;
  std::uint64_t k1 = 0;
  [[nodiscard]] constexpr bool operator==(const FarbleKey&) const noexcept = default;
};

struct PixelBufferView {
  std::span<const std::uint8_t> data{};
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::size_t row_stride_bytes = 0;

  [[nodiscard]] constexpr std::size_t EffectiveStride() const noexcept {
    return row_stride_bytes == 0 ? static_cast<std::size_t>(width) * 4u : row_stride_bytes;
  }

  [[nodiscard]] constexpr bool IsValid() const noexcept {
    if (data.data() == nullptr || data.empty() || width == 0 || height == 0) return false;
    constexpr std::size_t kMaxSize = (std::numeric_limits<std::size_t>::max)();
    if (static_cast<std::size_t>(width) > kMaxSize / 4u) return false;
    const std::size_t min_row_bytes = static_cast<std::size_t>(width) * 4u;
    const std::size_t stride = EffectiveStride();
    if (stride < min_row_bytes) return false;
    const std::size_t rows_minus_one = static_cast<std::size_t>(height) - 1u;
    if (rows_minus_one > (kMaxSize - min_row_bytes) / stride) return false;
    return data.size() >= rows_minus_one * stride + min_row_bytes;
  }
};

struct MutablePixelBufferView {
  std::span<std::uint8_t> data{};
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::size_t row_stride_bytes = 0;

  [[nodiscard]] constexpr std::size_t EffectiveStride() const noexcept {
    return row_stride_bytes == 0 ? static_cast<std::size_t>(width) * 4u : row_stride_bytes;
  }
  [[nodiscard]] constexpr bool IsValid() const noexcept { return AsConst().IsValid(); }
  [[nodiscard]] constexpr PixelBufferView AsConst() const noexcept {
    return PixelBufferView{std::span<const std::uint8_t>(data.data(), data.size()), width, height, row_stride_bytes};
  }
};

struct BufferDigest {
  std::uint64_t hi = 0;
  std::uint64_t lo = 0;
  [[nodiscard]] constexpr bool operator==(const BufferDigest&) const noexcept = default;
  [[nodiscard]] std::string ToHex() const;
};

struct FarbleStats {
  std::uint64_t total_pixels = 0;
  std::uint64_t eligible_pixels = 0;
  std::uint64_t perturbed_pixels = 0;
  std::uint64_t perturbed_channels = 0;
  std::uint64_t skipped_transparent_pixels = 0;
  std::uint64_t skipped_bw_edge_pixels = 0;
};

struct VisualDeltaReport {
  bool valid = false;
  std::uint8_t max_rgb_delta = 0;
  std::uint8_t max_alpha_delta = 0;
  std::uint64_t total_pixels = 0;
  std::uint64_t perturbed_pixels = 0;
  std::uint64_t perturbed_channels = 0;
};

struct CrossOriginReport {
  bool valid = false;
  bool unlinkable = false;
  BufferDigest digest_a{};
  BufferDigest digest_b{};
  std::uint64_t differing_pixels = 0;
  std::uint64_t differing_channels = 0;
};

class CanvasFarbler {
 public:
  explicit constexpr CanvasFarbler(FarbleConfig config = {}) noexcept : config_(NormalizeConfig(config)) {}
  [[nodiscard]] constexpr const FarbleConfig& config() const noexcept { return config_; }

  [[nodiscard]] static constexpr std::uint64_t SplitMix64(std::uint64_t x) noexcept {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
  }

  static constexpr std::uint64_t kFnv1aOffsetBasis = 0xcbf29ce484222325ULL;
  static constexpr std::uint64_t kFnv1aPrime = 0x00000100000001b3ULL;

  [[nodiscard]] static constexpr std::uint64_t Fnv1aUpdate(std::uint64_t hash, std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.data() == nullptr || bytes.empty()) return hash;
    for (const std::uint8_t b : bytes) {
      hash ^= static_cast<std::uint64_t>(b);
      hash *= kFnv1aPrime;
    }
    return hash;
  }

  [[nodiscard]] static FarbleKey DeriveKey(std::uint64_t profile_seed, std::string_view origin, std::uint32_t width, std::uint32_t height) noexcept;
  [[nodiscard]] FarbleStats FarbleInPlace(MutablePixelBufferView buffer, std::uint64_t profile_seed, std::string_view origin, CanvasSurface surface = CanvasSurface::kMainThreadCanvas) const noexcept;
  [[nodiscard]] FarbleStats FarbleInPlace(MutablePixelBufferView buffer, const FarbleKey& key) const noexcept;
  [[nodiscard]] static BufferDigest ComputeBufferDigest(PixelBufferView buffer) noexcept;
  [[nodiscard]] static VisualDeltaReport VerifyVisualDelta(PixelBufferView original, PixelBufferView farbled) noexcept;
  [[nodiscard]] static CrossOriginReport VerifyCrossOriginUnlinkability(PixelBufferView origin_a_farbled, PixelBufferView origin_b_farbled) noexcept;

 private:
  [[nodiscard]] static constexpr FarbleConfig NormalizeConfig(FarbleConfig cfg) noexcept {
    if (cfg.sample_period == 0) cfg.sample_period = 1;
    return cfg;
  }
  FarbleConfig config_;
};

[[nodiscard]] bool VerifyCanvasColorSpaceCoherence(const std::string& os_family,
                                                   const std::string& color_space);
[[nodiscard]] std::uint8_t ComputeDeterministicPngFilterByte(std::uint64_t profile_seed,
                                                             std::uint32_t row_index) noexcept;
[[nodiscard]] double QuantizeSvgTextLength(double raw_length) noexcept;
[[nodiscard]] double QuantizeCanvasTextMetric(double raw_px) noexcept;
[[nodiscard]] double ClampTextMetricsSubpixelPx(double raw_px) noexcept;
[[nodiscard]] double ClampShadowBlurRadiusPx(double raw_radius_px) noexcept;

}  // namespace prism::canvas

#endif  // PRISM_CANVAS_FARBLER_H_
