// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_fonts_metrics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace prism::fonts {
namespace {

[[nodiscard]] constexpr char AsciiToLower(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

[[nodiscard]] constexpr bool IsAsciiSpace(char c) noexcept {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

[[nodiscard]] constexpr bool HasControlChar(std::string_view sv) noexcept {
  if (sv.data() == nullptr || sv.empty()) return false;
  for (char c : sv) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc < 0x20U || uc == 0x7FU) return true;
  }
  return false;
}

[[nodiscard]] constexpr std::string_view StripToken(std::string_view sv) noexcept {
  if (sv.data() == nullptr || sv.empty()) return {};
  while (!sv.empty() && IsAsciiSpace(sv.front())) sv.remove_prefix(1);
  while (!sv.empty() && IsAsciiSpace(sv.back())) sv.remove_suffix(1);
  if (sv.size() >= 2 && ((sv.front() == '"' && sv.back() == '"') || (sv.front() == '\'' && sv.back() == '\''))) {
    sv.remove_prefix(1);
    sv.remove_suffix(1);
    while (!sv.empty() && IsAsciiSpace(sv.front())) sv.remove_prefix(1);
    while (!sv.empty() && IsAsciiSpace(sv.back())) sv.remove_suffix(1);
  }
  return sv;
}

struct AsciiCaseInsensitiveLess {
  [[nodiscard]] constexpr bool operator()(std::string_view a, std::string_view b) const noexcept {
    const std::size_t n = a.size() < b.size() ? a.size() : b.size();
    for (std::size_t i = 0; i < n; ++i) {
      const unsigned char ca = static_cast<unsigned char>(AsciiToLower(a[i]));
      const unsigned char cb = static_cast<unsigned char>(AsciiToLower(b[i]));
      if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
  }
};

[[nodiscard]] constexpr bool AsciiCaseInsensitiveEquals(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (AsciiToLower(a[i]) != AsciiToLower(b[i])) return false;
  }
  return true;
}

[[nodiscard]] constexpr bool AsciiContainsCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
  if (needle.empty() || needle.size() > haystack.size()) return false;
  for (std::size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
    bool match = true;
    for (std::size_t j = 0; j < needle.size(); ++j) {
      if (AsciiToLower(haystack[i + j]) != AsciiToLower(needle[j])) {
        match = false;
        break;
      }
    }
    if (match) return true;
  }
  return false;
}

template <std::size_t N>
[[nodiscard]] constexpr bool IsStrictlySortedCaseInsensitive(const std::array<std::string_view, N>& catalog) noexcept {
  constexpr AsciiCaseInsensitiveLess less{};
  for (std::size_t i = 1; i < N; ++i) {
    if (!less(catalog[i - 1], catalog[i])) return false;
  }
  return true;
}

constexpr std::array<std::string_view, 13> kGenericFontFamilies = {
    "cursive", "emoji", "fangsong", "fantasy", "math", "monospace",
    "sans-serif", "serif", "system-ui", "ui-monospace", "ui-rounded",
    "ui-sans-serif", "ui-serif",
};
static_assert(IsStrictlySortedCaseInsensitive(kGenericFontFamilies));

constexpr std::array<std::string_view, 81> kWindows11Catalog = {
    "Arial", "Arial Black", "Bahnschrift", "Calibri", "Calibri Light", "Cambria",
    "Cambria Math", "Candara", "Candara Light", "Comic Sans MS", "Consolas",
    "Constantia", "Corbel", "Corbel Light", "Courier New", "Ebrima",
    "Franklin Gothic Medium", "Gabriola", "Gadugi", "Georgia",
    "HoloLens MDL2 Assets", "Impact", "Ink Free", "Javanese Text", "Leelawadee UI",
    "Lucida Console", "Lucida Sans Unicode", "Malgun Gothic", "Marlett",
    "Microsoft Himalaya", "Microsoft JhengHei", "Microsoft JhengHei UI",
    "Microsoft New Tai Lue", "Microsoft PhagsPa", "Microsoft Sans Serif",
    "Microsoft Tai Le", "Microsoft YaHei", "Microsoft YaHei UI",
    "Microsoft Yi Baiti", "MingLiU-ExtB", "Mongolian Baiti", "MS Gothic",
    "MS PGothic", "MS UI Gothic", "MV Boli", "Myanmar Text", "Nirmala UI",
    "NSimSun", "Palatino Linotype", "PMingLiU-ExtB", "Sans Serif Collection",
    "Segoe Fluent Icons", "Segoe MDL2 Assets", "Segoe Print", "Segoe Script",
    "Segoe UI", "Segoe UI Emoji", "Segoe UI Historic", "Segoe UI Symbol",
    "Segoe UI Variable", "Segoe UI Variable Display", "Segoe UI Variable Small",
    "Segoe UI Variable Text", "SimSun", "SimSun-ExtB", "Sitka Banner",
    "Sitka Display", "Sitka Heading", "Sitka Small", "Sitka Subheading",
    "Sitka Text", "Sylfaen", "Symbol", "Tahoma", "Times New Roman",
    "Trebuchet MS", "Verdana", "Webdings", "Wingdings", "Yu Gothic", "Yu Gothic UI",
};
static_assert(IsStrictlySortedCaseInsensitive(kWindows11Catalog));

constexpr std::array<std::string_view, 114> kMacOS15SequoiaCatalog = {
    "-apple-system", ".AppleSystemUIFont", "Academy Engraved LET", "American Typewriter",
    "Andale Mono", "Apple Braille", "Apple Chancery", "Apple Color Emoji",
    "Apple SD Gothic Neo", "Apple Symbols", "AppleGothic", "AppleMyungjo", "Arial",
    "Arial Black", "Arial Hebrew", "Arial Narrow", "Arial Rounded MT Bold",
    "Arial Unicode MS", "Avenir", "Avenir Next", "Avenir Next Condensed", "Baskerville",
    "Big Caslon", "BlinkMacSystemFont", "Bodoni 72", "Bradley Hand", "Brush Script MT",
    "Chalkboard", "Chalkboard SE", "Chalkduster", "Charter", "Cochin", "Comic Sans MS",
    "Copperplate", "Courier", "Courier New", "Didot", "DIN Alternate", "DIN Condensed",
    "Futura", "Geeza Pro", "Geneva", "Georgia", "Gill Sans", "Heiti SC", "Heiti TC",
    "Helvetica", "Helvetica Neue", "Herculanum", "Hiragino Kaku Gothic ProN",
    "Hiragino Maru Gothic ProN", "Hiragino Mincho ProN", "Hiragino Sans",
    "Hoefler Text", "Impact", "Iowan Old Style", "Kailasa", "Kohinoor Bangla",
    "Kohinoor Devanagari", "Kohinoor Gujarati", "Kohinoor Telugu", "Lucida Grande",
    "Luminari", "Marker Felt", "Menlo", "Monaco", "New York", "Noteworthy", "Optima",
    "Palatino", "Papyrus", "Party LET", "Phosphate", "PingFang HK", "PingFang SC",
    "PingFang TC", "PT Mono", "PT Sans", "PT Serif", "Rockwell", "Savoye LET",
    "Seravek", "SF Compact", "SF Compact Display", "SF Compact Rounded",
    "SF Compact Text", "SF Mono", "SF Pro", "SF Pro Display", "SF Pro Rounded",
    "SF Pro Text", "SignPainter", "Skia", "Snell Roundhand", "Songti SC", "Songti TC",
    "STHeiti", "STIX Two Math", "STIX Two Text", "STSong", "Superclarendon", "Symbol",
    "Tahoma", "Thonburi", "Times", "Times New Roman", "Toppan Bunkyu Gothic",
    "Trattello", "Trebuchet MS", "Verdana", "Webdings", "Wingdings", "Zapf Dingbats",
    "Zapfino",
};
static_assert(IsStrictlySortedCaseInsensitive(kMacOS15SequoiaCatalog));

