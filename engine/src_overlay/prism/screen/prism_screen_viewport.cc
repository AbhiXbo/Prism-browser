// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_screen_viewport.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::screen {
namespace {

constexpr std::int32_t kRequiredColorDepth = 24;
constexpr std::int32_t kRequiredPixelDepth = 24;
constexpr std::int32_t kMinViewportWidth = 200;
constexpr std::int32_t kMinViewportHeight = 200;
constexpr std::int32_t kLetterboxWidthStep = 200;
constexpr std::int32_t kLetterboxHeightStep = 100;
constexpr std::int32_t kLetterboxMinWidth = 200;
constexpr std::int32_t kLetterboxMinHeight = 100;
constexpr double kDprMin = 0.5;
constexpr double kDprMax = 4.0;
constexpr double kResizeObserverBoxStepPx = 0.5;
constexpr double kEpsilon = 1e-6;
constexpr std::size_t kMaxMediaQueryBytes = 65536U;

struct PresetSpec {
  DisplayPresetId id;
  PlatformClass platform;
  bool is_mobile;
  std::int32_t width;
  std::int32_t height;
  std::int32_t avail_left;
  std::int32_t avail_top;
  std::int32_t avail_width;
  std::int32_t avail_height;
  std::int32_t default_chrome_top;
  std::int32_t default_chrome_horizontal;
  double dpr;
  std::int32_t physical_width;
  std::int32_t physical_height;
  OrientationType orientation;
  std::uint16_t orientation_angle;
  PointerType pointer;
  PointerType any_pointer;
  HoverCapability hover;
  HoverCapability any_hover;
  std::int32_t max_touch_points;
  ColorGamut color_gamut;
};

constexpr PresetSpec GetPresetSpec(DisplayPresetId preset) noexcept {
  switch (preset) {
    case DisplayPresetId::kWin11Desktop1080p:
      return PresetSpec{
          .id = DisplayPresetId::kWin11Desktop1080p,
          .platform = PlatformClass::kWindows,
          .is_mobile = false,
          .width = 1920,
          .height = 1080,
          .avail_left = 0,
          .avail_top = 0,
          .avail_width = 1920,
          .avail_height = 1032,
          .default_chrome_top = 88,
          .default_chrome_horizontal = 0,
          .dpr = 1.0,
          .physical_width = 1920,
          .physical_height = 1080,
          .orientation = OrientationType::kLandscapePrimary,
          .orientation_angle = 0,
          .pointer = PointerType::kFine,
          .any_pointer = PointerType::kFine,
          .hover = HoverCapability::kHover,
          .any_hover = HoverCapability::kHover,
          .max_touch_points = 0,
          .color_gamut = ColorGamut::kSrgb,
      };
    case DisplayPresetId::kWin11Desktop1440p:
      return PresetSpec{
          .id = DisplayPresetId::kWin11Desktop1440p,
          .platform = PlatformClass::kWindows,
          .is_mobile = false,
          .width = 2560,
          .height = 1440,
          .avail_left = 0,
          .avail_top = 0,
          .avail_width = 2560,
          .avail_height = 1392,
          .default_chrome_top = 88,
          .default_chrome_horizontal = 0,
          .dpr = 1.0,
          .physical_width = 2560,
          .physical_height = 1440,
          .orientation = OrientationType::kLandscapePrimary,
          .orientation_angle = 0,
          .pointer = PointerType::kFine,
          .any_pointer = PointerType::kFine,
          .hover = HoverCapability::kHover,
          .any_hover = HoverCapability::kHover,
          .max_touch_points = 0,
          .color_gamut = ColorGamut::kSrgb,
      };
    case DisplayPresetId::kMacBookPro14Retina:
      return PresetSpec{
          .id = DisplayPresetId::kMacBookPro14Retina,
          .platform = PlatformClass::kMacOS,
          .is_mobile = false,
          .width = 1512,
          .height = 982,
          .avail_left = 0,
          .avail_top = 38,
          .avail_width = 1512,
          .avail_height = 880,
          .default_chrome_top = 88,
          .default_chrome_horizontal = 0,
          .dpr = 2.0,
          .physical_width = 3024,
          .physical_height = 1964,
          .orientation = OrientationType::kLandscapePrimary,
          .orientation_angle = 0,
          .pointer = PointerType::kFine,
          .any_pointer = PointerType::kFine,
          .hover = HoverCapability::kHover,
          .any_hover = HoverCapability::kHover,
          .max_touch_points = 0,
          .color_gamut = ColorGamut::kP3,
      };
    case DisplayPresetId::kUbuntuDesktop1080p:
      return PresetSpec{
          .id = DisplayPresetId::kUbuntuDesktop1080p,
          .platform = PlatformClass::kLinux,
          .is_mobile = false,
          .width = 1920,
          .height = 1080,
          .avail_left = 68,
          .avail_top = 27,
          .avail_width = 1852,
          .avail_height = 1053,
          .default_chrome_top = 88,
          .default_chrome_horizontal = 0,
          .dpr = 1.0,
          .physical_width = 1920,
          .physical_height = 1080,
          .orientation = OrientationType::kLandscapePrimary,
          .orientation_angle = 0,
          .pointer = PointerType::kFine,
          .any_pointer = PointerType::kFine,
          .hover = HoverCapability::kHover,
          .any_hover = HoverCapability::kHover,
          .max_touch_points = 0,
          .color_gamut = ColorGamut::kSrgb,
      };
    case DisplayPresetId::kPixel9Android:
      return PresetSpec{
          .id = DisplayPresetId::kPixel9Android,
          .platform = PlatformClass::kAndroid,
          .is_mobile = true,
          .width = 412,
          .height = 915,
          .avail_left = 0,
          .avail_top = 0,
          .avail_width = 412,
          .avail_height = 915,
          .default_chrome_top = 124,
          .default_chrome_horizontal = 0,
          .dpr = 2.625,
          .physical_width = 1082,
          .physical_height = 2402,
          .orientation = OrientationType::kPortraitPrimary,
          .orientation_angle = 0,
          .pointer = PointerType::kCoarse,
          .any_pointer = PointerType::kCoarse,
          .hover = HoverCapability::kNone,
          .any_hover = HoverCapability::kNone,
          .max_touch_points = 5,
          .color_gamut = ColorGamut::kP3,
      };
  }
  return GetPresetSpec(DisplayPresetId::kWin11Desktop1080p);
}

std::string_view Trim(std::string_view s) noexcept {
  while (!s.empty() &&
         std::isspace(static_cast<unsigned char>(s.front())) != 0) {
    s.remove_prefix(1);
  }
  while (!s.empty() &&
         std::isspace(static_cast<unsigned char>(s.back())) != 0) {
    s.remove_suffix(1);
  }
  return s;
}

std::string ToLowerAscii(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    out.push_back(
        static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

bool HasBalancedParens(std::string_view s) noexcept {
  int depth = 0;
  for (char c : s) {
    if (c == '(') {
      ++depth;
    } else if (c == ')') {
      --depth;
      if (depth < 0) {
        return false;
      }
    }
  }
  return depth == 0;
}

std::vector<std::string_view> SplitTopLevel(std::string_view s, char delim) {
  std::vector<std::string_view> parts;
  int depth = 0;
  std::size_t start = 0;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '(') {
      ++depth;
    } else if (s[i] == ')') {
      if (depth > 0) {
        --depth;
      }
    } else if (s[i] == delim && depth == 0) {
      parts.push_back(Trim(s.substr(start, i - start)));
      start = i + 1;
    }
  }
  parts.push_back(Trim(s.substr(start)));
  return parts;
}

std::optional<double> ParseDouble(std::string_view s) {
  s = Trim(s);
  if (s.empty()) {
    return std::nullopt;
  }
  double value = 0.0;
  const char* begin = s.data();
  const char* end = s.data() + s.size();
  auto [ptr, ec] = std::from_chars(begin, end, value);
  if (ec != std::errc() || ptr != end || !std::isfinite(value)) {
    return std::nullopt;
  }
  return value;
}

std::optional<double> ParseCssLengthPx(std::string_view raw) {
  raw = Trim(raw);
  if (raw.empty()) {
    return std::nullopt;
  }
  if (raw == "0") {
    return 0.0;
  }
  if (raw.size() > 2 && raw.ends_with("px")) {
    return ParseDouble(raw.substr(0, raw.size() - 2));
  }
  if (raw.size() > 3 && raw.ends_with("rem")) {
    auto v = ParseDouble(raw.substr(0, raw.size() - 3));
    if (!v) return std::nullopt;
    const double scaled = *v * 16.0;
    return std::isfinite(scaled) ? std::optional<double>(scaled) : std::nullopt;
  }
  if (raw.size() > 2 && raw.ends_with("em")) {
    auto v = ParseDouble(raw.substr(0, raw.size() - 2));
    if (!v) return std::nullopt;
    const double scaled = *v * 16.0;
    return std::isfinite(scaled) ? std::optional<double>(scaled) : std::nullopt;
  }
  return std::nullopt;
}

std::optional<double> ParseResolutionDppx(std::string_view raw) {
  raw = Trim(raw);
  if (raw.empty()) {
    return std::nullopt;
  }
  if (raw.size() > 4 && raw.ends_with("dppx")) {
    auto v = ParseDouble(raw.substr(0, raw.size() - 4));
    return (v && *v >= 0.0) ? v : std::nullopt;
  }
  if (raw.size() > 4 && raw.ends_with("dpcm")) {
    auto v = ParseDouble(raw.substr(0, raw.size() - 4));
    if (!v || *v < 0.0) return std::nullopt;
    const double dppx = *v * 2.54 / 96.0;
    return std::isfinite(dppx) ? std::optional<double>(dppx) : std::nullopt;
  }
  if (raw.size() > 3 && raw.ends_with("dpi")) {
    auto v = ParseDouble(raw.substr(0, raw.size() - 3));
    if (!v || *v < 0.0) return std::nullopt;
    const double dppx = *v / 96.0;
    return std::isfinite(dppx) ? std::optional<double>(dppx) : std::nullopt;
  }
  if (raw.size() > 1 && raw.ends_with("x")) {
    auto v = ParseDouble(raw.substr(0, raw.size() - 1));
    return (v && *v >= 0.0) ? v : std::nullopt;
  }
  return std::nullopt;
}

std::optional<double> ParseRatio(std::string_view raw) {
  raw = Trim(raw);
  const std::size_t slash = raw.find('/');
  if (slash == std::string_view::npos) {
    auto v = ParseDouble(raw);
    if (!v || *v <= 0.0) {
      return std::nullopt;
    }
    return v;
  }
  auto num = ParseDouble(raw.substr(0, slash));
  auto den = ParseDouble(raw.substr(slash + 1));
  if (!num || !den || *num <= 0.0 || *den <= 0.0) {
    return std::nullopt;
  }
  const double ratio = *num / *den;
  if (!std::isfinite(ratio) || ratio <= 0.0) {
    return std::nullopt;
  }
  return ratio;
}

bool MatchesPointer(PointerType actual, std::string_view expected,
                    bool& valid) noexcept {
  if (expected == "fine") {
    return actual == PointerType::kFine;
  }
  if (expected == "coarse") {
    return actual == PointerType::kCoarse;
  }
  if (expected == "none") {
    return actual == PointerType::kNone;
  }
  valid = false;
  return false;
}

bool MatchesHover(HoverCapability actual, std::string_view expected,
                  bool& valid) noexcept {
  if (expected == "hover") {
    return actual == HoverCapability::kHover;
  }
  if (expected == "none") {
    return actual == HoverCapability::kNone;
  }
  valid = false;
  return false;
}

bool MatchesColorGamut(ColorGamut actual, std::string_view expected,
                       bool& valid) noexcept {
  if (expected == "srgb") {
    return true;
  }
  if (expected == "p3") {
    return actual == ColorGamut::kP3 || actual == ColorGamut::kRec2020;
  }
  if (expected == "rec2020") {
    return actual == ColorGamut::kRec2020;
  }
  valid = false;
  return false;
}

enum class RangeOp : std::uint8_t {
  kEqual = 0,
  kMin,
  kMax,
};

bool CompareRange(double actual, double target, RangeOp op) noexcept {
  if (!std::isfinite(actual) || !std::isfinite(target)) {
    return false;
  }
  switch (op) {
    case RangeOp::kEqual:
      return std::fabs(actual - target) <= kEpsilon;
    case RangeOp::kMin:
      return actual + kEpsilon >= target;
    case RangeOp::kMax:
      return actual - kEpsilon <= target;
  }
  return false;
}

bool EvaluateFeature(const ScreenViewportMetrics& m, std::string_view expr,
                     bool& valid) {
  expr = Trim(expr);
  if (expr.empty()) {
    valid = false;
    return false;
  }

  const std::size_t colon = expr.find(':');
  if (colon == std::string_view::npos) {
    if (expr == "color") {
      return (m.color_depth / 3) > 0;
    }
    if (expr == "hover") {
      return m.hover == HoverCapability::kHover;
    }
    if (expr == "any-hover") {
      return m.any_hover == HoverCapability::kHover;
    }
    if (expr == "pointer") {
      return m.pointer != PointerType::kNone;
    }
    if (expr == "any-pointer") {
      return m.any_pointer != PointerType::kNone;
    }
    if (expr == "prefers-reduced-motion") {
      return m.reduced_motion == ReducedMotion::kReduce;
    }
    if (expr == "prefers-color-scheme") {
      return true;
    }
    if (expr == "width") {
      return m.inner_width > 0;
    }
    if (expr == "device-width") {
      return m.width > 0;
    }
    if (expr == "height") {
      return m.inner_height > 0;
    }
    if (expr == "device-height") {
      return m.height > 0;
    }
    valid = false;
    return false;
  }

  const std::string_view feature = Trim(expr.substr(0, colon));
  const std::string_view value = Trim(expr.substr(colon + 1));
  if (feature.empty() || value.empty()) {
    valid = false;
    return false;
  }

  if (feature == "pointer") {
    return MatchesPointer(m.pointer, value, valid);
  }
  if (feature == "any-pointer") {
    return MatchesPointer(m.any_pointer, value, valid);
  }
  if (feature == "hover") {
    return MatchesHover(m.hover, value, valid);
  }
  if (feature == "any-hover") {
    return MatchesHover(m.any_hover, value, valid);
  }
  if (feature == "prefers-color-scheme") {
    if (value == "light") {
      return m.color_scheme == ColorScheme::kLight;
    }
    if (value == "dark") {
      return m.color_scheme == ColorScheme::kDark;
    }
    valid = false;
    return false;
  }
  if (feature == "prefers-reduced-motion") {
    if (value == "no-preference") {
      return m.reduced_motion == ReducedMotion::kNoPreference;
    }
    if (value == "reduce") {
      return m.reduced_motion == ReducedMotion::kReduce;
    }
    valid = false;
    return false;
  }
  if (feature == "orientation") {
    const bool is_landscape = m.inner_width >= m.inner_height;
    if (value == "landscape") {
      return is_landscape;
    }
    if (value == "portrait") {
      return !is_landscape;
    }
    valid = false;
    return false;
  }
  if (feature == "color-gamut") {
    return MatchesColorGamut(m.color_gamut, value, valid);
  }
  if (feature == "display-mode") {
    if (value == "browser") {
      return m.display_mode == DisplayMode::kBrowser;
    }
    if (value == "standalone") {
      return m.display_mode == DisplayMode::kStandalone;
    }
    if (value == "minimal-ui") {
      return m.display_mode == DisplayMode::kMinimalUi;
    }
    if (value == "fullscreen") {
      return m.display_mode == DisplayMode::kFullscreen;
    }
    valid = false;
    return false;
  }

  RangeOp op = RangeOp::kEqual;
  std::string_view base = feature;
  if (feature == "-webkit-min-device-pixel-ratio") {
    op = RangeOp::kMin;
    base = "-webkit-device-pixel-ratio";
  } else if (feature == "-webkit-max-device-pixel-ratio") {
    op = RangeOp::kMax;
    base = "-webkit-device-pixel-ratio";
  } else if (feature.starts_with("min-")) {
    op = RangeOp::kMin;
    base = feature.substr(4);
  } else if (feature.starts_with("max-")) {
    op = RangeOp::kMax;
    base = feature.substr(4);
  }

  if (base == "width") {
    auto px = ParseCssLengthPx(value);
    if (!px) {
      valid = false;
      return false;
    }
    return CompareRange(static_cast<double>(m.inner_width), *px, op);
  }
  if (base == "height") {
    auto px = ParseCssLengthPx(value);
    if (!px) {
      valid = false;
      return false;
    }
    return CompareRange(static_cast<double>(m.inner_height), *px, op);
  }
  if (base == "device-width") {
    auto px = ParseCssLengthPx(value);
    if (!px) {
      valid = false;
      return false;
    }
    return CompareRange(static_cast<double>(m.width), *px, op);
  }
  if (base == "device-height") {
    auto px = ParseCssLengthPx(value);
    if (!px) {
      valid = false;
      return false;
    }
    return CompareRange(static_cast<double>(m.height), *px, op);
  }
  if (base == "resolution") {
    auto dppx = ParseResolutionDppx(value);
    if (!dppx) {
      valid = false;
      return false;
    }
    return CompareRange(m.device_pixel_ratio, *dppx, op);
  }
  if (base == "-webkit-device-pixel-ratio") {
    auto dpr = ParseDouble(value);
    if (!dpr || *dpr < 0.0) {
      valid = false;
      return false;
    }
    return CompareRange(m.device_pixel_ratio, *dpr, op);
  }
  if (base == "aspect-ratio") {
    auto ratio = ParseRatio(value);
    if (!ratio || m.inner_width <= 0 || m.inner_height <= 0) {
      valid = false;
      return false;
    }
    const double actual =
        static_cast<double>(m.inner_width) / static_cast<double>(m.inner_height);
    return CompareRange(actual, *ratio, op);
  }
  if (base == "device-aspect-ratio") {
    auto ratio = ParseRatio(value);
    if (!ratio || m.width <= 0 || m.height <= 0) {
      valid = false;
      return false;
    }
    const double actual =
        static_cast<double>(m.width) / static_cast<double>(m.height);
    return CompareRange(actual, *ratio, op);
  }
  if (base == "color") {
    auto bits = ParseDouble(value);
    if (!bits || *bits < 0.0) {
      valid = false;
      return false;
    }
    const double bits_per_component = static_cast<double>(m.color_depth) / 3.0;
    return CompareRange(bits_per_component, *bits, op);
  }

  valid = false;
  return false;
}

std::vector<std::string_view> SplitByAnd(std::string_view q) {
  std::vector<std::string_view> parts;
  int depth = 0;
  std::size_t start = 0;
  for (std::size_t i = 0; i < q.size(); ++i) {
    if (q[i] == '(') {
      ++depth;
    } else if (q[i] == ')') {
      if (depth > 0) {
        --depth;
      }
    } else if (depth == 0 && i + 3 <= q.size() && q.substr(i, 3) == "and") {
      const bool left_ok =
          (i > 0) &&
          (std::isspace(static_cast<unsigned char>(q[i - 1])) != 0 ||
           q[i - 1] == ')');
      const bool right_ok =
          (i + 3 < q.size()) &&
          (std::isspace(static_cast<unsigned char>(q[i + 3])) != 0 ||
           q[i + 3] == '(');
      if (left_ok && right_ok) {
        parts.push_back(Trim(q.substr(start, i - start)));
        i += 2;
        start = i + 1;
      }
    }
  }
  parts.push_back(Trim(q.substr(start)));
  return parts;
}

bool EvaluateSingleMediaQuery(const ScreenViewportMetrics& m,
                              std::string_view query, bool& valid) {
  query = Trim(query);
  if (query.empty() || !HasBalancedParens(query)) {
    valid = false;
    return false;
  }

  bool negate = false;
  if (query.starts_with("not ") || query.starts_with("not(")) {
    negate = true;
    query = Trim(query.substr(3));
  } else if (query.starts_with("only ")) {
    query = Trim(query.substr(4));
  }

  const auto clauses = SplitByAnd(query);
  if (clauses.empty()) {
    valid = false;
    return false;
  }

  bool all_match = true;
  for (std::size_t idx = 0; idx < clauses.size(); ++idx) {
    const std::string_view clause = clauses[idx];
    if (clause.empty()) {
      valid = false;
      return false;
    }

    if (clause.size() >= 2U && clause.front() == '(' && clause.back() == ')') {
      const std::string_view inner = clause.substr(1, clause.size() - 2);
      if (!EvaluateFeature(m, inner, valid)) {
        all_match = false;
      }
      if (!valid) {
        return false;
      }
    } else if (idx == 0) {
      if (clause == "all" || clause == "screen") {
      } else if (clause == "print" || clause == "speech") {
        all_match = false;
      } else {
        valid = false;
        return false;
      }
    } else {
      valid = false;
      return false;
    }
  }

  return negate ? !all_match : all_match;
}

void AddViolation(CoherenceReport& report, std::string code,
                  std::string message) {
  report.coherent = false;
  report.violations.push_back(
      CoherenceViolation{std::move(code), std::move(message)});
}

}  // namespace

