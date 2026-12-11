// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_canvas_farbler.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

namespace prism::canvas {
namespace {

constexpr std::string_view kKeyDomainTag = "prism.browser.v6.0.0.canvas.farble.v1";
constexpr std::string_view kDigestDomainTag = "prism.browser.v6.0.0.canvas.digest.v1";
constexpr std::string_view kPngFilterDomainTag = "prism.browser.v6.0.0.canvas.png_filter.v1";

constexpr char ToLowerAsciiChar(char ch) noexcept {
  if (ch >= 'A' && ch <= 'Z') {
    return static_cast<char>(ch - 'A' + 'a');
  }
  return ch;
}

constexpr bool AsciiEqualsIgnoreCase(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (ToLowerAsciiChar(a[i]) != ToLowerAsciiChar(b[i])) return false;
  }
  return true;
}

constexpr std::array<std::uint8_t, 4> ToLeBytes32(std::uint32_t v) noexcept {
  return {
      static_cast<std::uint8_t>(v & 0xffu),
      static_cast<std::uint8_t>((v >> 8) & 0xffu),
      static_cast<std::uint8_t>((v >> 16) & 0xffu),
      static_cast<std::uint8_t>((v >> 24) & 0xffu),
  };
}

constexpr std::array<std::uint8_t, 8> ToLeBytes64(std::uint64_t v) noexcept {
  return {
      static_cast<std::uint8_t>(v & 0xffu),
      static_cast<std::uint8_t>((v >> 8) & 0xffu),
      static_cast<std::uint8_t>((v >> 16) & 0xffu),
      static_cast<std::uint8_t>((v >> 24) & 0xffu),
      static_cast<std::uint8_t>((v >> 32) & 0xffu),
      static_cast<std::uint8_t>((v >> 40) & 0xffu),
      static_cast<std::uint8_t>((v >> 48) & 0xffu),
      static_cast<std::uint8_t>((v >> 56) & 0xffu),
  };
}

constexpr std::uint64_t Fnv1aUpdateString(std::uint64_t hash, std::string_view text) noexcept {
  if (text.data() == nullptr || text.empty()) return hash;
  for (const char ch : text) {
    hash ^= static_cast<std::uint64_t>(static_cast<std::uint8_t>(ch));
    hash *= CanvasFarbler::kFnv1aPrime;
  }
  return hash;
}

constexpr std::uint8_t ClampAddDelta(std::uint8_t channel, int delta) noexcept {
  return static_cast<std::uint8_t>(std::clamp(static_cast<int>(channel) + delta, 0, 255));
}

constexpr std::uint8_t AbsDiffU8(std::uint8_t a, std::uint8_t b) noexcept {
  return a >= b ? static_cast<std::uint8_t>(a - b) : static_cast<std::uint8_t>(b - a);
}

constexpr std::uint64_t PixelWord(const FarbleKey& key, std::uint32_t x, std::uint32_t y) noexcept {
  const std::uint64_t coord = (static_cast<std::uint64_t>(y) << 32) | static_cast<std::uint64_t>(x);
  const std::uint64_t mixed =
      CanvasFarbler::SplitMix64(key.k0 ^ coord) ^
      CanvasFarbler::SplitMix64(key.k1 + (coord * 0x9e3779b97f4a7c15ULL));
  return CanvasFarbler::SplitMix64(mixed);
}

}  // namespace

std::string BufferDigest::ToHex() const {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  std::string out(32, '0');
  for (int i = 0; i < 16; ++i) {
    const unsigned shift = static_cast<unsigned>(60 - (i * 4));
    out[static_cast<std::size_t>(i)] = kHexDigits[(hi >> shift) & 0xfu];
    out[static_cast<std::size_t>(i + 16)] = kHexDigits[(lo >> shift) & 0xfu];
  }
  return out;
}

