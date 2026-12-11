// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright 2026 Prism Browser Authors. All rights reserved.
// Prism Browser v16.0.0 (Wave 13) — Standalone Keyboard Layout, CSS Media
// Query Coherence, and CSS System Color/Font Synthesis Module.

#ifndef PRISM_KEYBOARD_CSS_PRISM_KEYBOARD_CSS_COLOR_H_
#define PRISM_KEYBOARD_CSS_PRISM_KEYBOARD_CSS_COLOR_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace prism::keyboard_css {

enum class TargetOS : std::uint8_t {
  kWindows = 0,
  kMacOS = 1,
  kLinux = 2,
};

enum class KeyboardLayout : std::uint8_t {
  kQwerty = 0,
  kAzerty = 1,
  kQwertz = 2,
  kJis = 3,
};

enum class ColorScheme : std::uint8_t {
  kLight = 0,
  kDark = 1,
};

enum class ColorGamut : std::uint8_t {
  kSrgb = 0,
  kP3 = 1,
  kRec2020 = 2,
};

enum class DynamicRange : std::uint8_t {
  kStandard = 0,
  kHigh = 1,
};

enum class PointerType : std::uint8_t {
  kNone = 0,
  kCoarse = 1,
  kFine = 2,
};

enum class HoverType : std::uint8_t {
  kNone = 0,
  kHover = 1,
};

inline constexpr std::uint8_t kPointerMaskNone = 0U;
inline constexpr std::uint8_t kPointerMaskCoarse = 1U << 0U;
inline constexpr std::uint8_t kPointerMaskFine = 1U << 1U;
inline constexpr std::uint8_t kHoverMaskNone = 1U << 0U;
inline constexpr std::uint8_t kHoverMaskHover = 1U << 1U;

enum class CssSystemColorKeyword : std::uint8_t {
  kCanvas = 0,
  kCanvasText,
  kLinkText,
  kVisitedText,
  kActiveText,
  kButtonFace,
  kButtonText,
  kButtonBorder,
  kField,
  kFieldText,
  kHighlight,
  kHighlightText,
  kSelectedItem,
  kSelectedItemText,
  kMark,
  kMarkText,
  kGrayText,
};

enum class CssSystemFontKeyword : std::uint8_t {
  kCaption = 0,
  kIcon,
  kMenu,
  kMessageBox,
  kSmallCaption,
  kStatusBar,
};

struct RgbaColor {
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;
  std::uint8_t a = 255;

  [[nodiscard]] static constexpr RgbaColor FromRgb(std::uint8_t red,
                                                   std::uint8_t green,
                                                   std::uint8_t blue) noexcept {
    return RgbaColor{red, green, blue, 255};
  }

  [[nodiscard]] static constexpr RgbaColor FromRgba(
      std::uint8_t red,
      std::uint8_t green,
      std::uint8_t blue,
      std::uint8_t alpha) noexcept {
    return RgbaColor{red, green, blue, alpha};
  }

  [[nodiscard]] static constexpr RgbaColor FromArgb32(
      std::uint32_t argb) noexcept {
    return RgbaColor{
        static_cast<std::uint8_t>((argb >> 16U) & 0xFFU),
        static_cast<std::uint8_t>((argb >> 8U) & 0xFFU),
        static_cast<std::uint8_t>(argb & 0xFFU),
        static_cast<std::uint8_t>((argb >> 24U) & 0xFFU),
    };
  }

  [[nodiscard]] constexpr std::uint32_t ToArgb32() const noexcept {
    return (static_cast<std::uint32_t>(a) << 24U) |
           (static_cast<std::uint32_t>(r) << 16U) |
           (static_cast<std::uint32_t>(g) << 8U) |
           static_cast<std::uint32_t>(b);
  }

  [[nodiscard]] std::string ToCssString() const;
  [[nodiscard]] friend constexpr bool operator==(const RgbaColor&,
                                                 const RgbaColor&) = default;
};

struct CssSystemFont {
  std::string family;
  float size_px = 16.0F;
  std::uint16_t weight = 400;
  bool italic = false;

  [[nodiscard]] std::string ToCssFontShorthand() const;
  [[nodiscard]] friend bool operator==(const CssSystemFont&,
                                       const CssSystemFont&) = default;
};

struct ColorSpaceDescriptor {
  std::string_view primary_id;
  std::string_view transfer_id;
  bool is_hdr = false;
  float hdr_max_luminance_relative = 1.0F;
  int color_depth_bits = 24;
  [[nodiscard]] friend constexpr bool operator==(
      const ColorSpaceDescriptor&,
      const ColorSpaceDescriptor&) = default;
};

struct MediaQueryProfile {
  ColorScheme color_scheme = ColorScheme::kLight;
  ColorGamut color_gamut = ColorGamut::kSrgb;
  DynamicRange dynamic_range = DynamicRange::kStandard;
  PointerType primary_pointer = PointerType::kFine;
  std::uint8_t available_pointers = kPointerMaskFine;
  HoverType primary_hover = HoverType::kHover;
  std::uint8_t available_hovers = kHoverMaskHover;
  ColorSpaceDescriptor color_space{"BT709", "SRGB", false, 1.0F, 24};
  [[nodiscard]] friend constexpr bool operator==(
      const MediaQueryProfile&,
      const MediaQueryProfile&) = default;
};