std::array<DisplayPresetId, 5> ListDisplayPresets() noexcept {
  return {
      DisplayPresetId::kWin11Desktop1080p,
      DisplayPresetId::kWin11Desktop1440p,
      DisplayPresetId::kMacBookPro14Retina,
      DisplayPresetId::kUbuntuDesktop1080p,
      DisplayPresetId::kPixel9Android,
  };
}

std::string_view PresetName(DisplayPresetId preset) noexcept {
  switch (preset) {
    case DisplayPresetId::kWin11Desktop1080p:
      return "win11-desktop-1920x1080";
    case DisplayPresetId::kWin11Desktop1440p:
      return "win11-desktop-2560x1440";
    case DisplayPresetId::kMacBookPro14Retina:
      return "macos-mbp14-retina-1512x982-dpr2";
    case DisplayPresetId::kUbuntuDesktop1080p:
      return "ubuntu-desktop-1920x1080";
    case DisplayPresetId::kPixel9Android:
      return "android-pixel9-412x915-dpr2.625";
  }
  return "unknown";
}

std::string_view OrientationTypeName(OrientationType orientation) noexcept {
  switch (orientation) {
    case OrientationType::kLandscapePrimary:
      return "landscape-primary";
    case OrientationType::kLandscapeSecondary:
      return "landscape-secondary";
    case OrientationType::kPortraitPrimary:
      return "portrait-primary";
    case OrientationType::kPortraitSecondary:
      return "portrait-secondary";
  }
  return "landscape-primary";
}