constexpr std::array<std::string_view, 54> kUbuntuLinuxCatalog = {
    "Abyssinica SIL", "C059", "Cantarell", "D050000L", "DejaVu Sans",
    "DejaVu Sans Condensed", "DejaVu Sans Mono", "DejaVu Serif", "FreeMono",
    "FreeSans", "FreeSerif", "Garuda", "KacstOne", "Kinnari", "Liberation Mono",
    "Liberation Sans", "Liberation Sans Narrow", "Liberation Serif", "Lohit Devanagari",
    "Lohit Tamil", "Loma", "Nimbus Mono PS", "Nimbus Roman", "Nimbus Sans",
    "Noto Color Emoji", "Noto Sans", "Noto Sans Arabic", "Noto Sans CJK JP",
    "Noto Sans CJK KR", "Noto Sans CJK SC", "Noto Sans CJK TC", "Noto Sans Devanagari",
    "Noto Sans Hebrew", "Noto Sans Math", "Noto Sans Mono", "Noto Sans Symbols",
    "Noto Sans Symbols 2", "Noto Sans Thai", "Noto Serif", "Noto Serif CJK JP",
    "Noto Serif CJK SC", "P052", "Padauk", "Rachana", "Sawasdee", "Standard Symbols PS",
    "Tlwg Typo", "Ubuntu", "Ubuntu Condensed", "Ubuntu Mono", "Ubuntu Sans",
    "Ubuntu Sans Mono", "URW Bookman", "URW Gothic",
};
static_assert(IsStrictlySortedCaseInsensitive(kUbuntuLinuxCatalog));

constexpr std::array<std::string_view, 47> kAndroid15Catalog = {
    "Carrois Gothic SC", "Coming Soon", "Cutive Mono", "Dancing Script", "Droid Sans",
    "Droid Sans Mono", "Droid Serif", "Noto Color Emoji", "Noto Naskh Arabic",
    "Noto Sans", "Noto Sans Arabic", "Noto Sans Armenian", "Noto Sans Bengali",
    "Noto Sans CJK JP", "Noto Sans CJK KR", "Noto Sans CJK SC", "Noto Sans CJK TC",
    "Noto Sans Devanagari", "Noto Sans Ethiopic", "Noto Sans Georgian",
    "Noto Sans Gujarati", "Noto Sans Gurmukhi", "Noto Sans Hebrew", "Noto Sans Kannada",
    "Noto Sans Khmer", "Noto Sans Malayalam", "Noto Sans Math", "Noto Sans Mono",
    "Noto Sans Myanmar", "Noto Sans Oriya", "Noto Sans Sinhala", "Noto Sans Symbols",
    "Noto Sans Symbols 2", "Noto Sans Tamil", "Noto Sans Telugu", "Noto Sans Thai",
    "Noto Serif", "Noto Serif CJK JP", "Noto Serif CJK KR", "Noto Serif CJK SC",
    "Noto Serif CJK TC", "Roboto", "Roboto Condensed", "Roboto Flex", "Roboto Mono",
    "Roboto Serif", "Roboto Slab",
};
static_assert(IsStrictlySortedCaseInsensitive(kAndroid15Catalog));

enum class FontCategory : uint8_t {
  kSansSerif = 0,
  kSerif = 1,
  kMonospace = 2,
  kSystemUi = 3,
  kCursive = 4,
  kFantasy = 5,
  kEmoji = 6,
  kMath = 7,
  kCjkSans = 8,
  kCjkSerif = 9,
};

struct FontCategoryEntry {
  std::string_view family;
  FontCategory category;
};

struct FontCategoryEntryLess {
  [[nodiscard]] constexpr bool operator()(const FontCategoryEntry& a, const FontCategoryEntry& b) const noexcept {
    return AsciiCaseInsensitiveLess{}(a.family, b.family);
  }
  [[nodiscard]] constexpr bool operator()(const FontCategoryEntry& a, std::string_view b) const noexcept {
    return AsciiCaseInsensitiveLess{}(a.family, b);
  }
  [[nodiscard]] constexpr bool operator()(std::string_view a, const FontCategoryEntry& b) const noexcept {
    return AsciiCaseInsensitiveLess{}(a, b.family);
  }
};

template <std::size_t N>
[[nodiscard]] constexpr bool IsStrictlySortedCategoryTable(const std::array<FontCategoryEntry, N>& table) noexcept {
  constexpr AsciiCaseInsensitiveLess less{};
  for (std::size_t i = 1; i < N; ++i) {
    if (!less(table[i - 1].family, table[i].family)) return false;
  }
  return true;
}