FarbleKey CanvasFarbler::DeriveKey(std::uint64_t profile_seed, std::string_view origin, std::uint32_t width, std::uint32_t height) noexcept {
  const std::string_view safe_origin = origin.data() == nullptr ? std::string_view{} : origin;
  std::uint64_t h = kFnv1aOffsetBasis;
  h = Fnv1aUpdateString(h, kKeyDomainTag);
  h = Fnv1aUpdate(h, ToLeBytes64(profile_seed));
  h = Fnv1aUpdate(h, ToLeBytes64(static_cast<std::uint64_t>(safe_origin.size())));
  h = Fnv1aUpdateString(h, safe_origin);
  h = Fnv1aUpdate(h, ToLeBytes32(width));
  h = Fnv1aUpdate(h, ToLeBytes32(height));
  const std::uint64_t k0 = SplitMix64(h ^ profile_seed);
  const std::uint64_t k1 = SplitMix64(h ^ (profile_seed * 0xbf58476d1ce4e5b9ULL) ^ 0x517cc1b727220a95ULL);
  return FarbleKey{k0, k1};
}

FarbleStats CanvasFarbler::FarbleInPlace(MutablePixelBufferView buffer, std::uint64_t profile_seed, std::string_view origin, CanvasSurface) const noexcept {
  if (!buffer.IsValid()) return FarbleStats{};
  return FarbleInPlace(buffer, DeriveKey(profile_seed, origin, buffer.width, buffer.height));
}

FarbleStats CanvasFarbler::FarbleInPlace(MutablePixelBufferView buffer, const FarbleKey& key) const noexcept {
  FarbleStats stats{};
  if (!buffer.IsValid()) return stats;
  const std::size_t stride = buffer.EffectiveStride();
  const std::uint64_t period = config_.sample_period == 0u ? 1ULL : static_cast<std::uint64_t>(config_.sample_period);
  stats.total_pixels = static_cast<std::uint64_t>(buffer.width) * static_cast<std::uint64_t>(buffer.height);

  for (std::uint32_t y = 0; y < buffer.height; ++y) {
    const std::size_t row_offset = static_cast<std::size_t>(y) * stride;
    for (std::uint32_t x = 0; x < buffer.width; ++x) {
      const std::size_t px = row_offset + static_cast<std::size_t>(x) * 4u;
      const std::uint8_t r = buffer.data[px + 0], g = buffer.data[px + 1], b = buffer.data[px + 2], a = buffer.data[px + 3];
      if (a == 0u) {
        ++stats.skipped_transparent_pixels;
        continue;
      }
      if (config_.skip_pure_black_and_white && ((r == 0u && g == 0u && b == 0u) || (r == 255u && g == 255u && b == 255u))) {
        ++stats.skipped_bw_edge_pixels;
        continue;
      }
      ++stats.eligible_pixels;
      const std::uint64_t word = PixelWord(key, x, y);
      if ((word % period) != 0ULL) continue;

      std::uint32_t mask = static_cast<std::uint32_t>((word >> 32) & 0x7u);
      if (mask == 0u) mask = 1u << static_cast<std::uint32_t>((word >> 38) % 3u);

      std::uint64_t changed = 0;
      for (std::uint32_t c = 0; c < 3u; ++c) {
        if ((mask & (1u << c)) == 0u) continue;
        const int delta = (((word >> (35u + c)) & 1ULL) == 0ULL) ? -1 : 1;
        const std::uint8_t before = buffer.data[px + c];
        const std::uint8_t after = ClampAddDelta(before, delta);
        buffer.data[px + c] = after;
        if (after != before) ++changed;
      }
      if (changed > 0) {
        ++stats.perturbed_pixels;
        stats.perturbed_channels += changed;
      }
    }
  }
  return stats;
}