ScreenViewportMetrics SynthesizeScreenViewport(DisplayPresetId preset,
                                               const SynthesisOptions& options) {
  const PresetSpec spec = GetPresetSpec(preset);
  ScreenViewportMetrics m;
  m.preset = spec.id;
  m.platform = spec.platform;
  m.is_mobile = spec.is_mobile;

  m.width = spec.width;
  m.height = spec.height;
  m.avail_left = spec.avail_left;
  m.avail_top = spec.avail_top;
  m.avail_width = spec.avail_width;
  m.avail_height = spec.avail_height;
  m.color_depth = kRequiredColorDepth;
  m.pixel_depth = kRequiredPixelDepth;

  const std::int32_t max_chrome_top = std::max<std::int32_t>(0, m.avail_height - 1);
  const std::int32_t max_chrome_horiz = std::max<std::int32_t>(0, m.avail_width - 1);
  const std::int32_t chrome_top = std::clamp<std::int32_t>(
      options.chrome_top_height.value_or(spec.default_chrome_top),
      0,
      max_chrome_top);
  const std::int32_t chrome_horiz = std::clamp<std::int32_t>(
      options.chrome_horizontal_frame.value_or(spec.default_chrome_horizontal),
      0,
      max_chrome_horiz);

  if (spec.is_mobile) {
    m.outer_width = m.avail_width;
    m.outer_height = m.avail_height;
    m.screen_x = m.avail_left;
    m.screen_y = m.avail_top;
  } else {
    const std::int32_t min_outer_w = static_cast<std::int32_t>(std::min<std::int64_t>(
        m.avail_width,
        static_cast<std::int64_t>(kMinViewportWidth) + chrome_horiz));
    const std::int32_t min_outer_h = static_cast<std::int32_t>(std::min<std::int64_t>(
        m.avail_height,
        static_cast<std::int64_t>(kMinViewportHeight) + chrome_top));
    m.outer_width = std::clamp(options.target_outer_width.value_or(m.avail_width),
                               min_outer_w, m.avail_width);
    m.outer_height = std::clamp(options.target_outer_height.value_or(m.avail_height),
                                min_outer_h, m.avail_height);
    const std::int32_t max_off_x = std::max<std::int32_t>(0, m.avail_width - m.outer_width);
    const std::int32_t max_off_y = std::max<std::int32_t>(0, m.avail_height - m.outer_height);
    m.screen_x = m.avail_left + std::clamp(options.window_offset_x.value_or(0), 0, max_off_x);
    m.screen_y = m.avail_top + std::clamp(options.window_offset_y.value_or(0), 0, max_off_y);
  }

  m.inner_width = std::max<std::int32_t>(1, m.outer_width - chrome_horiz);
  m.inner_height = std::max<std::int32_t>(1, m.outer_height - chrome_top);
  m.visual_viewport_width = static_cast<double>(m.inner_width);
  m.visual_viewport_height = static_cast<double>(m.inner_height);
  m.visual_viewport_scale = 1.0;

  m.device_pixel_ratio = spec.dpr;
  m.physical_width = spec.physical_width;
  m.physical_height = spec.physical_height;

  m.orientation = spec.orientation;
  m.orientation_angle = spec.orientation_angle;
  m.pointer = spec.pointer;
  m.any_pointer = spec.any_pointer;
  m.hover = spec.hover;
  m.any_hover = spec.any_hover;
  m.max_touch_points = spec.max_touch_points;

  m.color_scheme = options.color_scheme;
  m.reduced_motion = options.reduced_motion;
  m.color_gamut = spec.color_gamut;
  m.display_mode = options.display_mode;
  return m;
}