constexpr std::array<FontCategoryEntry, 108> kCrossOsCategoryTable = {{
    {"-apple-system", FontCategory::kSystemUi},
    {".AppleSystemUIFont", FontCategory::kSystemUi},
    {"Andale Mono", FontCategory::kMonospace},
    {"Apple Chancery", FontCategory::kCursive},
    {"Apple Color Emoji", FontCategory::kEmoji},
    {"Apple SD Gothic Neo", FontCategory::kCjkSans},
    {"Arial", FontCategory::kSansSerif},
    {"Arial Black", FontCategory::kSansSerif},
    {"Avenir", FontCategory::kSansSerif},
    {"Avenir Next", FontCategory::kSansSerif},
    {"Bahnschrift", FontCategory::kSansSerif},
    {"Baskerville", FontCategory::kSerif},
    {"BlinkMacSystemFont", FontCategory::kSystemUi},
    {"Bradley Hand", FontCategory::kCursive},
    {"Brush Script MT", FontCategory::kCursive},
    {"Calibri", FontCategory::kSansSerif},
    {"Cambria", FontCategory::kSerif},
    {"Cambria Math", FontCategory::kMath},
    {"Candara", FontCategory::kSansSerif},
    {"Cantarell", FontCategory::kSystemUi},
    {"Chalkboard", FontCategory::kCursive},
    {"Chalkboard SE", FontCategory::kCursive},
    {"Chalkduster", FontCategory::kFantasy},
    {"Charter", FontCategory::kSerif},
    {"Comic Sans MS", FontCategory::kCursive},
    {"Coming Soon", FontCategory::kCursive},
    {"Consolas", FontCategory::kMonospace},
    {"Constantia", FontCategory::kSerif},
    {"Copperplate", FontCategory::kFantasy},
    {"Corbel", FontCategory::kSansSerif},
    {"Courier", FontCategory::kMonospace},
    {"Courier New", FontCategory::kMonospace},
    {"cursive", FontCategory::kCursive},
    {"Cutive Mono", FontCategory::kMonospace},
    {"Dancing Script", FontCategory::kCursive},
    {"DejaVu Sans", FontCategory::kSansSerif},
    {"DejaVu Sans Mono", FontCategory::kMonospace},
    {"DejaVu Serif", FontCategory::kSerif},
    {"Didot", FontCategory::kSerif},
    {"Droid Sans", FontCategory::kSystemUi},
    {"Droid Sans Mono", FontCategory::kMonospace},
    {"Droid Serif", FontCategory::kSerif},
    {"emoji", FontCategory::kEmoji},
    {"fangsong", FontCategory::kCjkSerif},
    {"fantasy", FontCategory::kFantasy},
    {"Franklin Gothic Medium", FontCategory::kSansSerif},
    {"FreeMono", FontCategory::kMonospace},
    {"FreeSans", FontCategory::kSansSerif},
    {"FreeSerif", FontCategory::kSerif},
    {"Futura", FontCategory::kSansSerif},
    {"Geneva", FontCategory::kSansSerif},
    {"Georgia", FontCategory::kSerif},
    {"Gill Sans", FontCategory::kSansSerif},
    {"Helvetica", FontCategory::kSansSerif},
    {"Helvetica Neue", FontCategory::kSansSerif},
    {"Herculanum", FontCategory::kFantasy},
    {"Hiragino Kaku Gothic ProN", FontCategory::kCjkSans},
    {"Hiragino Mincho ProN", FontCategory::kCjkSerif},
    {"Hiragino Sans", FontCategory::kCjkSans},
    {"Hoefler Text", FontCategory::kSerif},
    {"Impact", FontCategory::kFantasy},
    {"Ink Free", FontCategory::kCursive},
    {"Iowan Old Style", FontCategory::kSerif},
    {"Liberation Mono", FontCategory::kMonospace},
    {"Liberation Sans", FontCategory::kSansSerif},
    {"Liberation Serif", FontCategory::kSerif},
    {"Lucida Console", FontCategory::kMonospace},
    {"Lucida Grande", FontCategory::kSansSerif},
    {"Luminari", FontCategory::kFantasy},
    {"Malgun Gothic", FontCategory::kCjkSans},
    {"Marker Felt", FontCategory::kCursive},
    {"math", FontCategory::kMath},
    {"Menlo", FontCategory::kMonospace},
    {"Microsoft JhengHei", FontCategory::kCjkSans},
    {"Microsoft YaHei", FontCategory::kCjkSans},
    {"Monaco", FontCategory::kMonospace},
    {"monospace", FontCategory::kMonospace},
    {"MS Gothic", FontCategory::kCjkSans},
    {"New York", FontCategory::kSerif},
    {"Nimbus Mono PS", FontCategory::kMonospace},
    {"Nimbus Roman", FontCategory::kSerif},
    {"Nimbus Sans", FontCategory::kSansSerif},
    {"Noteworthy", FontCategory::kCursive},
    {"Noto Color Emoji", FontCategory::kEmoji},
    {"Noto Sans", FontCategory::kSansSerif},
    {"Noto Sans CJK JP", FontCategory::kCjkSans},
    {"Noto Sans CJK KR", FontCategory::kCjkSans},
    {"Noto Sans CJK SC", FontCategory::kCjkSans},
    {"Noto Sans CJK TC", FontCategory::kCjkSans},
    {"Noto Sans Math", FontCategory::kMath},
    {"Noto Sans Mono", FontCategory::kMonospace},
    {"Noto Serif", FontCategory::kSerif},
    {"Noto Serif CJK JP", FontCategory::kCjkSerif},
    {"Noto Serif CJK KR", FontCategory::kCjkSerif},
    {"Noto Serif CJK SC", FontCategory::kCjkSerif},
    {"Noto Serif CJK TC", FontCategory::kCjkSerif},
    {"NSimSun", FontCategory::kCjkSerif},
    {"Optima", FontCategory::kSansSerif},
    {"Palatino", FontCategory::kSerif},
    {"Palatino Linotype", FontCategory::kSerif},
    {"Papyrus", FontCategory::kFantasy},
    {"Phosphate", FontCategory::kFantasy},
    {"PingFang HK", FontCategory::kCjkSans},
    {"PingFang SC", FontCategory::kCjkSans},
    {"PingFang TC", FontCategory::kCjkSans},
    {"PT Mono", FontCategory::kMonospace},
    {"PT Sans", FontCategory::kSansSerif},
    {"PT Serif", FontCategory::kSerif},
}};
static_assert(IsStrictlySortedCategoryTable(kCrossOsCategoryTable));