struct CssSystemPalette {
  RgbaColor canvas{};
  RgbaColor canvas_text{};
  RgbaColor link_text{};
  RgbaColor visited_text{};
  RgbaColor active_text{};
  RgbaColor button_face{};
  RgbaColor button_text{};
  RgbaColor button_border{};
  RgbaColor field{};
  RgbaColor field_text{};
  RgbaColor highlight{};
  RgbaColor highlight_raw{};
  RgbaColor highlight_text{};
  RgbaColor selected_item{};
  RgbaColor selected_item_text{};
  RgbaColor mark{};
  RgbaColor mark_text{};
  RgbaColor gray_text{};

  [[nodiscard]] RgbaColor Get(CssSystemColorKeyword keyword) const noexcept;
  [[nodiscard]] friend constexpr bool operator==(
      const CssSystemPalette&,
      const CssSystemPalette&) = default;
};

struct CssSystemFontTable {
  CssSystemFont caption;
  CssSystemFont icon;
  CssSystemFont menu;
  CssSystemFont message_box;
  CssSystemFont small_caption;
  CssSystemFont status_bar;
  std::string system_ui_family;
  std::string standard_family;
  std::string serif_family;
  std::string sans_serif_family;
  std::string monospace_family;

  [[nodiscard]] const CssSystemFont& Get(
      CssSystemFontKeyword keyword) const noexcept;
  [[nodiscard]] friend bool operator==(const CssSystemFontTable&,
                                       const CssSystemFontTable&) = default;
};

struct ProfileConfig {
  TargetOS os = TargetOS::kWindows;
  std::string locale = "en-US";
  std::uint64_t seed = 0;
  std::optional<KeyboardLayout> layout_override;
  std::map<std::string, std::string> layout_map_override;
  std::optional<ColorScheme> color_scheme;
  std::optional<ColorGamut> color_gamut;
  std::optional<DynamicRange> dynamic_range;
  std::optional<PointerType> primary_pointer;
  std::optional<HoverType> primary_hover;
  bool has_secondary_touch = false;
  std::optional<std::uint32_t> highlight_argb_override;
  std::optional<std::uint32_t> highlight_text_argb_override;
  std::map<std::string, CssSystemFont> system_font_overrides;
};

struct SynthesizedProfile {
  TargetOS os = TargetOS::kWindows;
  std::string locale;
  KeyboardLayout layout = KeyboardLayout::kQwerty;
  std::map<std::string, std::string> keyboard_layout_map;
  MediaQueryProfile media_queries;
  CssSystemPalette system_palette;
  CssSystemFontTable system_fonts;
};

[[nodiscard]] RgbaColor BlendWithWhite(RgbaColor color) noexcept;
[[nodiscard]] KeyboardLayout ResolveKeyboardLayout(
    std::string_view locale,
    std::optional<KeyboardLayout> explicit_layout = std::nullopt) noexcept;
[[nodiscard]] std::map<std::string, std::string> SynthesizeKeyboardLayoutMap(
    TargetOS os,
    KeyboardLayout layout);
[[nodiscard]] MediaQueryProfile SynthesizeMediaQueries(
    const ProfileConfig& config) noexcept;
[[nodiscard]] CssSystemPalette SynthesizeSystemPalette(
    const ProfileConfig& config,
    ColorScheme effective_scheme) noexcept;
[[nodiscard]] CssSystemFontTable SynthesizeSystemFonts(
    const ProfileConfig& config);
[[nodiscard]] bool MatchMediaFeature(const MediaQueryProfile& profile,
                                     std::string_view feature,
                                     std::string_view value) noexcept;
[[nodiscard]] std::optional<bool> EvaluateMediaQuery(
    const MediaQueryProfile& profile,
    std::string_view query) noexcept;
[[nodiscard]] bool VerifyDynamicRangeMediaCoherence(
    const std::string& os_family,
    const std::string& dynamic_range) noexcept;

class KeyboardCssColorSynthesizer {
 public:
  explicit KeyboardCssColorSynthesizer(ProfileConfig config);

  [[nodiscard]] const SynthesizedProfile& profile() const noexcept {
    return profile_;
  }
  [[nodiscard]] const std::map<std::string, std::string>&
  GetKeyboardLayoutMap() const noexcept {
    return profile_.keyboard_layout_map;
  }
  [[nodiscard]] std::optional<std::string_view> LookupKey(
      std::string_view code) const;
  [[nodiscard]] bool MatchMediaFeature(std::string_view feature,
                                       std::string_view value) const noexcept;
  [[nodiscard]] std::optional<bool> EvaluateMediaQuery(
      std::string_view query) const noexcept;
  [[nodiscard]] RgbaColor ResolveSystemColor(
      CssSystemColorKeyword keyword) const noexcept;
  [[nodiscard]] const CssSystemFont& ResolveSystemFont(
      CssSystemFontKeyword keyword) const noexcept;
  [[nodiscard]] std::string_view ResolveSystemUiFont() const noexcept {
    return profile_.system_fonts.system_ui_family;
  }

 private:
  SynthesizedProfile profile_;
};

}  // namespace prism::keyboard_css

#endif  // PRISM_KEYBOARD_CSS_PRISM_KEYBOARD_CSS_COLOR_H_
