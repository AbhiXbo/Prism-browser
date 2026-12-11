// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_client_rects.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace prism::privacy {

namespace {

inline constexpr uint64_t kOriginHashInitTag = 0x243f6a8885a308d3ULL;
inline constexpr uint64_t kBoundingClientRectTag = 0x13198a2e03707344ULL;
inline constexpr uint64_t kRangeClientRectsTag = 0xa4093822299f31d0ULL;
inline constexpr uint64_t kRectIndexMixTag = 0x082efa98ec4e6c89ULL;
inline constexpr double kHalfDeltaScale = 0.499999;

[[nodiscard]] bool IsFiniteRect(const DomRect& r) noexcept {
  return std::isfinite(r.left) && std::isfinite(r.top) &&
         std::isfinite(r.width) && std::isfinite(r.height) &&
         std::isfinite(r.right) && std::isfinite(r.bottom);
}

[[nodiscard]] double NormalizeZero(double v) noexcept {
  return v == 0.0 ? 0.0 : v;
}

[[nodiscard]] DomRect PerturbRectWithPrng(const DomRect& orig,
                                          SplitMix64& prng,
                                          double max_delta_px) noexcept {
  if (!IsFiniteRect(orig) || !std::isfinite(max_delta_px) ||
      max_delta_px < 0.0) {
    return orig;
  }

  const double base_left = NormalizeZero(orig.left);
  const double base_top = NormalizeZero(orig.top);
  const double base_width = orig.width < 0.0 ? 0.0 : NormalizeZero(orig.width);
  const double base_height = orig.height < 0.0 ? 0.0 : NormalizeZero(orig.height);

  if (base_width == 0.0 && base_height == 0.0) {
    return DomRect::FromXYWH(base_left, base_top, 0.0, 0.0);
  }
  if (max_delta_px == 0.0) {
    return DomRect::FromXYWH(base_left, base_top, base_width, base_height);
  }

  const double u_left = prng.NextSignedUnitDouble();
  const double u_top = prng.NextSignedUnitDouble();
  const double u_width = prng.NextSignedUnitDouble();
  const double u_height = prng.NextSignedUnitDouble();

  const double half_bound = max_delta_px * kHalfDeltaScale;
  const double dx = u_left * half_bound;
  const double dy = u_top * half_bound;

  double dw = 0.0;
  if (base_width > 0.0) {
    const double min_dw = -(std::min)(half_bound, base_width * 0.5);
    dw = std::clamp(u_width * half_bound, min_dw, half_bound);
  }

  double dh = 0.0;
  if (base_height > 0.0) {
    const double min_dh = -(std::min)(half_bound, base_height * 0.5);
    dh = std::clamp(u_height * half_bound, min_dh, half_bound);
  }

  const double next_left = NormalizeZero(base_left + dx);
  const double next_top = NormalizeZero(base_top + dy);
  const double next_width = NormalizeZero((std::max)(0.0, base_width + dw));
  const double next_height = NormalizeZero((std::max)(0.0, base_height + dh));

  const DomRect candidate =
      DomRect::FromXYWH(next_left, next_top, next_width, next_height);
  if (!IsFiniteRect(candidate)) {
    return DomRect::FromXYWH(base_left, base_top, base_width, base_height);
  }
  return candidate;
}

void SetFailure(std::string* out, std::string_view msg) {
  if (out != nullptr) {
    *out = std::string(msg);
  }
}

}  // namespace

double SplitMix64::NextSignedUnitDouble() noexcept {
  constexpr double kInvMax53 = 1.0 / static_cast<double>((1ULL << 53) - 1ULL);
  const uint64_t bits = NextU64() >> 11;
  const double unit = static_cast<double>(bits) * kInvMax53;
  return (unit * 2.0) - 1.0;
}

uint64_t DeriveFarbleSeed(const FarbleKey& key, uint64_t domain_tag) noexcept {
  uint64_t state = SplitMix64::Mix64(key.profile_seed ^ kOriginHashInitTag);
  state = SplitMix64::Mix64(state ^ domain_tag);

  const char* data = key.origin.data();
  const std::size_t len = key.origin.size();
  std::size_t offset = 0;

  if (data != nullptr && len > 0U) {
    while (offset + sizeof(uint64_t) <= len) {
      uint64_t chunk = 0;
      std::memcpy(&chunk, data + offset, sizeof(uint64_t));
      state = SplitMix64::Mix64(state ^ chunk);
      offset += sizeof(uint64_t);
    }

    if (offset < len) {
      uint64_t tail = 0;
      for (std::size_t i = 0; offset + i < len; ++i) {
        tail |= static_cast<uint64_t>(
                    static_cast<unsigned char>(data[offset + i]))
                << (8U * i);
      }
      state = SplitMix64::Mix64(state ^ tail);
    }
  }

  state = SplitMix64::Mix64(state ^ static_cast<uint64_t>(len));
  state = SplitMix64::Mix64(state ^ key.dom_path_hash);
  return state;
}