constexpr std::array<FontCategoryEntry, 40> kCrossOsCategoryTableTail = {{
    {"Roboto", FontCategory::kSystemUi},
    {"Roboto Condensed", FontCategory::kSansSerif},
    {"Roboto Flex", FontCategory::kSystemUi},
    {"Roboto Mono", FontCategory::kMonospace},
    {"Roboto Serif", FontCategory::kSerif},
    {"Roboto Slab", FontCategory::kSerif},
    {"sans-serif", FontCategory::kSansSerif},
    {"Segoe Print", FontCategory::kCursive},
    {"Segoe Script", FontCategory::kCursive},
    {"Segoe UI", FontCategory::kSystemUi},
    {"Segoe UI Emoji", FontCategory::kEmoji},
    {"Segoe UI Variable", FontCategory::kSystemUi},
    {"Segoe UI Variable Display", FontCategory::kSystemUi},
    {"Segoe UI Variable Text", FontCategory::kSystemUi},
    {"serif", FontCategory::kSerif},
    {"SF Compact", FontCategory::kSystemUi},
    {"SF Mono", FontCategory::kMonospace},
    {"SF Pro", FontCategory::kSystemUi},
    {"SF Pro Display", FontCategory::kSystemUi},
    {"SF Pro Rounded", FontCategory::kSystemUi},
    {"SF Pro Text", FontCategory::kSystemUi},
    {"SimSun", FontCategory::kCjkSerif},
    {"Snell Roundhand", FontCategory::kCursive},
    {"Songti SC", FontCategory::kCjkSerif},
    {"Songti TC", FontCategory::kCjkSerif},
    {"STIX Two Math", FontCategory::kMath},
    {"STSong", FontCategory::kCjkSerif},
    {"system-ui", FontCategory::kSystemUi},
    {"Tahoma", FontCategory::kSansSerif},
    {"Times", FontCategory::kSerif},
    {"Times New Roman", FontCategory::kSerif},
    {"Trebuchet MS", FontCategory::kSansSerif},
    {"Ubuntu", FontCategory::kSystemUi},
    {"Ubuntu Mono", FontCategory::kMonospace},
    {"Ubuntu Sans", FontCategory::kSystemUi},
    {"Ubuntu Sans Mono", FontCategory::kMonospace},
    {"ui-monospace", FontCategory::kMonospace},
    {"ui-rounded", FontCategory::kSystemUi},
    {"ui-sans-serif", FontCategory::kSystemUi},
    {"ui-serif", FontCategory::kSerif},
}};
static_assert(IsStrictlySortedCategoryTable(kCrossOsCategoryTableTail));

[[nodiscard]] constexpr std::optional<TargetOS> ParseOsFamily(std::string_view os_family) noexcept {
  const std::string_view token = StripToken(os_family);
  if (token.empty()) return std::nullopt;
  if (AsciiCaseInsensitiveEquals(token, "windows") ||
      AsciiCaseInsensitiveEquals(token, "win") ||
      AsciiCaseInsensitiveEquals(token, "win32") ||
      AsciiCaseInsensitiveEquals(token, "win64") ||
      AsciiCaseInsensitiveEquals(token, "windows 10") ||
      AsciiCaseInsensitiveEquals(token, "windows 11") ||
      AsciiCaseInsensitiveEquals(token, "windows_11")) {
    return TargetOS::kWindows11;
  }
  if (AsciiCaseInsensitiveEquals(token, "macos") ||
      AsciiCaseInsensitiveEquals(token, "mac") ||
      AsciiCaseInsensitiveEquals(token, "darwin") ||
      AsciiCaseInsensitiveEquals(token, "osx") ||
      AsciiCaseInsensitiveEquals(token, "os x") ||
      AsciiCaseInsensitiveEquals(token, "macos 15") ||
      AsciiCaseInsensitiveEquals(token, "macos 15 sequoia")) {
    return TargetOS::kMacOS15Sequoia;
  }
  if (AsciiCaseInsensitiveEquals(token, "linux") ||
      AsciiCaseInsensitiveEquals(token, "ubuntu") ||
      AsciiCaseInsensitiveEquals(token, "ubuntu linux") ||
      AsciiCaseInsensitiveEquals(token, "gnu/linux")) {
    return TargetOS::kUbuntuLinux;
  }
  if (AsciiCaseInsensitiveEquals(token, "android") ||
      AsciiCaseInsensitiveEquals(token, "android 15") ||
      AsciiCaseInsensitiveEquals(token, "android_15")) {
    return TargetOS::kAndroid15;
  }
  return std::nullopt;
}

[[nodiscard]] constexpr std::string_view ResolveCategoryDefault(TargetOS os, FontCategory category) noexcept {
  switch (os) {
    case TargetOS::kWindows11:
      switch (category) {
        case FontCategory::kSansSerif: return "Arial";
        case FontCategory::kSerif: return "Times New Roman";
        case FontCategory::kMonospace: return "Consolas";
        case FontCategory::kSystemUi: return "Segoe UI";
        case FontCategory::kCursive: return "Comic Sans MS";
        case FontCategory::kFantasy: return "Impact";
        case FontCategory::kEmoji: return "Segoe UI Emoji";
        case FontCategory::kMath: return "Cambria Math";
        case FontCategory::kCjkSans: return "Microsoft YaHei";
        case FontCategory::kCjkSerif: return "SimSun";
      }
      return "Arial";
    case TargetOS::kMacOS15Sequoia:
      switch (category) {
        case FontCategory::kSansSerif: return "Helvetica";
        case FontCategory::kSerif: return "Times New Roman";
        case FontCategory::kMonospace: return "Menlo";
        case FontCategory::kSystemUi: return "SF Pro";
        case FontCategory::kCursive: return "Apple Chancery";
        case FontCategory::kFantasy: return "Papyrus";
        case FontCategory::kEmoji: return "Apple Color Emoji";
        case FontCategory::kMath: return "STIX Two Math";
        case FontCategory::kCjkSans: return "PingFang SC";
        case FontCategory::kCjkSerif: return "Songti SC";
      }
      return "Helvetica";
    case TargetOS::kUbuntuLinux:
      switch (category) {
        case FontCategory::kSansSerif: return "Liberation Sans";
        case FontCategory::kSerif: return "Liberation Serif";
        case FontCategory::kMonospace: return "Liberation Mono";
        case FontCategory::kSystemUi: return "Ubuntu";
        case FontCategory::kCursive: return "DejaVu Serif";
        case FontCategory::kFantasy: return "DejaVu Sans";
        case FontCategory::kEmoji: return "Noto Color Emoji";
        case FontCategory::kMath: return "Noto Sans Math";
        case FontCategory::kCjkSans: return "Noto Sans CJK SC";
        case FontCategory::kCjkSerif: return "Noto Serif CJK SC";
      }
      return "Liberation Sans";
    case TargetOS::kAndroid15:
      switch (category) {
        case FontCategory::kSansSerif: return "Roboto";
        case FontCategory::kSerif: return "Noto Serif";
        case FontCategory::kMonospace: return "Roboto Mono";
        case FontCategory::kSystemUi: return "Roboto";
        case FontCategory::kCursive: return "Dancing Script";
        case FontCategory::kFantasy: return "Roboto Slab";
        case FontCategory::kEmoji: return "Noto Color Emoji";
        case FontCategory::kMath: return "Noto Sans Math";
        case FontCategory::kCjkSans: return "Noto Sans CJK SC";
        case FontCategory::kCjkSerif: return "Noto Serif CJK SC";
      }
      return "Roboto";
  }
  return "sans-serif";
}

