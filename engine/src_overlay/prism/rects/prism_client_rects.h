// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_CLIENT_RECTS_H_
#define PRISM_CLIENT_RECTS_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prism::privacy {

inline constexpr double kDefaultMaxClientRectDeltaPx = 0.005;

struct DomRect {
  double left = 0.0;
  double top = 0.0;
  double width = 0.0;
  double height = 0.0;
  double right = 0.0;
  double bottom = 0.0;

  [[nodiscard]] constexpr double x() const noexcept { return left; }
  [[nodiscard]] constexpr double y() const noexcept { return top; }
  [[nodiscard]] constexpr bool IsZeroSized() const noexcept {
    return width == 0.0 && height == 0.0;
  }

  [[nodiscard]] static constexpr DomRect FromXYWH(double x,
                                                  double y,
                                                  double w,
                                                  double h) noexcept {
    return DomRect{
        .left = x,
        .top = y,
        .width = w,
        .height = h,
        .right = x + w,
        .bottom = y + h,
    };
  }

  [[nodiscard]] constexpr bool operator==(const DomRect&) const noexcept =
      default;
};

struct FarbleKey {
  uint64_t profile_seed = 0;
  std::string_view origin;
  uint64_t dom_path_hash = 0;
};

class SplitMix64 {
 public:
  explicit constexpr SplitMix64(uint64_t seed) noexcept : state_(seed) {}

  [[nodiscard]] static constexpr uint64_t Mix64(uint64_t z) noexcept {
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
  }

  [[nodiscard]] constexpr uint64_t NextU64() noexcept {
    state_ += 0x9e3779b97f4a7c15ULL;
    return Mix64(state_);
  }

  [[nodiscard]] double NextSignedUnitDouble() noexcept;

 private:
  uint64_t state_;
};

[[nodiscard]] uint64_t DeriveFarbleSeed(const FarbleKey& key,
                                        uint64_t domain_tag) noexcept;

[[nodiscard]] DomRect FarbleBoundingClientRect(
    const FarbleKey& key,
    const DomRect& orig,
    double max_delta_px = kDefaultMaxClientRectDeltaPx) noexcept;

[[nodiscard]] std::vector<DomRect> FarbleClientRects(
    const FarbleKey& key,
    std::span<const DomRect> orig_rects,
    double max_delta_px = kDefaultMaxClientRectDeltaPx);

[[nodiscard]] bool VerifyDomRectInvariants(
    const DomRect& orig,
    const DomRect& farbled,
    double max_delta_px = kDefaultMaxClientRectDeltaPx,
    std::string* failure_reason = nullptr);

[[nodiscard]] bool VerifyContainerQueryRectCoherence(
    double container_w,
    double container_h,
    double viewport_w,
    double viewport_h) noexcept;

[[nodiscard]] double QuantizeSvgPathCoordinate(double raw_coord) noexcept;

[[nodiscard]] double QuantizeSvgPathLengthPx(double raw_px) noexcept;

[[nodiscard]] double QuantizeScrollTimelineProgress(
    double raw_progress) noexcept;

}  // namespace prism::privacy

#endif  // PRISM_CLIENT_RECTS_H_
