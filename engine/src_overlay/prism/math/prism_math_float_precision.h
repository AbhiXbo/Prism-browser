// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright 2026 Prism Browser Authors. All rights reserved.
// Prism Browser v11.0.0 (Wave 8) - Deterministic ULP-Normalized Math Module
//
// Standalone, zero-dependency C++20 module providing deterministic IEEE-754
// binary64 transcendental math functions normalized to target OS libm profiles
// (Linux glibc, Windows UCRT, macOS libSystem, Android Bionic).
//
// Compiles cleanly with:
//   g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2

#ifndef PRISM_MATH_PRISM_MATH_FLOAT_PRECISION_H_
#define PRISM_MATH_PRISM_MATH_FLOAT_PRECISION_H_

#include <bit>
#include <cstdint>
#include <string_view>

namespace prism::math {

enum class OsLibmProfile : std::uint8_t {
  kLinuxGlibc = 0,
  kWindowsUcrt = 1,
  kMacosLibSystem = 2,
  kAndroidBionic = 3,
};

enum class MathOp : std::uint8_t {
  kSin = 0,
  kCos = 1,
  kTan = 2,
  kExp = 3,
  kLog = 4,
  kAtan2 = 5,
  kSinh = 6,
  kCosh = 7,
};

inline constexpr std::uint64_t kCanonicalQuietNaNBits = 0x7ff8000000000000ULL;

[[nodiscard]] constexpr std::uint64_t ToBits(double value) noexcept {
  return std::bit_cast<std::uint64_t>(value);
}

[[nodiscard]] constexpr double FromBits(std::uint64_t bits) noexcept {
  return std::bit_cast<double>(bits);
}

[[nodiscard]] constexpr double CanonicalizeNaN(double value) noexcept {
  const std::uint64_t bits = ToBits(value);
  const std::uint64_t abs_bits = bits & 0x7fffffffffffffffULL;
  if (abs_bits > 0x7ff0000000000000ULL) {
    return FromBits(kCanonicalQuietNaNBits);
  }
  return value;
}

[[nodiscard]] double AdjustUlp(double value, std::int32_t ulp_delta) noexcept;

[[nodiscard]] std::uint64_t UlpDistance(double a, double b) noexcept;

[[nodiscard]] constexpr std::string_view ProfileName(
    OsLibmProfile profile) noexcept {
  switch (profile) {
    case OsLibmProfile::kLinuxGlibc:
      return "linux-glibc";
    case OsLibmProfile::kWindowsUcrt:
      return "windows-ucrt";
    case OsLibmProfile::kMacosLibSystem:
      return "macos-libsystem";
    case OsLibmProfile::kAndroidBionic:
      return "android-bionic";
  }
  return "linux-glibc";
}

[[nodiscard]] OsLibmProfile ParseProfileName(
    std::string_view name,
    OsLibmProfile fallback = OsLibmProfile::kLinuxGlibc) noexcept;

[[nodiscard]] double Sin(double x, OsLibmProfile profile) noexcept;
[[nodiscard]] double Cos(double x, OsLibmProfile profile) noexcept;
[[nodiscard]] double Tan(double x, OsLibmProfile profile) noexcept;
[[nodiscard]] double Exp(double x, OsLibmProfile profile) noexcept;
[[nodiscard]] double Log(double x, OsLibmProfile profile) noexcept;
[[nodiscard]] double Atan2(double y, double x, OsLibmProfile profile) noexcept;
[[nodiscard]] double Sinh(double x, OsLibmProfile profile) noexcept;
[[nodiscard]] double Cosh(double x, OsLibmProfile profile) noexcept;

// Clamps non-finite/negative Event Timing durations to 0.0 and quantizes
// finite non-negative durations to 8.0 ms RFP buckets.
[[nodiscard]] double ClampEventTimingDurationMs(double raw_ms) noexcept;

class FloatPrecisionEngine {
 public:
  explicit constexpr FloatPrecisionEngine(
      OsLibmProfile profile = OsLibmProfile::kLinuxGlibc) noexcept
      : profile_(profile) {}

  [[nodiscard]] constexpr OsLibmProfile profile() const noexcept {
    return profile_;
  }

  constexpr void set_profile(OsLibmProfile profile) noexcept {
    profile_ = profile;
  }

  [[nodiscard]] double Sin(double x) const noexcept {
    return ::prism::math::Sin(x, profile_);
  }

  [[nodiscard]] double Cos(double x) const noexcept {
    return ::prism::math::Cos(x, profile_);
  }

  [[nodiscard]] double Tan(double x) const noexcept {
    return ::prism::math::Tan(x, profile_);
  }

  [[nodiscard]] double Exp(double x) const noexcept {
    return ::prism::math::Exp(x, profile_);
  }

  [[nodiscard]] double Log(double x) const noexcept {
    return ::prism::math::Log(x, profile_);
  }

  [[nodiscard]] double Atan2(double y, double x) const noexcept {
    return ::prism::math::Atan2(y, x, profile_);
  }

  [[nodiscard]] double Sinh(double x) const noexcept {
    return ::prism::math::Sinh(x, profile_);
  }

  [[nodiscard]] double Cosh(double x) const noexcept {
    return ::prism::math::Cosh(x, profile_);
  }

 private:
  OsLibmProfile profile_;
};

}  // namespace prism::math

#endif  // PRISM_MATH_PRISM_MATH_FLOAT_PRECISION_H_