[[nodiscard]] constexpr bool CatalogContainsConstexpr(std::span<const std::string_view> catalog, std::string_view family) noexcept {
  for (std::string_view entry : catalog) {
    if (AsciiCaseInsensitiveEquals(entry, family)) return true;
  }
  return false;
}

[[nodiscard]] constexpr bool VerifyAllCategoryDefaultsInCatalogs() noexcept {
  constexpr std::array<FontCategory, 10> kCategories = {
      FontCategory::kSansSerif, FontCategory::kSerif, FontCategory::kMonospace,
      FontCategory::kSystemUi, FontCategory::kCursive, FontCategory::kFantasy,
      FontCategory::kEmoji, FontCategory::kMath, FontCategory::kCjkSans,
      FontCategory::kCjkSerif,
  };
  for (FontCategory cat : kCategories) {
    if (!CatalogContainsConstexpr(kWindows11Catalog, ResolveCategoryDefault(TargetOS::kWindows11, cat))) return false;
    if (!CatalogContainsConstexpr(kMacOS15SequoiaCatalog, ResolveCategoryDefault(TargetOS::kMacOS15Sequoia, cat))) return false;
    if (!CatalogContainsConstexpr(kUbuntuLinuxCatalog, ResolveCategoryDefault(TargetOS::kUbuntuLinux, cat))) return false;
    if (!CatalogContainsConstexpr(kAndroid15Catalog, ResolveCategoryDefault(TargetOS::kAndroid15, cat))) return false;
  }
  return true;
}
static_assert(VerifyAllCategoryDefaultsInCatalogs());

[[nodiscard]] FontCategory ClassifyRequestedFont(std::string_view token) noexcept {
  constexpr FontCategoryEntryLess less{};
  if (const auto it = std::lower_bound(kCrossOsCategoryTable.begin(), kCrossOsCategoryTable.end(), token, less);
      it != kCrossOsCategoryTable.end() && AsciiCaseInsensitiveEquals(it->family, token)) {
    return it->category;
  }
  if (const auto it = std::lower_bound(kCrossOsCategoryTableTail.begin(), kCrossOsCategoryTableTail.end(), token, less);
      it != kCrossOsCategoryTableTail.end() && AsciiCaseInsensitiveEquals(it->family, token)) {
    return it->category;
  }
  if (AsciiCaseInsensitiveEquals(token, "Verdana") ||
      AsciiCaseInsensitiveEquals(token, "Yu Gothic") ||
      AsciiCaseInsensitiveEquals(token, "Yu Gothic UI")) {
    return AsciiCaseInsensitiveEquals(token, "Verdana") ? FontCategory::kSansSerif : FontCategory::kCjkSans;
  }
  if (AsciiCaseInsensitiveEquals(token, "Zapfino")) {
    return FontCategory::kCursive;
  }
  if (AsciiContainsCaseInsensitive(token, "emoji")) return FontCategory::kEmoji;
  if (AsciiContainsCaseInsensitive(token, "math")) return FontCategory::kMath;
  if (AsciiContainsCaseInsensitive(token, "mono") ||
      AsciiContainsCaseInsensitive(token, "courier") ||
      AsciiContainsCaseInsensitive(token, "console") ||
      AsciiContainsCaseInsensitive(token, "code")) {
    return FontCategory::kMonospace;
  }
  if (AsciiContainsCaseInsensitive(token, "serif") && !AsciiContainsCaseInsensitive(token, "sans")) {
    return FontCategory::kSerif;
  }
  if (AsciiContainsCaseInsensitive(token, "script") ||
      AsciiContainsCaseInsensitive(token, "cursive") ||
      AsciiContainsCaseInsensitive(token, "hand")) {
    return FontCategory::kCursive;
  }
  return FontCategory::kSansSerif;
}

