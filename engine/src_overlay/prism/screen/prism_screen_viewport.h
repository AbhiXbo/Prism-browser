// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_BROWSER_SCREEN_VIEWPORT_H_
#define PRISM_BROWSER_SCREEN_VIEWPORT_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::screen {

enum class DisplayPresetId : std::uint8_t {
  kWin11Desktop1080p = 0,
  kWin11Desktop1440p,
  kMacBookPro14Retina,
  kUbuntuDesktop1080p,
  kPixel9Android,
};

enum class PlatformClass : std::uint8_t {
  kWindows = 0,
  kMacOS,
  kLinux,
  kAndroid,
};

enum class OrientationType : std::uint8_t {
  kLandscapePrimary = 0,
  kLandscapeSecondary,
  kPortraitPrimary,
  kPortraitSecondary,
};

enum class PointerType : std::uint8_t {
  kNone = 0,
  kCoarse,
  kFine,
};

enum class HoverCapability : std::uint8_t {
  kNone = 0,
  kHover,
};

enum class ColorScheme : std::uint8_t {
  kLight = 0,
  kDark,
};

enum class ReducedMotion : std::uint8_t {
  kNoPreference = 0,
  kReduce,
};

enum class ColorGamut : std::uint8_t {
  kSrgb = 0,
  kP3,
  kRec2020,
};

enum class DisplayMode : std::uint8_t {
  kBrowser = 0,
  kStandalone,
  kMinimalUi,
  kFullscreen,
};

struct ScreenViewportMetrics {
  DisplayPresetId preset = DisplayPresetId::kWin11Desktop1080p;
  PlatformClass platform = PlatformClass::kWindows;
  bool is_mobile = false;

  std::int32_t width = 1920;
  std::int32_t height = 1080;
  std::int32_t avail_width = 1920;
  std::int32_t avail_height = 1032;
  std::int32_t avail_left = 0;
  std::int32_t avail_top = 0;

  std::int32_t color_depth = 24;
  std::int32_t pixel_depth = 24;

  std::int32_t screen_x = 0;
  std::int32_t screen_y = 0;
  std::int32_t outer_width = 1920;
  std::int32_t outer_height = 1032;
  std::int32_t inner_width = 1920;
  std::int32_t inner_height = 944;

  double visual_viewport_width = 1920.0;
  double visual_viewport_height = 944.0;
  double visual_viewport_scale = 1.0;

  double device_pixel_ratio = 1.0;
  std::int32_t physical_width = 1920;
  std::int32_t physical_height = 1080;

  OrientationType orientation = OrientationType::kLandscapePrimary;
  std::uint16_t orientation_angle = 0;

  PointerType pointer = PointerType::kFine;
  PointerType any_pointer = PointerType::kFine;
  HoverCapability hover = HoverCapability::kHover;
  HoverCapability any_hover = HoverCapability::kHover;
  std::int32_t max_touch_points = 0;

  ColorScheme color_scheme = ColorScheme::kLight;
  ReducedMotion reduced_motion = ReducedMotion::kNoPreference;
  ColorGamut color_gamut = ColorGamut::kSrgb;
  DisplayMode display_mode = DisplayMode::kBrowser;
};

struct SynthesisOptions {
  ColorScheme color_scheme = ColorScheme::kLight;
  ReducedMotion reduced_motion = ReducedMotion::kNoPreference;
  DisplayMode display_mode = DisplayMode::kBrowser;

  std::optional<std::int32_t> target_outer_width;
  std::optional<std::int32_t> target_outer_height;
  std::optional<std::int32_t> window_offset_x;
  std::optional<std::int32_t> window_offset_y;
  std::optional<std::int32_t> chrome_top_height;
  std::optional<std::int32_t> chrome_horizontal_frame;
};

struct MediaQueryResult {
  bool matches = false;
  bool valid = true;
  std::string media;
};

struct CoherenceViolation {
  std::string code;
  std::string message;
};

struct CoherenceReport {
  bool coherent = true;
  std::vector<CoherenceViolation> violations;

  [[nodiscard]] explicit operator bool() const noexcept { return coherent; }
};

[[nodiscard]] std::array<DisplayPresetId, 5> ListDisplayPresets() noexcept;
[[nodiscard]] std::string_view PresetName(DisplayPresetId preset) noexcept;
[[nodiscard]] std::string_view OrientationTypeName(
    OrientationType orientation) noexcept;

[[nodiscard]] ScreenViewportMetrics SynthesizeScreenViewport(
    DisplayPresetId preset, const SynthesisOptions& options = {});

[[nodiscard]] MediaQueryResult EvaluateMatchMedia(
    const ScreenViewportMetrics& metrics, std::string_view query);

[[nodiscard]] CoherenceReport VerifyScreenCoherence(
    const ScreenViewportMetrics& metrics);

[[nodiscard]] int ClampReportedMonitorCount(int raw_monitors) noexcept;

[[nodiscard]] bool VerifyViewportScaleCoherence(int width, int height,
                                                double dpr) noexcept;

void QuantizeLetterboxViewport(std::int32_t raw_width,
                               std::int32_t raw_height,
                               std::int32_t* out_width,
                               std::int32_t* out_height) noexcept;

[[nodiscard]] double QuantizeResizeObserverBoxPx(double raw_px) noexcept;

}  // namespace prism::screen

#endif  // PRISM_BROWSER_SCREEN_VIEWPORT_H_