BufferDigest CanvasFarbler::ComputeBufferDigest(PixelBufferView buffer) noexcept {
  if (!buffer.IsValid()) return BufferDigest{};
  std::uint64_t h0 = Fnv1aUpdateString(kFnv1aOffsetBasis, kDigestDomainTag);
  std::uint64_t h1 = Fnv1aUpdateString(kFnv1aOffsetBasis ^ 0x9e3779b97f4a7c15ULL, kDigestDomainTag);
  h0 = Fnv1aUpdate(Fnv1aUpdate(h0, ToLeBytes32(buffer.width)), ToLeBytes32(buffer.height));
  h1 = Fnv1aUpdate(Fnv1aUpdate(h1, ToLeBytes32(buffer.height)), ToLeBytes32(buffer.width));
  const std::size_t stride = buffer.EffectiveStride();
  const std::size_t row_bytes = static_cast<std::size_t>(buffer.width) * 4u;
  for (std::uint32_t y = 0; y < buffer.height; ++y) {
    const auto row = buffer.data.subspan(static_cast<std::size_t>(y) * stride, row_bytes);
    h0 = Fnv1aUpdate(h0, row);
    h1 = Fnv1aUpdate(Fnv1aUpdate(h1, ToLeBytes32(y)), row);
  }
  return BufferDigest{SplitMix64(h0 ^ SplitMix64(h1)), SplitMix64(h1 ^ SplitMix64(h0 + 0x9e3779b97f4a7c15ULL))};
}

VisualDeltaReport CanvasFarbler::VerifyVisualDelta(PixelBufferView original, PixelBufferView farbled) noexcept {
  VisualDeltaReport rep{};
  if (!original.IsValid() || !farbled.IsValid() || original.width != farbled.width || original.height != farbled.height) return rep;
  const std::size_t os = original.EffectiveStride(), fs = farbled.EffectiveStride();
  rep.total_pixels = static_cast<std::uint64_t>(original.width) * static_cast<std::uint64_t>(original.height);
  for (std::uint32_t y = 0; y < original.height; ++y) {
    for (std::uint32_t x = 0; x < original.width; ++x) {
      const std::size_t op = static_cast<std::size_t>(y) * os + static_cast<std::size_t>(x) * 4u;
      const std::size_t fp = static_cast<std::size_t>(y) * fs + static_cast<std::size_t>(x) * 4u;
      bool changed = false;
      for (std::size_t c = 0; c < 3u; ++c) {
        const std::uint8_t d = AbsDiffU8(original.data[op + c], farbled.data[fp + c]);
        if (d > 0u) {
          changed = true;
          ++rep.perturbed_channels;
          if (d > rep.max_rgb_delta) rep.max_rgb_delta = d;
        }
      }
      const std::uint8_t ad = AbsDiffU8(original.data[op + 3], farbled.data[fp + 3]);
      if (ad > rep.max_alpha_delta) rep.max_alpha_delta = ad;
      if (changed) ++rep.perturbed_pixels;
    }
  }
  rep.valid = (rep.max_rgb_delta <= 1u) && (rep.max_alpha_delta == 0u);
  return rep;
}

CrossOriginReport CanvasFarbler::VerifyCrossOriginUnlinkability(PixelBufferView a, PixelBufferView b) noexcept {
  CrossOriginReport rep{};
  if (!a.IsValid() || !b.IsValid() || a.width != b.width || a.height != b.height) return rep;
  rep.valid = true;
  rep.digest_a = ComputeBufferDigest(a);
  rep.digest_b = ComputeBufferDigest(b);
  const std::size_t sa = a.EffectiveStride(), sb = b.EffectiveStride();
  for (std::uint32_t y = 0; y < a.height; ++y) {
    for (std::uint32_t x = 0; x < a.width; ++x) {
      const std::size_t pa = static_cast<std::size_t>(y) * sa + static_cast<std::size_t>(x) * 4u;
      const std::size_t pb = static_cast<std::size_t>(y) * sb + static_cast<std::size_t>(x) * 4u;
      bool diff = false;
      for (std::size_t c = 0; c < 4u; ++c) {
        if (a.data[pa + c] != b.data[pb + c]) {
          diff = true;
          ++rep.differing_channels;
        }
      }
      if (diff) ++rep.differing_pixels;
    }
  }
  rep.unlinkable = (rep.digest_a != rep.digest_b) && (rep.differing_pixels > 0u);
  return rep;
}