[[nodiscard]] constexpr uint64_t SplitMix64Next(uint64_t& state) noexcept {
  uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

[[nodiscard]] constexpr uint64_t RotL64(uint64_t x, int b) noexcept {
  return (x << b) | (x >> (64 - b));
}

class SipHash24 {
 public:
  constexpr SipHash24(uint64_t k0, uint64_t k1) noexcept
      : v0_(0x736F6D6570736575ULL ^ k0),
        v1_(0x646F72616E646F6DULL ^ k1),
        v2_(0x6C7967656E657261ULL ^ k0),
        v3_(0x7465646279746573ULL ^ k1) {}

  void UpdateByte(uint8_t byte) noexcept {
    buf_[buf_len_++] = byte;
    ++total_len_;
    if (buf_len_ == 8) {
      AbsorbBlock(LoadLe64(buf_));
      buf_len_ = 0;
    }
  }
  void UpdateU64(uint64_t v) noexcept {
    for (int i = 0; i < 8; ++i) UpdateByte(static_cast<uint8_t>((v >> (i * 8)) & 0xFFU));
  }
  void UpdateRaw(std::string_view data) noexcept {
    if (data.data() == nullptr || data.empty()) {
      UpdateU64(0ULL);
      return;
    }
    UpdateU64(static_cast<uint64_t>(data.size()));
    for (char c : data) UpdateByte(static_cast<uint8_t>(static_cast<unsigned char>(c)));
  }
  void UpdateLowercaseAscii(std::string_view data) noexcept {
    if (data.data() == nullptr || data.empty()) {
      UpdateU64(0ULL);
      return;
    }
    UpdateU64(static_cast<uint64_t>(data.size()));
    for (char c : data) UpdateByte(static_cast<uint8_t>(static_cast<unsigned char>(AsciiToLower(c))));
  }
  [[nodiscard]] uint64_t Finalize() noexcept {
    uint64_t b = (total_len_ & 0xFFULL) << 56;
    for (std::size_t i = 0; i < buf_len_; ++i) b |= static_cast<uint64_t>(buf_[i]) << (i * 8);
    AbsorbBlock(b);
    v2_ ^= 0xFFULL;
    SipRound(); SipRound(); SipRound(); SipRound();
    return v0_ ^ v1_ ^ v2_ ^ v3_;
  }

 private:
  [[nodiscard]] static constexpr uint64_t LoadLe64(const std::array<uint8_t, 8>& b) noexcept {
    return (static_cast<uint64_t>(b[0])) | (static_cast<uint64_t>(b[1]) << 8) |
           (static_cast<uint64_t>(b[2]) << 16) | (static_cast<uint64_t>(b[3]) << 24) |
           (static_cast<uint64_t>(b[4]) << 32) | (static_cast<uint64_t>(b[5]) << 40) |
           (static_cast<uint64_t>(b[6]) << 48) | (static_cast<uint64_t>(b[7]) << 56);
  }
  void SipRound() noexcept {
    v0_ += v1_; v1_ = RotL64(v1_, 13); v1_ ^= v0_; v0_ = RotL64(v0_, 32);
    v2_ += v3_; v3_ = RotL64(v3_, 16); v3_ ^= v2_; v0_ += v3_;
    v3_ = RotL64(v3_, 21); v3_ ^= v0_; v2_ += v1_; v1_ = RotL64(v1_, 17);
    v1_ ^= v2_; v2_ = RotL64(v2_, 32);
  }
  void AbsorbBlock(uint64_t m) noexcept { v3_ ^= m; SipRound(); SipRound(); v0_ ^= m; }
  uint64_t v0_, v1_, v2_, v3_;
  std::array<uint8_t, 8> buf_{};
  std::size_t buf_len_ = 0;
  uint64_t total_len_ = 0;
};

enum MetricChannel : uint8_t {
  kChannelWidth = 0x01,
  kChannelActualAscent = 0x02,
  kChannelActualDescent = 0x03,
  kChannelFontAscent = 0x04,
  kChannelFontDescent = 0x05,
};

[[nodiscard]] double ApplyPerturbation(double raw_value, double delta, bool clamp_non_negative) noexcept {
  if (!std::isfinite(raw_value)) return raw_value;
  if (raw_value == 0.0) return 0.0;
  if (!std::isfinite(delta)) return raw_value;
  const double perturbed = raw_value + delta;
  if (!std::isfinite(perturbed)) return raw_value;
  if (clamp_non_negative && raw_value > 0.0 && perturbed < 0.0) return 0.0;
  return perturbed == 0.0 ? 0.0 : perturbed;
}


[[nodiscard]] constexpr bool AsciiStartsWithCaseInsensitive(std::string_view value, std::string_view prefix) noexcept {
  if (prefix.size() > value.size()) return false;
  for (std::size_t i = 0; i < prefix.size(); ++i) {
    if (AsciiToLower(value[i]) != AsciiToLower(prefix[i])) return false;
  }
  return true;
}

constexpr std::array<std::string_view, 18> kMacOsExclusiveAliases = {
    ".SF NS", ".SF NS Display", ".SF NS Mono", ".SF NS Rounded", ".SF NS Text",
    ".SFNSDisplay", ".SFNSText", "AppleSystemUIFont", "San Francisco",
    "San Francisco Compact", "San Francisco Display", "San Francisco Mono",
    "San Francisco Pro", "San Francisco Rounded", "San Francisco Text",
    "SF UI Display", "SF UI Text", "SFNS",
};
static_assert(IsStrictlySortedCaseInsensitive(kMacOsExclusiveAliases));

constexpr std::array<std::string_view, 8> kWindowsExclusiveAliases = {
    "MS Sans Serif", "MS Serif", "MS Shell Dlg", "MS Shell Dlg 2",
    "Segoe UI Black", "Segoe UI Light", "Segoe UI Semibold", "Segoe UI Semilight",
};
static_assert(IsStrictlySortedCaseInsensitive(kWindowsExclusiveAliases));

constexpr std::array<std::string_view, 5> kLinuxExclusiveAliases = {
    "Bitstream Vera Sans", "Bitstream Vera Sans Mono", "Bitstream Vera Serif",
    "GNU Unifont", "Ubuntu Title",
};
static_assert(IsStrictlySortedCaseInsensitive(kLinuxExclusiveAliases));

constexpr std::array<std::string_view, 5> kAndroidExclusiveAliases = {
    "Android Clock", "Clockopia", "Droid Sans Fallback", "Google Sans",
    "Google Sans Text",
};
static_assert(IsStrictlySortedCaseInsensitive(kAndroidExclusiveAliases));

[[nodiscard]] bool MatchesOtherOsExclusiveFont(TargetOS target_os, std::string_view token) noexcept {
  constexpr std::array<TargetOS, 4> kAllOs = {
      TargetOS::kWindows11,
      TargetOS::kMacOS15Sequoia,
      TargetOS::kUbuntuLinux,
      TargetOS::kAndroid15,
  };
  constexpr AsciiCaseInsensitiveLess less{};

  for (TargetOS other_os : kAllOs) {
    if (other_os == target_os) continue;
    const auto other_catalog = GetSystemFontCatalog(other_os);
    if (std::binary_search(other_catalog.begin(), other_catalog.end(), token, less)) {
      return true;
    }
  }

  if (target_os != TargetOS::kMacOS15Sequoia) {
    if (std::binary_search(kMacOsExclusiveAliases.begin(), kMacOsExclusiveAliases.end(), token, less) ||
        AsciiStartsWithCaseInsensitive(token, "san francisco") ||
        AsciiStartsWithCaseInsensitive(token, ".sf ns") ||
        AsciiStartsWithCaseInsensitive(token, ".sfns") ||
        AsciiStartsWithCaseInsensitive(token, "sf pro") ||
        AsciiStartsWithCaseInsensitive(token, "sf compact") ||
        AsciiStartsWithCaseInsensitive(token, "sf mono") ||
        AsciiStartsWithCaseInsensitive(token, "apple ")) {
      return true;
    }
  }

  if (target_os != TargetOS::kWindows11) {
    if (std::binary_search(kWindowsExclusiveAliases.begin(), kWindowsExclusiveAliases.end(), token, less) ||
        AsciiStartsWithCaseInsensitive(token, "segoe ") ||
        AsciiStartsWithCaseInsensitive(token, "microsoft ")) {
      return true;
    }
  }

  if (target_os != TargetOS::kUbuntuLinux) {
    if (std::binary_search(kLinuxExclusiveAliases.begin(), kLinuxExclusiveAliases.end(), token, less) ||
        AsciiStartsWithCaseInsensitive(token, "ubuntu") ||
        AsciiStartsWithCaseInsensitive(token, "liberation ") ||
        AsciiStartsWithCaseInsensitive(token, "dejavu ")) {
      return true;
    }
  }

  if (target_os != TargetOS::kAndroid15) {
    if (std::binary_search(kAndroidExclusiveAliases.begin(), kAndroidExclusiveAliases.end(), token, less) ||
        AsciiStartsWithCaseInsensitive(token, "roboto") ||
        AsciiStartsWithCaseInsensitive(token, "droid ")) {
      return true;
    }
  }

  return false;
}

}  // namespace