DomRect FarbleBoundingClientRect(const FarbleKey& key,
                                 const DomRect& orig,
                                 double max_delta_px) noexcept {
  const uint64_t seed = DeriveFarbleSeed(key, kBoundingClientRectTag);
  SplitMix64 prng(seed);
  return PerturbRectWithPrng(orig, prng, max_delta_px);
}

std::vector<DomRect> FarbleClientRects(const FarbleKey& key,
                                       std::span<const DomRect> orig_rects,
                                       double max_delta_px) {
  std::vector<DomRect> result;
  result.reserve(orig_rects.size());

  const uint64_t base_seed = DeriveFarbleSeed(key, kRangeClientRectsTag);
  for (std::size_t i = 0; i < orig_rects.size(); ++i) {
    const uint64_t rect_seed = SplitMix64::Mix64(
        base_seed ^ (static_cast<uint64_t>(i) * kRectIndexMixTag));
    SplitMix64 prng(rect_seed);
    result.push_back(PerturbRectWithPrng(orig_rects[i], prng, max_delta_px));
  }

  return result;
}

bool VerifyDomRectInvariants(const DomRect& orig,
                             const DomRect& farbled,
                             double max_delta_px,
                             std::string* failure_reason) {
  if (!std::isfinite(max_delta_px) || max_delta_px < 0.0) {
    SetFailure(failure_reason, "max_delta_px must be finite and non-negative");
    return false;
  }
  if (!IsFiniteRect(orig) || !IsFiniteRect(farbled)) {
    SetFailure(failure_reason, "rect contains non-finite (NaN/Inf) value");
    return false;
  }
  if (farbled.width < 0.0 || farbled.height < 0.0) {
    SetFailure(failure_reason, "farbled rect has negative width or height");
    return false;
  }
  if (farbled.right != farbled.left + farbled.width) {
    SetFailure(failure_reason, "invariant violated: right != left + width");
    return false;
  }
  if (farbled.bottom != farbled.top + farbled.height) {
    SetFailure(failure_reason, "invariant violated: bottom != top + height");
    return false;
  }
  if (orig.IsZeroSized() && !farbled.IsZeroSized()) {
    SetFailure(failure_reason, "zero-sized rect became non-zero");
    return false;
  }
  if (orig.IsZeroSized() &&
      (farbled.left != orig.left || farbled.top != orig.top)) {
    SetFailure(failure_reason, "zero-sized rect position was perturbed");
    return false;
  }

  const auto exceeds_bound = [max_delta_px](double a, double b) noexcept {
    return std::abs(a - b) > max_delta_px;
  };
  if (exceeds_bound(farbled.left, orig.left) ||
      exceeds_bound(farbled.top, orig.top) ||
      exceeds_bound(farbled.width, orig.width) ||
      exceeds_bound(farbled.height, orig.height) ||
      exceeds_bound(farbled.right, orig.right) ||
      exceeds_bound(farbled.bottom, orig.bottom)) {
    SetFailure(failure_reason, "perturbation exceeds max_delta_px bound");
    return false;
  }

  if (failure_reason != nullptr) {
    failure_reason->clear();
  }
  return true;
}

bool VerifyContainerQueryRectCoherence(double container_w,
                                       double container_h,
                                       double viewport_w,
                                       double viewport_h) noexcept {
  if (!std::isfinite(container_w) || !std::isfinite(container_h) ||
      !std::isfinite(viewport_w) || !std::isfinite(viewport_h)) {
    return false;
  }
  if (viewport_w <= 0.0 || viewport_h <= 0.0) {
    return false;
  }
  if (container_w < 0.0 || container_h < 0.0) {
    return false;
  }
  return container_w <= viewport_w + kDefaultMaxClientRectDeltaPx &&
         container_h <= viewport_h + kDefaultMaxClientRectDeltaPx;
}

double QuantizeSvgPathCoordinate(double raw_coord) noexcept {
  if (!std::isfinite(raw_coord)) {
    return 0.0;
  }
  constexpr double kScale = 100.0;
  const double scaled = raw_coord * kScale;
  if (!std::isfinite(scaled)) {
    return NormalizeZero(raw_coord);
  }
  const double quantized = std::round(scaled) / kScale;
  if (!std::isfinite(quantized)) {
    return NormalizeZero(raw_coord);
  }
  return NormalizeZero(quantized);
}

double QuantizeSvgPathLengthPx(double raw_px) noexcept {
  if (!std::isfinite(raw_px) || raw_px < 0.0) {
    return 0.0;
  }
  constexpr double kScale = 20.0;
  const double scaled = raw_px * kScale;
  if (!std::isfinite(scaled)) {
    return NormalizeZero(raw_px);
  }
  const double quantized = std::round(scaled) / kScale;
  if (!std::isfinite(quantized)) {
    return NormalizeZero(raw_px);
  }
  return NormalizeZero(quantized);
}

double QuantizeScrollTimelineProgress(double raw_progress) noexcept {
  if (!std::isfinite(raw_progress)) {
    return 0.0;
  }
  const double clamped = std::clamp(raw_progress, 0.0, 1.0);
  const double quantized = std::floor(clamped * 100.0 + 1e-9) / 100.0;
  return NormalizeZero(std::clamp(quantized, 0.0, 1.0));
}

}  // namespace prism::privacy