MediaQueryResult EvaluateMatchMedia(const ScreenViewportMetrics& metrics,
                                    std::string_view query) {
  MediaQueryResult result;
  const std::string_view trimmed = Trim(query);
  if (trimmed.size() > kMaxMediaQueryBytes) {
    result.valid = false;
    result.matches = false;
    return result;
  }
  result.media = std::string(trimmed);
  const std::string lower = ToLowerAscii(result.media);
  if (lower.empty()) {
    result.valid = true;
    result.matches = true;
    return result;
  }

  const auto items = SplitTopLevel(lower, ',');
  bool any_match = false;
  bool all_valid = true;
  for (const std::string_view item : items) {
    bool item_valid = true;
    const bool matched = EvaluateSingleMediaQuery(metrics, item, item_valid);
    if (!item_valid) {
      all_valid = false;
    } else if (matched) {
      any_match = true;
    }
  }
  result.valid = all_valid;
  result.matches = any_match;
  return result;
}

CoherenceReport VerifyScreenCoherence(const ScreenViewportMetrics& m) {
  CoherenceReport report;

  if (m.width <= 0 || m.height <= 0) {
    AddViolation(report, "NON_POSITIVE_SCREEN", "Screen dimensions must be positive.");
  }
  if (m.avail_left < 0 || m.avail_width <= 0 ||
      static_cast<std::int64_t>(m.avail_left) + m.avail_width > m.width) {
    AddViolation(report, "AVAIL_WIDTH_BOUNDS", "availWidth must satisfy 0 < availWidth <= width.");
  }
  if (m.avail_top < 0 || m.avail_height <= 0 ||
      static_cast<std::int64_t>(m.avail_top) + m.avail_height > m.height) {
    AddViolation(report, "AVAIL_HEIGHT_BOUNDS", "availHeight must satisfy 0 < availHeight <= height.");
  }
  if (!m.is_mobile && m.avail_height >= m.height) {
    AddViolation(report, "DESKTOP_TASKBAR_INSET",
                 "Desktop profiles must satisfy availHeight < height (OS taskbar/menu inset).");
  }
  if (m.outer_width <= 0 || m.outer_width > m.avail_width) {
    AddViolation(report, "OUTER_WIDTH_BOUNDS", "outerWidth must satisfy 0 < outerWidth <= availWidth.");
  }
  if (m.outer_height <= 0 || m.outer_height > m.avail_height) {
    AddViolation(report, "OUTER_HEIGHT_BOUNDS", "outerHeight must satisfy 0 < outerHeight <= availHeight.");
  }
  if (m.inner_width <= 0 || m.inner_width > m.outer_width) {
    AddViolation(report, "INNER_WIDTH_BOUNDS", "innerWidth must satisfy 0 < innerWidth <= outerWidth.");
  }
  if (m.inner_height <= 0 || m.inner_height > m.outer_height) {
    AddViolation(report, "INNER_HEIGHT_BOUNDS", "innerHeight must satisfy 0 < innerHeight <= outerHeight.");
  }
  if (!std::isfinite(m.visual_viewport_width) || m.visual_viewport_width <= 0.0 ||
      !std::isfinite(m.visual_viewport_height) || m.visual_viewport_height <= 0.0 ||
      !std::isfinite(m.visual_viewport_scale) || m.visual_viewport_scale <= 0.0) {
    AddViolation(report, "VISUAL_VIEWPORT_BOUNDS",
                 "visualViewport dimensions and scale must be finite and positive.");
  }
  if (m.physical_width <= 0 || m.physical_height <= 0) {
    AddViolation(report, "PHYSICAL_DIMENSION_BOUNDS",
                 "Physical screen dimensions must be positive.");
  }
  if (m.color_depth != kRequiredColorDepth || m.pixel_depth != kRequiredPixelDepth) {
    AddViolation(report, "COLOR_DEPTH_MISMATCH",
                 "colorDepth and pixelDepth must both equal 24.");
  }
  if (!std::isfinite(m.device_pixel_ratio) ||
      m.device_pixel_ratio < kDprMin || m.device_pixel_ratio > kDprMax) {
    AddViolation(report, "DPR_RANGE", "devicePixelRatio out of realistic bounds [0.5, 4.0].");
  }
  if (m.is_mobile) {
    if (m.pointer != PointerType::kCoarse || m.hover != HoverCapability::kNone) {
      AddViolation(report, "MOBILE_INPUT_MISMATCH",
                   "Mobile profiles must expose pointer=coarse and hover=none.");
    }
    if (m.max_touch_points <= 0) {
      AddViolation(report, "MOBILE_TOUCH_POINTS",
                   "Mobile profiles must expose maxTouchPoints > 0.");
    }
  } else {
    if (m.pointer != PointerType::kFine || m.hover != HoverCapability::kHover) {
      AddViolation(report, "DESKTOP_INPUT_MISMATCH",
                   "Desktop profiles must expose pointer=fine and hover=hover.");
    }
  }

  return report;
}

