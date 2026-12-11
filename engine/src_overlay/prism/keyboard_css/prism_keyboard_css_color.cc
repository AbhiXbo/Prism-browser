// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright 2026 Prism Browser Authors. All rights reserved.
// Prism Browser v16.0.0 (Wave 13) — Standalone Keyboard Layout, CSS Media
// Query Coherence, and CSS System Color/Font Synthesis Module.

#include "prism_keyboard_css_color.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

namespace prism::keyboard_css {

namespace {

constexpr char AsciiToLower(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

constexpr bool AsciiEqualsIgnoreCase(std::string_view a,
                                     std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (AsciiToLower(a[i]) != AsciiToLower(b[i])) return false;
  }
  return true;
}

constexpr std::string_view TrimAsciiWhitespace(std::string_view sv) noexcept {
  auto is_sp = [](char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
  };
  while (!sv.empty() && is_sp(sv.front())) sv.remove_prefix(1);
  while (!sv.empty() && is_sp(sv.back())) sv.remove_suffix(1);
  return sv;
}

struct ParsedLocaleView {
  std::string_view language;
  std::string_view region;
};

constexpr ParsedLocaleView ParseBcp47Locale(std::string_view locale) noexcept {
  ParsedLocaleView out{};
  locale = TrimAsciiWhitespace(locale);
  const std::size_t cut = locale.find_first_of(".@");
  if (cut != std::string_view::npos) locale = locale.substr(0, cut);
  std::size_t pos = 0;
  std::size_t idx = 0;
  while (pos < locale.size()) {
    const std::size_t sep = locale.find_first_of("-_", pos);
    const std::string_view tok =
        (sep == std::string_view::npos) ? locale.substr(pos) : locale.substr(pos, sep - pos);
    if (!tok.empty()) {
      if (idx == 0) out.language = tok;
      else if (tok.size() == 2 && out.region.empty()) out.region = tok;
      ++idx;
    }
    if (sep == std::string_view::npos) break;
    pos = sep + 1;
  }
  return out;
}

std::string FormatAlphaDecimal(std::uint8_t alpha) {
  char buf[32] = {};
  const int w = std::snprintf(buf, sizeof(buf), "%.3f", static_cast<double>(alpha) / 255.0);
  if (w <= 0) return "0";
  const std::size_t len =
      std::min<std::size_t>(static_cast<std::size_t>(w), sizeof(buf) - 1U);
  std::string s(buf, len);
  while (s.size() > 1 && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s;
}

void PopulateBaseAsciiLettersAndDigits(std::map<std::string, std::string>& m) {
  for (char c = 'a'; c <= 'z'; ++c) {
    std::string code = "Key";
    code.push_back(static_cast<char>(c - 'a' + 'A'));
    m.emplace(std::move(code), std::string(1, c));
  }
  for (char c = '0'; c <= '9'; ++c) {
    std::string code = "Digit";
    code.push_back(c);
    m.emplace(std::move(code), std::string(1, c));
  }
}

ColorSpaceDescriptor DeriveColorSpaceDescriptor(ColorGamut gamut,
                                                DynamicRange range) noexcept {
  const bool hdr = (range == DynamicRange::kHigh);
  if (hdr && gamut == ColorGamut::kRec2020) return {"BT2020", "PQ", true, 4.99F, 30};
  if (hdr) return {"P3", "SRGB_HDR", true, 4.99F, 30};
  if (gamut == ColorGamut::kRec2020) return {"BT2020", "SRGB", false, 1.0F, 30};
  if (gamut == ColorGamut::kP3) return {"P3", "SRGB", false, 1.0F, 24};
  return {"BT709", "SRGB", false, 1.0F, 24};
}

CssSystemPalette BuildChromiumDefaultPalette(ColorScheme scheme) noexcept {
  CssSystemPalette p{};
  if (scheme == ColorScheme::kDark) {
    p.canvas = RgbaColor::FromRgb(0x12, 0x12, 0x12);
    p.canvas_text = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
    p.link_text = RgbaColor::FromRgb(0x9E, 0x9E, 0xFF);
    p.visited_text = RgbaColor::FromRgb(0xD0, 0xAD, 0xF0);
    p.active_text = RgbaColor::FromRgb(0xFF, 0x9E, 0x9E);
    p.button_face = RgbaColor::FromRgb(0x6B, 0x6B, 0x6B);
    p.button_text = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
    p.button_border = RgbaColor::FromRgb(0x6B, 0x6B, 0x6B);
    p.field = RgbaColor::FromRgb(0x12, 0x12, 0x12);
    p.field_text = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
    p.highlight_raw = RgbaColor::FromRgb(0x19, 0x67, 0xD2);
    p.highlight_text = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
    p.mark = RgbaColor::FromRgb(0xFF, 0xFF, 0x00);
    p.mark_text = RgbaColor::FromRgb(0x00, 0x00, 0x00);
    p.gray_text = RgbaColor::FromRgb(0x80, 0x80, 0x80);
  } else {
    p.canvas = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
    p.canvas_text = RgbaColor::FromRgb(0x00, 0x00, 0x00);
    p.link_text = RgbaColor::FromRgb(0x00, 0x00, 0xEE);
    p.visited_text = RgbaColor::FromRgb(0x55, 0x1A, 0x8B);
    p.active_text = RgbaColor::FromRgb(0xFF, 0x00, 0x00);
    p.button_face = RgbaColor::FromRgb(0xEF, 0xEF, 0xEF);
    p.button_text = RgbaColor::FromRgb(0x00, 0x00, 0x00);
    p.button_border = RgbaColor::FromRgb(0x76, 0x76, 0x76);
    p.field = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
    p.field_text = RgbaColor::FromRgb(0x00, 0x00, 0x00);
    p.highlight_raw = RgbaColor::FromRgb(0x19, 0x67, 0xD2);
    p.highlight_text = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
    p.mark = RgbaColor::FromRgb(0xFF, 0xFF, 0x00);
    p.mark_text = RgbaColor::FromRgb(0x00, 0x00, 0x00);
    p.gray_text = RgbaColor::FromRgb(0x80, 0x80, 0x80);
  }
  p.selected_item = p.highlight_raw;
  p.selected_item_text = p.highlight_text;
  p.highlight = p.highlight_raw;
  return p;
}

}  // namespace

std::string RgbaColor::ToCssString() const {
  if (a == 255) {
    return "rgb(" + std::to_string(r) + ", " + std::to_string(g) + ", " +
           std::to_string(b) + ")";
  }
  return "rgba(" + std::to_string(r) + ", " + std::to_string(g) + ", " +
         std::to_string(b) + ", " + FormatAlphaDecimal(a) + ")";
}

std::string CssSystemFont::ToCssFontShorthand() const {
  std::string out;
  if (italic) out += "italic ";
  if (weight != 400) out += std::to_string(weight) + " ";
  const float safe_size_px =
      std::isfinite(size_px) ? std::clamp(size_px, 0.0F, 10000.0F) : 16.0F;
  out += std::to_string(static_cast<int>(std::round(safe_size_px))) + "px ";
  if (family.find(' ') != std::string::npos) {
    out += "\"" + family + "\"";
  } else {
    out += family;
  }
  return out;
}

RgbaColor CssSystemPalette::Get(CssSystemColorKeyword keyword) const noexcept {
  switch (keyword) {
    case CssSystemColorKeyword::kCanvas: return canvas;
    case CssSystemColorKeyword::kCanvasText: return canvas_text;
    case CssSystemColorKeyword::kLinkText: return link_text;
    case CssSystemColorKeyword::kVisitedText: return visited_text;
    case CssSystemColorKeyword::kActiveText: return active_text;
    case CssSystemColorKeyword::kButtonFace: return button_face;
    case CssSystemColorKeyword::kButtonText: return button_text;
    case CssSystemColorKeyword::kButtonBorder: return button_border;
    case CssSystemColorKeyword::kField: return field;
    case CssSystemColorKeyword::kFieldText: return field_text;
    case CssSystemColorKeyword::kHighlight: return highlight;
    case CssSystemColorKeyword::kHighlightText: return highlight_text;
    case CssSystemColorKeyword::kSelectedItem: return selected_item;
    case CssSystemColorKeyword::kSelectedItemText: return selected_item_text;
    case CssSystemColorKeyword::kMark: return mark;
    case CssSystemColorKeyword::kMarkText: return mark_text;
    case CssSystemColorKeyword::kGrayText: return gray_text;
  }
  return canvas;
}

const CssSystemFont& CssSystemFontTable::Get(
    CssSystemFontKeyword keyword) const noexcept {
  switch (keyword) {
    case CssSystemFontKeyword::kCaption: return caption;
    case CssSystemFontKeyword::kIcon: return icon;
    case CssSystemFontKeyword::kMenu: return menu;
    case CssSystemFontKeyword::kMessageBox: return message_box;
    case CssSystemFontKeyword::kSmallCaption: return small_caption;
    case CssSystemFontKeyword::kStatusBar: return status_bar;
  }
  return caption;
}

RgbaColor BlendWithWhite(RgbaColor color) noexcept {
  // Blink Color::BlendWithWhite(): 60% alpha on light highlight or 80% alpha
  // preserving perceptual luminance over white background.
  constexpr int kAlpha = 204;  // 0.8 * 255
  auto blend_ch = [](std::uint8_t c) -> std::uint8_t {
    const int num = (static_cast<int>(c) * 255 - (255 - kAlpha) * 255);
    const int val = num / kAlpha;
    return static_cast<std::uint8_t>(std::clamp(val, 0, 255));
  };
  return RgbaColor::FromRgba(blend_ch(color.r), blend_ch(color.g),
                             blend_ch(color.b), static_cast<std::uint8_t>(kAlpha));
}

KeyboardLayout ResolveKeyboardLayout(
    std::string_view locale,
    std::optional<KeyboardLayout> explicit_layout) noexcept {
  if (explicit_layout.has_value()) return *explicit_layout;
  const auto parsed = ParseBcp47Locale(locale);
  if (AsciiEqualsIgnoreCase(parsed.language, "ja")) return KeyboardLayout::kJis;
  if (AsciiEqualsIgnoreCase(parsed.language, "de")) return KeyboardLayout::kQwertz;
  if (AsciiEqualsIgnoreCase(parsed.language, "fr")) {
    if (AsciiEqualsIgnoreCase(parsed.region, "CA")) return KeyboardLayout::kQwerty;
    if (AsciiEqualsIgnoreCase(parsed.region, "CH")) return KeyboardLayout::kQwertz;
    return KeyboardLayout::kAzerty;
  }
  return KeyboardLayout::kQwerty;
}

std::map<std::string, std::string> SynthesizeKeyboardLayoutMap(
    TargetOS os,
    KeyboardLayout layout) {
  std::map<std::string, std::string> m;
  PopulateBaseAsciiLettersAndDigits(m);
  m["Backquote"] = "`";
  m["Minus"] = "-";
  m["Equal"] = "=";
  m["BracketLeft"] = "[";
  m["BracketRight"] = "]";
  m["Backslash"] = "\\";
  m["Semicolon"] = ";";
  m["Quote"] = "'";
  m["Comma"] = ",";
  m["Period"] = ".";
  m["Slash"] = "/";
  m["IntlBackslash"] = (os == TargetOS::kMacOS) ? "§" : (os == TargetOS::kLinux ? "<" : "\\");

  if (layout == KeyboardLayout::kAzerty) {
    m["KeyQ"] = "a"; m["KeyW"] = "z"; m["KeyA"] = "q"; m["KeyZ"] = "w"; m["KeyM"] = ",";
    m["Semicolon"] = "m"; m["Comma"] = ";"; m["Period"] = ":"; m["Slash"] = "!";
    m["Digit1"] = "&"; m["Digit2"] = "é"; m["Digit3"] = "\""; m["Digit4"] = "'";
    m["Digit5"] = "("; m["Digit6"] = "-"; m["Digit7"] = "è"; m["Digit8"] = "_";
    m["Digit9"] = "ç"; m["Digit0"] = "à";
  } else if (layout == KeyboardLayout::kQwertz) {
    m["KeyY"] = "z"; m["KeyZ"] = "y";
    m["Minus"] = "ß"; m["BracketLeft"] = "ü"; m["Semicolon"] = "ö";
    m["Quote"] = "ä"; m["Slash"] = "-";
  } else if (layout == KeyboardLayout::kJis) {
    m["Equal"] = "^"; m["BracketLeft"] = "@"; m["BracketRight"] = "[";
    m["Backslash"] = "]"; m["Quote"] = ":";
    m["IntlYen"] = "¥"; m["IntlRo"] = "\\";
  }
  return m;
}

MediaQueryProfile SynthesizeMediaQueries(const ProfileConfig& config) noexcept {
  MediaQueryProfile mq{};
  mq.color_scheme = config.color_scheme.value_or(ColorScheme::kLight);
  mq.dynamic_range = config.dynamic_range.value_or(
      config.os == TargetOS::kMacOS ? DynamicRange::kHigh : DynamicRange::kStandard);
  mq.color_gamut = config.color_gamut.value_or(
      config.os == TargetOS::kMacOS ? ColorGamut::kP3 : ColorGamut::kSrgb);
  // Invariant: HDR dynamic-range implies at least P3 wide gamut.
  if (mq.dynamic_range == DynamicRange::kHigh && mq.color_gamut == ColorGamut::kSrgb) {
    mq.color_gamut = ColorGamut::kP3;
  }
  mq.primary_pointer = config.primary_pointer.value_or(PointerType::kFine);
  mq.primary_hover = config.primary_hover.value_or(HoverType::kHover);
  if (mq.primary_pointer == PointerType::kCoarse) {
    mq.available_pointers = kPointerMaskCoarse;
  } else if (mq.primary_pointer == PointerType::kNone) {
    mq.available_pointers = kPointerMaskNone;
  } else {
    mq.available_pointers = kPointerMaskFine;
  }
  if (config.has_secondary_touch) {
    mq.available_pointers |= kPointerMaskCoarse;
  }
  mq.available_hovers =
      (mq.primary_hover == HoverType::kHover) ? kHoverMaskHover : kHoverMaskNone;
  if (config.has_secondary_touch) {
    mq.available_hovers |= kHoverMaskNone;
  }
  mq.color_space = DeriveColorSpaceDescriptor(mq.color_gamut, mq.dynamic_range);
  return mq;
}

CssSystemPalette SynthesizeSystemPalette(const ProfileConfig& config,
                                         ColorScheme effective_scheme) noexcept {
  CssSystemPalette p = BuildChromiumDefaultPalette(effective_scheme);
  if (config.os == TargetOS::kWindows) {
    p.highlight_raw = RgbaColor::FromRgb(0x00, 0x78, 0xD7);
    p.highlight = p.highlight_raw;
    p.highlight_text = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
  } else if (config.os == TargetOS::kMacOS) {
    p.highlight_raw = RgbaColor::FromRgb(0xB3, 0xD7, 0xFF);
    p.highlight = (effective_scheme == ColorScheme::kLight)
                      ? RgbaColor::FromRgba(128, 188, 255, 153)
                      : RgbaColor::FromRgba(63, 99, 139, 204);
    p.highlight_text = (effective_scheme == ColorScheme::kLight)
                           ? RgbaColor::FromRgb(0x00, 0x00, 0x00)
                           : RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
  } else {
    p.highlight_raw = RgbaColor::FromRgb(0x19, 0x67, 0xD2);
    p.highlight = BlendWithWhite(p.highlight_raw);
    p.highlight_text = RgbaColor::FromRgb(0xFF, 0xFF, 0xFF);
  }
  if (config.highlight_argb_override.has_value()) {
    p.highlight = RgbaColor::FromArgb32(*config.highlight_argb_override);
  }
  if (config.highlight_text_argb_override.has_value()) {
    p.highlight_text = RgbaColor::FromArgb32(*config.highlight_text_argb_override);
  }
  p.selected_item = p.highlight;
  p.selected_item_text = p.highlight_text;
  return p;
}

CssSystemFontTable SynthesizeSystemFonts(const ProfileConfig& config) {
  CssSystemFontTable t{};
  if (config.os == TargetOS::kWindows) {
    t.caption = {"Arial", 16.0F, 400, false};
    t.icon = {"Arial", 16.0F, 400, false};
    t.menu = {"Segoe UI", 12.0F, 400, false};
    t.message_box = {"Arial", 16.0F, 400, false};
    t.small_caption = {"Segoe UI", 12.0F, 400, false};
    t.status_bar = {"Segoe UI", 12.0F, 400, false};
    t.system_ui_family = "Segoe UI";
    t.standard_family = "Times New Roman";
    t.serif_family = "Times New Roman";
    t.sans_serif_family = "Arial";
    t.monospace_family = "Consolas";
  } else if (config.os == TargetOS::kMacOS) {
    t.caption = {"BlinkMacSystemFont", 13.0F, 400, false};
    t.icon = {"BlinkMacSystemFont", 13.0F, 400, false};
    t.menu = {"BlinkMacSystemFont", 13.0F, 400, false};
    t.message_box = {"BlinkMacSystemFont", 13.0F, 400, false};
    t.small_caption = {"BlinkMacSystemFont", 11.0F, 400, false};
    t.status_bar = {"BlinkMacSystemFont", 11.0F, 400, false};
    t.system_ui_family = "BlinkMacSystemFont";
    t.standard_family = "Times";
    t.serif_family = "Times";
    t.sans_serif_family = "Helvetica";
    t.monospace_family = "Menlo";
  } else {
    t.caption = {"Ubuntu", 15.0F, 400, false};
    t.icon = {"Ubuntu", 15.0F, 400, false};
    t.menu = {"Ubuntu", 15.0F, 400, false};
    t.message_box = {"Ubuntu", 15.0F, 400, false};
    t.small_caption = {"Ubuntu", 13.0F, 400, false};
    t.status_bar = {"Ubuntu", 13.0F, 400, false};
    t.system_ui_family = "Ubuntu";
    t.standard_family = "DejaVu Serif";
    t.serif_family = "DejaVu Serif";
    t.sans_serif_family = "DejaVu Sans";
    t.monospace_family = "DejaVu Sans Mono";
  }
  return t;
}

bool MatchMediaFeature(const MediaQueryProfile& profile,
                       std::string_view feature,
                       std::string_view value) noexcept {
  feature = TrimAsciiWhitespace(feature);
  value = TrimAsciiWhitespace(value);
  if (AsciiEqualsIgnoreCase(feature, "prefers-color-scheme")) {
    return (profile.color_scheme == ColorScheme::kDark && AsciiEqualsIgnoreCase(value, "dark")) ||
           (profile.color_scheme == ColorScheme::kLight && AsciiEqualsIgnoreCase(value, "light"));
  }
  if (AsciiEqualsIgnoreCase(feature, "color-gamut")) {
    if (AsciiEqualsIgnoreCase(value, "srgb")) return true;
    if (AsciiEqualsIgnoreCase(value, "p3")) return profile.color_gamut >= ColorGamut::kP3;
    if (AsciiEqualsIgnoreCase(value, "rec2020")) return profile.color_gamut == ColorGamut::kRec2020;
    return false;
  }
  if (AsciiEqualsIgnoreCase(feature, "dynamic-range")) {
    if (AsciiEqualsIgnoreCase(value, "standard")) return true;
    if (AsciiEqualsIgnoreCase(value, "high")) return profile.dynamic_range == DynamicRange::kHigh;
    return false;
  }
  if (AsciiEqualsIgnoreCase(feature, "pointer")) {
    return (profile.primary_pointer == PointerType::kFine && AsciiEqualsIgnoreCase(value, "fine")) ||
           (profile.primary_pointer == PointerType::kCoarse && AsciiEqualsIgnoreCase(value, "coarse")) ||
           (profile.primary_pointer == PointerType::kNone && AsciiEqualsIgnoreCase(value, "none"));
  }
  if (AsciiEqualsIgnoreCase(feature, "any-pointer")) {
    if (AsciiEqualsIgnoreCase(value, "fine")) return (profile.available_pointers & kPointerMaskFine) != 0;
    if (AsciiEqualsIgnoreCase(value, "coarse")) return (profile.available_pointers & kPointerMaskCoarse) != 0;
    if (AsciiEqualsIgnoreCase(value, "none")) return profile.available_pointers == kPointerMaskNone;
    return false;
  }
  if (AsciiEqualsIgnoreCase(feature, "hover")) {
    return (profile.primary_hover == HoverType::kHover && AsciiEqualsIgnoreCase(value, "hover")) ||
           (profile.primary_hover == HoverType::kNone && AsciiEqualsIgnoreCase(value, "none"));
  }
  if (AsciiEqualsIgnoreCase(feature, "any-hover")) {
    if (AsciiEqualsIgnoreCase(value, "hover")) return (profile.available_hovers & kHoverMaskHover) != 0;
    if (AsciiEqualsIgnoreCase(value, "none")) return (profile.available_hovers & kHoverMaskNone) != 0;
    return false;
  }
  return false;
}

std::optional<bool> EvaluateMediaQuery(const MediaQueryProfile& profile,
                                       std::string_view query) noexcept {
  query = TrimAsciiWhitespace(query);
  if (query.size() >= 2 && query.front() == '(' && query.back() == ')') {
    query = TrimAsciiWhitespace(query.substr(1, query.size() - 2));
  }
  const std::size_t colon = query.find(':');
  if (colon == std::string_view::npos) return std::nullopt;
  const std::string_view feat = TrimAsciiWhitespace(query.substr(0, colon));
  const std::string_view val = TrimAsciiWhitespace(query.substr(colon + 1));
  if (feat.empty() || val.empty()) return std::nullopt;
  return MatchMediaFeature(profile, feat, val);
}

bool VerifyDynamicRangeMediaCoherence(
    const std::string& os_family,
    const std::string& dynamic_range) noexcept {
  const std::string_view os = TrimAsciiWhitespace(os_family);
  const std::string_view range = TrimAsciiWhitespace(dynamic_range);

  const bool is_hdr_capable_os =
      AsciiEqualsIgnoreCase(os, "macos") ||
      AsciiEqualsIgnoreCase(os, "windows") ||
      AsciiEqualsIgnoreCase(os, "android") ||
      AsciiEqualsIgnoreCase(os, "ios");
  const bool is_known_os =
      is_hdr_capable_os || AsciiEqualsIgnoreCase(os, "linux");

  if (!is_known_os) {
    return false;
  }
  if (AsciiEqualsIgnoreCase(range, "standard")) {
    return true;
  }
  if (AsciiEqualsIgnoreCase(range, "high")) {
    return is_hdr_capable_os;
  }
  return false;
}

KeyboardCssColorSynthesizer::KeyboardCssColorSynthesizer(ProfileConfig config) {
  profile_.os = config.os;
  profile_.locale = config.locale;
  profile_.layout = ResolveKeyboardLayout(config.locale, config.layout_override);
  profile_.keyboard_layout_map =
      config.layout_map_override.empty()
          ? SynthesizeKeyboardLayoutMap(config.os, profile_.layout)
          : config.layout_map_override;
  profile_.media_queries = SynthesizeMediaQueries(config);
  profile_.system_palette =
      SynthesizeSystemPalette(config, profile_.media_queries.color_scheme);
  profile_.system_fonts = SynthesizeSystemFonts(config);
}

std::optional<std::string_view> KeyboardCssColorSynthesizer::LookupKey(
    std::string_view code) const {
  for (const auto& [k, v] : profile_.keyboard_layout_map) {
    if (k == code) return std::string_view(v);
  }
  return std::nullopt;
}

bool KeyboardCssColorSynthesizer::MatchMediaFeature(
    std::string_view feature,
    std::string_view value) const noexcept {
  return prism::keyboard_css::MatchMediaFeature(profile_.media_queries, feature, value);
}

std::optional<bool> KeyboardCssColorSynthesizer::EvaluateMediaQuery(
    std::string_view query) const noexcept {
  return prism::keyboard_css::EvaluateMediaQuery(profile_.media_queries, query);
}

RgbaColor KeyboardCssColorSynthesizer::ResolveSystemColor(
    CssSystemColorKeyword keyword) const noexcept {
  return profile_.system_palette.Get(keyword);
}

const CssSystemFont& KeyboardCssColorSynthesizer::ResolveSystemFont(
    CssSystemFontKeyword keyword) const noexcept {
  return profile_.system_fonts.Get(keyword);
}

}  // namespace prism::keyboard_css