std::span<const std::string_view> GetSystemFontCatalog(TargetOS os) noexcept {
  switch (os) {
    case TargetOS::kWindows11: return kWindows11Catalog;
    case TargetOS::kMacOS15Sequoia: return kMacOS15SequoiaCatalog;
    case TargetOS::kUbuntuLinux: return kUbuntuLinuxCatalog;
    case TargetOS::kAndroid15: return kAndroid15Catalog;
  }
  return {};
}

bool IsGenericFontFamily(std::string_view font_family) noexcept {
  const std::string_view token = StripToken(font_family);
  if (token.empty()) return false;
  return std::binary_search(kGenericFontFamilies.begin(), kGenericFontFamilies.end(), token, AsciiCaseInsensitiveLess{});
}

bool IsFontAllowed(TargetOS os, std::string_view font_family, bool allow_generic) noexcept {
  const std::string_view token = StripToken(font_family);
  if (token.empty()) return false;
  if (allow_generic && std::binary_search(kGenericFontFamilies.begin(), kGenericFontFamilies.end(), token, AsciiCaseInsensitiveLess{})) {
    return true;
  }
  const auto catalog = GetSystemFontCatalog(os);
  return std::binary_search(catalog.begin(), catalog.end(), token, AsciiCaseInsensitiveLess{});
}

double ComputeSubpixelDelta(const MetricsPerturbationKey& key, uint8_t metric_channel, double max_delta_px) noexcept {
  if (!std::isfinite(max_delta_px) || max_delta_px <= 0.0) return 0.0;
  const double bounded_max = std::min(max_delta_px, kDefaultMaxPerturbationPx);
  uint64_t seed_state = key.profile_seed ^ 0x505249534D563600ULL;
  const uint64_t k0 = SplitMix64Next(seed_state);
  const uint64_t k1 = SplitMix64Next(seed_state);
  SipHash24 hasher(k0, k1);
  hasher.UpdateByte(metric_channel);
  hasher.UpdateLowercaseAscii(StripToken(key.origin));
  hasher.UpdateLowercaseAscii(StripToken(key.font_family));
  hasher.UpdateRaw(key.text);
  const uint64_t h = hasher.Finalize();
  constexpr double kInvMax53 = 1.0 / 9007199254740991.0;
  const double signed_unit = (static_cast<double>(h >> 11) * kInvMax53 * 2.0) - 1.0;
  const double delta = std::clamp(signed_unit * bounded_max, -bounded_max, bounded_max);
  return (!std::isfinite(delta) || delta == 0.0) ? 0.0 : delta;
}

TextMetrics NormalizeTextMetrics(const TextMetrics& raw_metrics, const MetricsPerturbationKey& key, double max_delta_px) noexcept {
  if (key.text.data() == nullptr || key.text.empty() || !std::isfinite(max_delta_px) || max_delta_px <= 0.0) return raw_metrics;
  const double bounded_max = std::min(max_delta_px, kDefaultMaxPerturbationPx);
  const MetricsPerturbationKey font_key{key.profile_seed, key.origin, key.font_family, {}};
  TextMetrics out = raw_metrics;
  out.width = ApplyPerturbation(raw_metrics.width, ComputeSubpixelDelta(key, kChannelWidth, bounded_max), true);
  out.actual_bounding_box_ascent = ApplyPerturbation(raw_metrics.actual_bounding_box_ascent, ComputeSubpixelDelta(key, kChannelActualAscent, bounded_max), false);
  out.actual_bounding_box_descent = ApplyPerturbation(raw_metrics.actual_bounding_box_descent, ComputeSubpixelDelta(key, kChannelActualDescent, bounded_max), false);
  out.font_bounding_box_ascent = ApplyPerturbation(raw_metrics.font_bounding_box_ascent, ComputeSubpixelDelta(font_key, kChannelFontAscent, bounded_max), false);
  out.font_bounding_box_descent = ApplyPerturbation(raw_metrics.font_bounding_box_descent, ComputeSubpixelDelta(font_key, kChannelFontDescent, bounded_max), false);
  return out;
}

bool IsBundledFontAllowedForOs(const std::string& os_family, const std::string& font_family) {
  const auto target_os = ParseOsFamily(os_family);
  if (!target_os.has_value()) return false;
  return IsFontAllowed(*target_os, font_family, /*allow_generic=*/true);
}

std::string ResolveCrossOsFallbackFamily(const std::string& os_family, const std::string& requested_family) {
  const std::string_view token = StripToken(requested_family);
  const auto target_os = ParseOsFamily(os_family);
  if (!target_os.has_value()) {
    if (!token.empty()) {
      const auto it = std::lower_bound(
          kGenericFontFamilies.begin(), kGenericFontFamilies.end(), token, AsciiCaseInsensitiveLess{});
      if (it != kGenericFontFamilies.end() && AsciiCaseInsensitiveEquals(*it, token)) {
        return std::string(*it);
      }
    }
    return "sans-serif";
  }

  if (token.empty()) {
    return std::string(ResolveCategoryDefault(*target_os, FontCategory::kSansSerif));
  }

  const auto catalog = GetSystemFontCatalog(*target_os);
  const auto it = std::lower_bound(catalog.begin(), catalog.end(), token, AsciiCaseInsensitiveLess{});
  if (it != catalog.end() && AsciiCaseInsensitiveEquals(*it, token)) {
    return std::string(*it);
  }

  const FontCategory category = ClassifyRequestedFont(token);
  return std::string(ResolveCategoryDefault(*target_os, category));
}

bool IsFontAllowedInOsBundle(const std::string& os_family, const std::string& font_family) {
  if (os_family.empty() || font_family.empty()) return false;
  if (HasControlChar(os_family) || HasControlChar(font_family)) return false;
  const auto target_os = ParseOsFamily(os_family);
  if (!target_os.has_value()) return false;
  return IsFontAllowed(*target_os, font_family, /*allow_generic=*/false);
}

std::size_t ClampExposedFontCount(std::size_t raw_count) {
  return std::clamp(raw_count, kMinExposedFontCount, kMaxExposedFontCount);
}


bool IsCrossOsFontLeak(TargetOS target_os, std::string_view font_family) noexcept {
  if (font_family.empty() || HasControlChar(font_family)) return false;
  const std::string_view token = StripToken(font_family);
  if (token.empty() || IsGenericFontFamily(token)) return false;
  if (IsFontAllowed(target_os, token, /*allow_generic=*/false)) return false;
  return MatchesOtherOsExclusiveFont(target_os, token);
}

