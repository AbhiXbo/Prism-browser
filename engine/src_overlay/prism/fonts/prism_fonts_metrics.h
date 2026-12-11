// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_FONTS_METRICS_H_
#define PRISM_FONTS_METRICS_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace prism::fonts {

enum class TargetOS : uint8_t {
  kWindows11 = 0,
  kMacOS15Sequoia = 1,
  kUbuntuLinux = 2,
  kAndroid15 = 3,
};

enum class FontRegistryTier : uint8_t {
  kStrictBundled = 0,
  kStandardOs = 1,
  kExtendedLocale = 2,
};

inline constexpr double kDefaultMaxPerturbationPx = 0.02;
inline constexpr std::size_t kMinExposedFontCount = 8;
inline constexpr std::size_t kMaxExposedFontCount = 64;
inline constexpr std::size_t kStrictBundledMaxFontCount = 24;
inline constexpr std::size_t kExtendedLocaleMaxFontCount = 128;
inline constexpr uint32_t kMinColrPaletteEntries = 16u;
inline constexpr uint32_t kMaxColrPaletteEntries = 256u;
inline constexpr uint32_t kColrPaletteEntryBucket = 16u;

struct TextMetrics {
  double width = 0.0;
  double actual_bounding_box_ascent = 0.0;
  double actual_bounding_box_descent = 0.0;
  double font_bounding_box_ascent = 0.0;
  double font_bounding_box_descent = 0.0;
};

struct MetricsPerturbationKey {
  uint64_t profile_seed = 0;
  std::string_view origin;
  std::string_view font_family;
  std::string_view text;
};

struct FontRegistryCoherenceReport {
  bool coherent = false;
  bool tier_count_valid = false;
  TargetOS target_os = TargetOS::kWindows11;
  FontRegistryTier tier = FontRegistryTier::kStandardOs;
  std::size_t total_fonts = 0;
  std::size_t allowed_fonts = 0;
  std::size_t cross_os_leak_count = 0;
  std::size_t unregistered_font_count = 0;
  std::size_t invalid_font_count = 0;
  std::size_t duplicate_font_count = 0;
  std::string_view first_violation_family{};
};

[[nodiscard]] constexpr std::string_view TargetOSName(TargetOS os) noexcept {
  switch (os) {
    case TargetOS::kWindows11: return "Windows 11";
    case TargetOS::kMacOS15Sequoia: return "macOS 15 Sequoia";
    case TargetOS::kUbuntuLinux: return "Ubuntu Linux";
    case TargetOS::kAndroid15: return "Android 15";
  }
  return "Unknown";
}

[[nodiscard]] constexpr std::size_t MaxExposedFontCountForTier(FontRegistryTier tier) noexcept {
  switch (tier) {
    case FontRegistryTier::kStrictBundled: return kStrictBundledMaxFontCount;
    case FontRegistryTier::kStandardOs: return kMaxExposedFontCount;
    case FontRegistryTier::kExtendedLocale: return kExtendedLocaleMaxFontCount;
  }
  return kMaxExposedFontCount;
}

[[nodiscard]] std::span<const std::string_view> GetSystemFontCatalog(TargetOS os) noexcept;
[[nodiscard]] bool IsGenericFontFamily(std::string_view font_family) noexcept;
[[nodiscard]] bool IsFontAllowed(TargetOS os, std::string_view font_family, bool allow_generic = true) noexcept;
[[nodiscard]] double ComputeSubpixelDelta(const MetricsPerturbationKey& key, uint8_t metric_channel, double max_delta_px = kDefaultMaxPerturbationPx) noexcept;
[[nodiscard]] TextMetrics NormalizeTextMetrics(const TextMetrics& raw_metrics, const MetricsPerturbationKey& key, double max_delta_px = kDefaultMaxPerturbationPx) noexcept;

[[nodiscard]] bool IsBundledFontAllowedForOs(const std::string& os_family, const std::string& font_family);
[[nodiscard]] std::string ResolveCrossOsFallbackFamily(const std::string& os_family, const std::string& requested_family);
[[nodiscard]] bool IsFontAllowedInOsBundle(const std::string& os_family, const std::string& font_family);
[[nodiscard]] std::size_t ClampExposedFontCount(std::size_t raw_count);

[[nodiscard]] bool IsCrossOsFontLeak(TargetOS target_os, std::string_view font_family) noexcept;
[[nodiscard]] bool IsCrossOsFontLeak(const std::string& os_family, const std::string& font_family);
[[nodiscard]] FontRegistryCoherenceReport VerifyBundledOsFontRegistry(
    TargetOS target_os,
    std::span<const std::string_view> exposed_fonts,
    FontRegistryTier tier = FontRegistryTier::kStandardOs,
    bool allow_generic = false) noexcept;
[[nodiscard]] FontRegistryCoherenceReport VerifyBundledOsFontRegistry(
    const std::string& os_family,
    std::span<const std::string_view> exposed_fonts,
    FontRegistryTier tier = FontRegistryTier::kStandardOs,
    bool allow_generic = false);
[[nodiscard]] bool VerifyBundledFontRegistryVisibility(
    const std::string& os_family,
    const std::string& font_family);
[[nodiscard]] std::string_view ResolveBundledFontFallbackFamily(
    std::string_view os_family,
    std::string_view generic_family) noexcept;
[[nodiscard]] uint32_t ClampColrPaletteEntries(uint32_t raw_entries) noexcept;

}  // namespace prism::fonts

#endif  // PRISM_FONTS_METRICS_H_
