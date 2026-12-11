// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_intl_collator_locale.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::intl {
namespace {

struct LocaleDescriptor {
  SupportedLocale id;
  std::string_view bcp47_tag;
  NumberFormatMetadata number_format;
  DateTimeFormatMetadata date_time_format;
  CollatorMetadata collator;
};

constexpr std::size_t kMaxBcp47InputLength = 256;
constexpr std::size_t kMaxBcp47Subtags = 16;
constexpr std::size_t kMaxAcceptLanguageHeaderLength = 4096;
constexpr std::size_t kMaxAcceptLanguageEntries = 64;

constexpr std::string_view kNarrowNoBreakSpace = "\xE2\x80\xAF";

constexpr CollatorMetadata kDefaultCollator{
    .usage = "sort",
    .sensitivity = "variant",
    .collation = "default",
    .case_first = "false",
    .numeric = false,
    .ignore_punctuation = false,
};

constexpr std::array<LocaleDescriptor, kSupportedLocaleCount> kLocaleRegistry{{
    {SupportedLocale::kEnUs, "en-US", {".", ",", "USD", "latn", 3, 3}, {"gregory", "h12"}, kDefaultCollator},
    {SupportedLocale::kEnGb, "en-GB", {".", ",", "GBP", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kDeDe, "de-DE", {",", ".", "EUR", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kFrFr, "fr-FR", {",", kNarrowNoBreakSpace, "EUR", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kEsEs, "es-ES", {",", ".", "EUR", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kJaJp, "ja-JP", {".", ",", "JPY", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kKoKr, "ko-KR", {".", ",", "KRW", "latn", 3, 3}, {"gregory", "h12"}, kDefaultCollator},
    {SupportedLocale::kZhCn, "zh-CN", {".", ",", "CNY", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kHiIn, "hi-IN", {".", ",", "INR", "latn", 3, 2}, {"gregory", "h12"}, kDefaultCollator},
    {SupportedLocale::kPtBr, "pt-BR", {",", ".", "BRL", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kItIt, "it-IT", {",", ".", "EUR", "latn", 3, 3}, {"gregory", "h23"}, kDefaultCollator},
    {SupportedLocale::kEnAu, "en-AU", {".", ",", "AUD", "latn", 3, 3}, {"gregory", "h12"}, kDefaultCollator},
}};

constexpr std::array<SupportedLocale, kSupportedLocaleCount> kAllLocales{
    SupportedLocale::kEnUs, SupportedLocale::kEnGb, SupportedLocale::kDeDe,
    SupportedLocale::kFrFr, SupportedLocale::kEsEs, SupportedLocale::kJaJp,
    SupportedLocale::kKoKr, SupportedLocale::kZhCn, SupportedLocale::kHiIn,
    SupportedLocale::kPtBr, SupportedLocale::kItIt, SupportedLocale::kEnAu,
};

constexpr bool IsAsciiUpper(char c) noexcept { return c >= 'A' && c <= 'Z'; }
constexpr bool IsAsciiLower(char c) noexcept { return c >= 'a' && c <= 'z'; }
constexpr bool IsAsciiAlpha(char c) noexcept {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
constexpr bool IsAsciiDigit(char c) noexcept { return c >= '0' && c <= '9'; }
constexpr bool IsAsciiAlnum(char c) noexcept { return IsAsciiAlpha(c) || IsAsciiDigit(c); }
constexpr bool IsOws(char c) noexcept { return c == ' ' || c == '\t'; }
constexpr bool IsControlOrNonAscii(char c) noexcept {
  const auto byte = static_cast<unsigned char>(c);
  return byte < 0x20 || byte >= 0x7F;
}
constexpr bool IsIanaTzLocationChar(char c) noexcept {
  return IsAsciiAlnum(c) || c == '_' || c == '-' || c == '+';
}
constexpr char ToLowerAscii(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}
constexpr char ToUpperAscii(char c) noexcept {
  return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
}

std::string_view TrimOws(std::string_view s) noexcept {
  while (!s.empty() && IsOws(s.front())) s.remove_prefix(1);
  while (!s.empty() && IsOws(s.back())) s.remove_suffix(1);
  return s;
}

bool EqualsIgnoreCaseAscii(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (ToLowerAscii(a[i]) != ToLowerAscii(b[i])) return false;
  }
  return true;
}

bool AllAsciiAlpha(std::string_view s) noexcept {
  return !s.empty() && std::all_of(s.begin(), s.end(), IsAsciiAlpha);
}
bool AllAsciiDigit(std::string_view s) noexcept {
  return !s.empty() && std::all_of(s.begin(), s.end(), IsAsciiDigit);
}

bool IsValidIanaAreaLocationTimezone(std::string_view timezone) noexcept {
  if (timezone.empty() || timezone.size() > 128) return false;
  for (char c : timezone) {
    if (IsControlOrNonAscii(c)) return false;
  }

  std::size_t segment_count = 0;
  std::size_t start = 0;
  while (start <= timezone.size()) {
    std::size_t slash = timezone.find('/', start);
    if (slash == std::string_view::npos) slash = timezone.size();
    const std::string_view segment = timezone.substr(start, slash - start);
    if (segment.empty() || segment.size() > 64) return false;

    if (segment_count == 0) {
      if (segment.size() < 2 || !IsAsciiUpper(segment.front()) ||
          !AllAsciiAlpha(segment)) {
        return false;
      }
    } else {
      if (!IsAsciiAlpha(segment.front()) || !IsAsciiAlnum(segment.back())) {
        return false;
      }
      for (char c : segment) {
        if (!IsIanaTzLocationChar(c)) return false;
      }
    }

    ++segment_count;
    if (segment_count > 3) return false;
    if (slash == timezone.size()) break;
    start = slash + 1;
    if (start == timezone.size()) return false;
  }

  return segment_count >= 2;
}

const LocaleDescriptor& DescriptorFor(SupportedLocale locale) noexcept {
  const auto idx = static_cast<std::size_t>(locale);
  return kLocaleRegistry[idx < kSupportedLocaleCount ? idx : 0U];
}

std::optional<double> ParseRfc9110QValue(std::string_view raw) noexcept {
  if (raw.empty()) return std::nullopt;
  if (raw == "1") return 1.0;
  if (raw == "0") return 0.0;
  if (raw.size() < 2 || raw[1] != '.') return std::nullopt;
  const std::string_view frac = raw.substr(2);
  if (frac.size() > 3) return std::nullopt;
  if (raw[0] == '1') {
    for (char c : frac) if (c != '0') return std::nullopt;
    return 1.0;
  }
  if (raw[0] == '0') {
    int scaled = 0, divisor = 1;
    for (char c : frac) {
      if (!IsAsciiDigit(c)) return std::nullopt;
      scaled = scaled * 10 + (c - '0');
      divisor *= 10;
    }
    return static_cast<double>(scaled) / static_cast<double>(divisor);
  }
  return std::nullopt;
}

constexpr int ExpectedChromiumQTenths(std::size_t index) noexcept {
  if (index == 0) return 10;
  return (index >= 9) ? 1 : static_cast<int>(10 - index);
}

bool ContainsCaseInsensitive(const std::vector<std::string>& list,
                             std::string_view candidate) noexcept {
  for (const auto& item : list) {
    if (EqualsIgnoreCaseAscii(item, candidate)) return true;
  }
  return false;
}

bool IsValidHourCycle(std::string_view hc) noexcept {
  return hc == "h11" || hc == "h12" || hc == "h23" || hc == "h24";
}

}  // namespace

std::optional<std::string> CanonicalizeBcp47Tag(std::string_view raw_tag) {
  if (raw_tag.empty() || raw_tag.size() > kMaxBcp47InputLength) return std::nullopt;
  const std::string_view trimmed = TrimOws(raw_tag);
  if (trimmed.empty()) return std::nullopt;

  std::vector<std::string_view> subtags;
  std::size_t start = 0;
  while (start <= trimmed.size()) {
    std::size_t sep = trimmed.find_first_of("-_", start);
    if (sep == std::string_view::npos) sep = trimmed.size();
    const std::string_view part = trimmed.substr(start, sep - start);
    if (part.empty() || part.size() > 8) return std::nullopt;
    for (char c : part) if (!IsAsciiAlnum(c)) return std::nullopt;
    if (subtags.size() >= kMaxBcp47Subtags) return std::nullopt;
    subtags.push_back(part);
    if (sep == trimmed.size()) break;
    start = sep + 1;
    if (start == trimmed.size()) return std::nullopt;
  }

  const std::string_view primary = subtags[0];
  if (!AllAsciiAlpha(primary) || primary.size() < 2 || primary.size() == 4) {
    return std::nullopt;
  }

  std::string out;
  out.reserve(trimmed.size());
  bool in_singleton = false;
  for (std::size_t i = 0; i < subtags.size(); ++i) {
    if (i > 0) out.push_back('-');
    const std::string_view part = subtags[i];
    if (i == 0) {
      for (char c : part) out.push_back(ToLowerAscii(c));
    } else if (part.size() == 1) {
      in_singleton = true;
      out.push_back(ToLowerAscii(part[0]));
    } else if (!in_singleton && part.size() == 4 && AllAsciiAlpha(part)) {
      out.push_back(ToUpperAscii(part[0]));
      for (std::size_t j = 1; j < part.size(); ++j) out.push_back(ToLowerAscii(part[j]));
    } else if (!in_singleton && ((part.size() == 2 && AllAsciiAlpha(part)) ||
                                 (part.size() == 3 && AllAsciiDigit(part)))) {
      for (char c : part) out.push_back(ToUpperAscii(c));
    } else {
      for (char c : part) out.push_back(ToLowerAscii(c));
    }
  }
  return out;
}

std::optional<std::string> ExtractBaseLanguage(std::string_view bcp47_tag) {
  const auto canonical = CanonicalizeBcp47Tag(bcp47_tag);
  if (!canonical.has_value()) return std::nullopt;
  const std::size_t dash = canonical->find('-');
  return (dash == std::string::npos) ? canonical : canonical->substr(0, dash);
}

std::optional<SupportedLocale> ParseSupportedLocale(std::string_view raw_tag) {
  const auto canonical = CanonicalizeBcp47Tag(raw_tag);
  if (!canonical.has_value()) return std::nullopt;
  for (const auto& desc : kLocaleRegistry) {
    if (*canonical == desc.bcp47_tag) return desc.id;
  }
  return std::nullopt;
}

std::string_view ToBcp47Tag(SupportedLocale locale) noexcept {
  return DescriptorFor(locale).bcp47_tag;
}

const std::array<SupportedLocale, kSupportedLocaleCount>&
AllSupportedLocales() noexcept {
  return kAllLocales;
}

std::string FormatChromiumAcceptLanguage(const std::vector<std::string>& languages) {
  std::string header;
  for (std::size_t i = 0; i < languages.size(); ++i) {
    if (i > 0) header.push_back(',');
    header.append(languages[i]);
    if (i > 0) {
      header.append(";q=0.");
      header.push_back(static_cast<char>('0' + ExpectedChromiumQTenths(i)));
    }
  }
  return header;
}

LocaleProfile SynthesizeLocaleProfile(
    SupportedLocale primary_locale,
    const std::vector<std::string_view>& extra_languages) {
  const LocaleDescriptor& desc = DescriptorFor(primary_locale);
  std::vector<std::string> langs;
  langs.reserve(2 + extra_languages.size());
  const std::string primary_tag(desc.bcp47_tag);
  langs.push_back(primary_tag);
  if (const auto base = ExtractBaseLanguage(primary_tag);
      base.has_value() && !ContainsCaseInsensitive(langs, *base)) {
    langs.push_back(*base);
  }
  for (const std::string_view extra : extra_languages) {
    const auto canonical = CanonicalizeBcp47Tag(extra);
    if (!canonical.has_value()) continue;
    if (!ContainsCaseInsensitive(langs, *canonical)) langs.push_back(*canonical);
    if (const auto base = ExtractBaseLanguage(*canonical);
        base.has_value() && !ContainsCaseInsensitive(langs, *base)) {
      langs.push_back(*base);
    }
  }
  return LocaleProfile{
      .id = desc.id,
      .navigator_language = primary_tag,
      .navigator_languages = langs,
      .accept_language = FormatChromiumAcceptLanguage(langs),
      .number_format = desc.number_format,
      .date_time_format = desc.date_time_format,
      .collator = desc.collator,
  };
}

std::optional<LocaleProfile> SynthesizeLocaleProfile(
    std::string_view primary_bcp47_tag,
    const std::vector<std::string_view>& extra_languages) {
  const auto parsed = ParseSupportedLocale(primary_bcp47_tag);
  if (!parsed.has_value()) return std::nullopt;
  return SynthesizeLocaleProfile(*parsed, extra_languages);
}

std::optional<std::vector<AcceptLanguageEntry>> ParseAcceptLanguageHeader(
    std::string_view header) {
  if (header.empty() || header.size() > kMaxAcceptLanguageHeaderLength) {
    return std::nullopt;
  }
  const std::string_view trimmed_header = TrimOws(header);
  if (trimmed_header.empty()) return std::nullopt;
  std::vector<AcceptLanguageEntry> entries;
  std::size_t start = 0;
  while (start <= trimmed_header.size()) {
    std::size_t comma = trimmed_header.find(',', start);
    if (comma == std::string_view::npos) comma = trimmed_header.size();
    const std::string_view item = TrimOws(trimmed_header.substr(start, comma - start));
    if (item.empty()) return std::nullopt;
    const std::size_t semi = item.find(';');
    const std::string_view raw_tag = TrimOws(semi == std::string_view::npos ? item : item.substr(0, semi));
    if (raw_tag.empty()) return std::nullopt;
    std::string tag_str;
    if (raw_tag == "*") {
      tag_str = "*";
    } else {
      if (raw_tag.find('_') != std::string_view::npos) return std::nullopt;
      if (!CanonicalizeBcp47Tag(raw_tag).has_value()) return std::nullopt;
      tag_str = std::string(raw_tag);
    }
    double q_value = 1.0;
    bool has_explicit_q = false;
    if (semi != std::string_view::npos) {
      const std::string_view param = TrimOws(item.substr(semi + 1));
      if (param.find(';') != std::string_view::npos) return std::nullopt;
      const std::size_t eq = param.find('=');
      if (eq == std::string_view::npos) return std::nullopt;
      if (!EqualsIgnoreCaseAscii(TrimOws(param.substr(0, eq)), "q")) return std::nullopt;
      const auto parsed_q = ParseRfc9110QValue(TrimOws(param.substr(eq + 1)));
      if (!parsed_q.has_value()) return std::nullopt;
      q_value = *parsed_q;
      has_explicit_q = true;
    }
    if (entries.size() >= kMaxAcceptLanguageEntries) return std::nullopt;
    entries.push_back(AcceptLanguageEntry{std::move(tag_str), q_value, has_explicit_q});
    if (comma == trimmed_header.size()) break;
    start = comma + 1;
    if (start == trimmed_header.size()) return std::nullopt;
  }
  return entries;
}

ParityResult VerifyLocaleHeaderParity(const LocaleProfile& profile,
                                      std::string_view accept_language_header) {
  if (profile.navigator_language.empty() || profile.navigator_languages.empty() ||
      profile.navigator_language != profile.navigator_languages.front() ||
      !IsValidHourCycle(profile.date_time_format.hour_cycle)) {
    return ParityResult{ParityError::kInvalidProfile, "Invalid LocaleProfile."};
  }
  if (accept_language_header.empty()) {
    return ParityResult{ParityError::kEmptyHeader, "Accept-Language header is empty."};
  }
  if (accept_language_header.size() > kMaxAcceptLanguageHeaderLength) {
    return ParityResult{ParityError::kMalformedHeader, "Accept-Language header exceeds maximum length."};
  }
  if (TrimOws(accept_language_header).empty()) {
    return ParityResult{ParityError::kEmptyHeader, "Accept-Language header is empty."};
  }
  const auto parsed = ParseAcceptLanguageHeader(accept_language_header);
  if (!parsed.has_value()) {
    return ParityResult{ParityError::kMalformedHeader, "Malformed RFC 9110 header."};
  }
  const auto& entries = *parsed;
  std::vector<std::string> seen;
  for (const auto& entry : entries) {
    if (entry.tag == "*") {
      return ParityResult{ParityError::kWildcardDisallowed, "Wildcard '*' disallowed."};
    }
    if (ContainsCaseInsensitive(seen, entry.tag)) {
      return ParityResult{ParityError::kDuplicateTag, "Duplicate tag: " + entry.tag};
    }
    seen.push_back(entry.tag);
  }
  if (entries.front().tag != profile.navigator_language) {
    return ParityResult{ParityError::kPrimaryLanguageMismatch, "Primary tag mismatch."};
  }
  if (entries.size() != profile.navigator_languages.size()) {
    return ParityResult{ParityError::kLanguageListMismatch, "Language list length mismatch."};
  }
  for (std::size_t i = 0; i < entries.size(); ++i) {
    if (entries[i].tag != profile.navigator_languages[i]) {
      return ParityResult{ParityError::kLanguageListMismatch, "Language order mismatch."};
    }
    const double expected_q = static_cast<double>(ExpectedChromiumQTenths(i)) / 10.0;
    if ((i == 0 && entries[i].has_explicit_q) || (i > 0 && !entries[i].has_explicit_q) ||
        !std::isfinite(entries[i].q_value) ||
        std::fabs(entries[i].q_value - expected_q) > 1e-9) {
      return ParityResult{ParityError::kQValueScheduleMismatch, "q-value schedule mismatch."};
    }
  }
  return ParityResult{ParityError::kOk, "OK"};
}

std::string NormalizeCanonicalBcp47Locale(const std::string& raw_locale) {
  if (auto canonical = CanonicalizeBcp47Tag(raw_locale); canonical.has_value()) {
    return *std::move(canonical);
  }
  return "en-US";
}

bool VerifyLocaleTimezoneCoherence(const std::string& locale,
                                   const std::string& timezone) {
  if (locale.empty() || locale.size() > kMaxBcp47InputLength) return false;
  for (char c : locale) {
    if (IsControlOrNonAscii(c)) return false;
  }
  const auto canonical = CanonicalizeBcp47Tag(locale);
  if (!canonical.has_value() || *canonical != locale) {
    return false;
  }
  return IsValidIanaAreaLocationTimezone(timezone);
}

bool VerifyRelativeTimeLocaleAnchor(const std::string& locale_tag) noexcept {
  if (locale_tag.size() != 5) return false;
  return IsAsciiLower(locale_tag[0]) && IsAsciiLower(locale_tag[1]) &&
         locale_tag[2] == '-' && IsAsciiUpper(locale_tag[3]) &&
         IsAsciiUpper(locale_tag[4]);
}

}  // namespace prism::intl