int ClampReportedMonitorCount(int raw_monitors) noexcept {
  (void)raw_monitors;
  return 1;
}

bool VerifyViewportScaleCoherence(int width, int height, double dpr) noexcept {
  if (width <= 0 || height <= 0) {
    return false;
  }
  if (!std::isfinite(dpr) || dpr < kDprMin || dpr > kDprMax) {
    return false;
  }
  const double scaled_width = static_cast<double>(width) * dpr;
  const double scaled_height = static_cast<double>(height) * dpr;
  return std::isfinite(scaled_width) && std::isfinite(scaled_height) &&
         scaled_width > 0.0 && scaled_height > 0.0;
}

void QuantizeLetterboxViewport(std::int32_t raw_width,
                               std::int32_t raw_height,
                               std::int32_t* out_width,
                               std::int32_t* out_height) noexcept {
  const std::int32_t clamped_width = (std::max)(raw_width, kLetterboxMinWidth);
  const std::int32_t clamped_height = (std::max)(raw_height, kLetterboxMinHeight);

  const std::int32_t quantized_width =
      (clamped_width / kLetterboxWidthStep) * kLetterboxWidthStep;
  const std::int32_t quantized_height =
      (clamped_height / kLetterboxHeightStep) * kLetterboxHeightStep;

  if (out_width != nullptr) {
    *out_width = quantized_width;
  }
  if (out_height != nullptr) {
    *out_height = quantized_height;
  }
}

double QuantizeResizeObserverBoxPx(double raw_px) noexcept {
  if (!std::isfinite(raw_px) || raw_px <= 0.0) {
    return 0.0;
  }
  const double scaled = raw_px / kResizeObserverBoxStepPx;
  if (!std::isfinite(scaled)) {
    return raw_px;
  }
  const double quantized = std::round(scaled) * kResizeObserverBoxStepPx;
  if (!std::isfinite(quantized) || quantized <= 0.0) {
    return 0.0;
  }
  return quantized;
}

}  // namespace prism::screen