bool VerifyCanvasColorSpaceCoherence(const std::string& os_family,
                                     const std::string& color_space) {
  if (os_family.empty() || color_space.empty()) {
    return false;
  }
  const bool is_display_p3_os =
      AsciiEqualsIgnoreCase(os_family, "macos") ||
      AsciiEqualsIgnoreCase(os_family, "windows") ||
      AsciiEqualsIgnoreCase(os_family, "android");
  const bool is_known_os =
      is_display_p3_os ||
      AsciiEqualsIgnoreCase(os_family, "linux") ||
      AsciiEqualsIgnoreCase(os_family, "ios");

  if (!is_known_os) {
    return false;
  }
  if (AsciiEqualsIgnoreCase(color_space, "srgb")) {
    return true;
  }
  if (AsciiEqualsIgnoreCase(color_space, "display-p3")) {
    return is_display_p3_os;
  }
  return false;
}

std::uint8_t ComputeDeterministicPngFilterByte(std::uint64_t profile_seed,
                                               std::uint32_t row_index) noexcept {
  std::uint64_t h = CanvasFarbler::kFnv1aOffsetBasis;
  h = Fnv1aUpdateString(h, kPngFilterDomainTag);
  h = CanvasFarbler::Fnv1aUpdate(h, ToLeBytes64(profile_seed));
  h = CanvasFarbler::Fnv1aUpdate(h, ToLeBytes32(row_index));
  const std::uint64_t mixed = CanvasFarbler::SplitMix64(
      h ^ profile_seed ^ (static_cast<std::uint64_t>(row_index) * 0x9e3779b97f4a7c15ULL));
  return static_cast<std::uint8_t>(mixed % 5ULL);
}

double QuantizeSvgTextLength(double raw_length) noexcept {
  if (!std::isfinite(raw_length) || raw_length <= 0.0) {
    return 0.0;
  }
  constexpr double kBucketPx = 0.125;
  constexpr double kInvBucketPx = 8.0;
  if (raw_length > (std::numeric_limits<double>::max)() * kBucketPx) {
    return raw_length;
  }
  const double quantized = std::round(raw_length * kInvBucketPx) * kBucketPx;
  if (!std::isfinite(quantized) || quantized <= 0.0) {
    return 0.0;
  }
  return quantized;
}

double QuantizeCanvasTextMetric(double raw_px) noexcept {
  if (!std::isfinite(raw_px)) {
    return 0.0;
  }
  constexpr double kStepPx = 0.05;
  constexpr double kInvStepPx = 20.0;
  if (std::abs(raw_px) > (std::numeric_limits<double>::max)() * kStepPx) {
    return raw_px;
  }
  const double quantized = std::round(raw_px * kInvStepPx) / kInvStepPx;
  if (!std::isfinite(quantized)) {
    return 0.0;
  }
  return quantized == 0.0 ? 0.0 : quantized;
}

double ClampTextMetricsSubpixelPx(double raw_px) noexcept {
  if (!std::isfinite(raw_px)) {
    return 0.0;
  }
  constexpr double kMaxAbsPx = 65536.0;
  const double clamped = std::clamp(raw_px, -kMaxAbsPx, kMaxAbsPx);
  const double quantized = std::round(clamped * 4.0) * 0.25;
  if (!std::isfinite(quantized) || quantized == 0.0) {
    return 0.0;
  }
  return std::clamp(quantized, -kMaxAbsPx, kMaxAbsPx);
}

double ClampShadowBlurRadiusPx(double raw_radius_px) noexcept {
  if (!std::isfinite(raw_radius_px) || raw_radius_px <= 0.0) {
    return 0.0;
  }
  constexpr double kMaxShadowBlurRadiusPx = 64.0;
  const double clamped = (std::min)(raw_radius_px, kMaxShadowBlurRadiusPx);
  const double quantized = std::floor(clamped * 2.0) * 0.5;
  if (!std::isfinite(quantized) || quantized <= 0.0) {
    return 0.0;
  }
  return std::clamp(quantized, 0.0, kMaxShadowBlurRadiusPx);
}

}  // namespace prism::canvas