bool IsCrossOsFontLeak(const std::string& os_family, const std::string& font_family) {
  if (os_family.empty() || HasControlChar(os_family)) return false;
  const auto target_os = ParseOsFamily(os_family);
  if (!target_os.has_value()) return false;
  return IsCrossOsFontLeak(*target_os, font_family);
}

FontRegistryCoherenceReport VerifyBundledOsFontRegistry(
    TargetOS target_os,
    std::span<const std::string_view> exposed_fonts,
    FontRegistryTier tier,
    bool allow_generic) noexcept {
  FontRegistryCoherenceReport report{};
  report.target_os = target_os;
  report.tier = tier;
  report.total_fonts = exposed_fonts.size();
  if (exposed_fonts.data() == nullptr && !exposed_fonts.empty()) {
    report.invalid_font_count = exposed_fonts.size();
    return report;
  }

  constexpr std::size_t kMaxDuplicateScanWindow = 256;
  for (std::size_t i = 0; i < exposed_fonts.size(); ++i) {
    const std::string_view raw = exposed_fonts[i];
    if (raw.empty() || HasControlChar(raw)) {
      ++report.invalid_font_count;
      if (report.first_violation_family.empty()) report.first_violation_family = raw;
      continue;
    }

    const std::string_view token = StripToken(raw);
    if (token.empty()) {
      ++report.invalid_font_count;
      if (report.first_violation_family.empty()) report.first_violation_family = raw;
      continue;
    }

    bool is_duplicate = false;
    const std::size_t scan_limit = std::min(i, kMaxDuplicateScanWindow);
    for (std::size_t j = 0; j < scan_limit; ++j) {
      if (AsciiCaseInsensitiveEquals(StripToken(exposed_fonts[j]), token)) {
        is_duplicate = true;
        break;
      }
    }
    if (is_duplicate) {
      ++report.duplicate_font_count;
      if (report.first_violation_family.empty()) report.first_violation_family = raw;
      continue;
    }

    if (IsFontAllowed(target_os, token, allow_generic)) {
      ++report.allowed_fonts;
    } else if (IsCrossOsFontLeak(target_os, token)) {
      ++report.cross_os_leak_count;
      if (report.first_violation_family.empty()) report.first_violation_family = raw;
    } else {
      ++report.unregistered_font_count;
      if (report.first_violation_family.empty()) report.first_violation_family = raw;
    }
  }

  const std::size_t max_count = MaxExposedFontCountForTier(tier);
  report.tier_count_valid =
      (report.total_fonts >= kMinExposedFontCount && report.total_fonts <= max_count);
  report.coherent = report.tier_count_valid &&
                    report.cross_os_leak_count == 0 &&
                    report.unregistered_font_count == 0 &&
                    report.invalid_font_count == 0 &&
                    report.duplicate_font_count == 0;
  return report;
}

FontRegistryCoherenceReport VerifyBundledOsFontRegistry(
    const std::string& os_family,
    std::span<const std::string_view> exposed_fonts,
    FontRegistryTier tier,
    bool allow_generic) {
  if (!os_family.empty() && !HasControlChar(os_family)) {
    const auto target_os = ParseOsFamily(os_family);
    if (target_os.has_value()) {
      return VerifyBundledOsFontRegistry(*target_os, exposed_fonts, tier, allow_generic);
    }
  }

  FontRegistryCoherenceReport report{};
  report.tier = tier;
  report.total_fonts = exposed_fonts.size();
  report.invalid_font_count = exposed_fonts.size();
  if (exposed_fonts.data() != nullptr && !exposed_fonts.empty()) {
    report.first_violation_family = exposed_fonts.front();
  }
  return report;
}

bool VerifyBundledFontRegistryVisibility(
    const std::string& os_family,
    const std::string& font_family) {
  if (os_family.empty() || font_family.empty()) return false;
  if (HasControlChar(os_family) || HasControlChar(font_family)) return false;
  const auto target_os = ParseOsFamily(os_family);
  if (!target_os.has_value()) return false;
  const std::string_view token = StripToken(font_family);
  if (token.empty()) return false;
  return IsFontAllowed(*target_os, token, /*allow_generic=*/false);
}

std::string_view ResolveBundledFontFallbackFamily(
    std::string_view os_family,
    std::string_view generic_family) noexcept {
  FontCategory category = FontCategory::kSansSerif;
  if (!generic_family.empty() && !HasControlChar(generic_family)) {
    const std::string_view token = StripToken(generic_family);
    if (AsciiCaseInsensitiveEquals(token, "sans-serif")) {
      category = FontCategory::kSansSerif;
    } else if (AsciiCaseInsensitiveEquals(token, "serif") ||
               AsciiCaseInsensitiveEquals(token, "ui-serif")) {
      category = FontCategory::kSerif;
    } else if (AsciiCaseInsensitiveEquals(token, "monospace") ||
               AsciiCaseInsensitiveEquals(token, "ui-monospace")) {
      category = FontCategory::kMonospace;
    } else if (AsciiCaseInsensitiveEquals(token, "system-ui") ||
               AsciiCaseInsensitiveEquals(token, "ui-sans-serif") ||
               AsciiCaseInsensitiveEquals(token, "ui-rounded")) {
      category = FontCategory::kSystemUi;
    } else if (AsciiCaseInsensitiveEquals(token, "cursive")) {
      category = FontCategory::kCursive;
    } else if (AsciiCaseInsensitiveEquals(token, "fantasy")) {
      category = FontCategory::kFantasy;
    } else if (AsciiCaseInsensitiveEquals(token, "emoji")) {
      category = FontCategory::kEmoji;
    } else if (AsciiCaseInsensitiveEquals(token, "math")) {
      category = FontCategory::kMath;
    } else if (AsciiCaseInsensitiveEquals(token, "fangsong")) {
      category = FontCategory::kCjkSerif;
    }
  }

  if (!os_family.empty() && !HasControlChar(os_family)) {
    const auto target_os = ParseOsFamily(os_family);
    if (target_os.has_value()) {
      return ResolveCategoryDefault(*target_os, category);
    }
  }

  switch (category) {
    case FontCategory::kSerif:
    case FontCategory::kCjkSerif:
      return "serif";
    case FontCategory::kMonospace:
      return "monospace";
    default:
      return "sans-serif";
  }
}

uint32_t ClampColrPaletteEntries(uint32_t raw_entries) noexcept {
  if (raw_entries <= kMinColrPaletteEntries) return kMinColrPaletteEntries;
  if (raw_entries >= kMaxColrPaletteEntries) return kMaxColrPaletteEntries;
  return (raw_entries / kColrPaletteEntryBucket) * kColrPaletteEntryBucket;
}

}  // namespace prism::fonts
