// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_INTL_COLLATOR_LOCALE_H_
#define PRISM_INTL_COLLATOR_LOCALE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::intl {

enum class SupportedLocale : std::uint8_t {
  kEnUs = 0,
  kEnGb,
  kDeDe,
  kFrFr,
  kEsEs,
  kJaJp,
  kKoKr,
  kZhCn,
  kHiIn,
  kPtBr,
  kItIt,
  kEnAu,
};

inline constexpr std::size_t kSupportedLocaleCount = 12;

struct NumberFormatMetadata {
  std::string_view decimal_separator;
  std::string_view grouping_separator;
  std::string_view currency;
  std::string_view numbering_system;
  std::uint8_t primary_grouping_size;
  std::uint8_t secondary_grouping_size;
};

struct DateTimeFormatMetadata {
  std::string_view calendar;
  std::string_view hour_cycle;
};

struct CollatorMetadata {
  std::string_view usage;
  std::string_view sensitivity;
  std::string_view collation;
  std::string_view case_first;
  bool numeric;
  bool ignore_punctuation;
};

struct LocaleProfile {
  SupportedLocale id;
  std::string navigator_language;
  std::vector<std::string> navigator_languages;
  std::string accept_language;
  NumberFormatMetadata number_format;
  DateTimeFormatMetadata date_time_format;
  CollatorMetadata collator;
};

struct AcceptLanguageEntry {
  std::string tag;
  double q_value;
  bool has_explicit_q;
};

enum class ParityError : std::uint8_t {
  kOk = 0,
  kInvalidProfile,
  kEmptyHeader,
  kMalformedHeader,
  kWildcardDisallowed,
  kDuplicateTag,
  kLanguageListMismatch,
  kPrimaryLanguageMismatch,
  kQValueScheduleMismatch,
};

struct ParityResult {
  ParityError error = ParityError::kOk;
  std::string detail;

  [[nodiscard]] constexpr bool ok() const noexcept {
    return error == ParityError::kOk;
  }
  [[nodiscard]] constexpr explicit operator bool() const noexcept {
    return ok();
  }
};

[[nodiscard]] std::optional<std::string> CanonicalizeBcp47Tag(
    std::string_view raw_tag);

[[nodiscard]] std::optional<std::string> ExtractBaseLanguage(
    std::string_view bcp47_tag);

[[nodiscard]] std::optional<SupportedLocale> ParseSupportedLocale(
    std::string_view raw_tag);

[[nodiscard]] std::string_view ToBcp47Tag(SupportedLocale locale) noexcept;

[[nodiscard]] const std::array<SupportedLocale, kSupportedLocaleCount>&
AllSupportedLocales() noexcept;

[[nodiscard]] std::string FormatChromiumAcceptLanguage(
    const std::vector<std::string>& languages);

[[nodiscard]] LocaleProfile SynthesizeLocaleProfile(
    SupportedLocale primary_locale,
    const std::vector<std::string_view>& extra_languages = {});

[[nodiscard]] std::optional<LocaleProfile> SynthesizeLocaleProfile(
    std::string_view primary_bcp47_tag,
    const std::vector<std::string_view>& extra_languages = {});

[[nodiscard]] std::optional<std::vector<AcceptLanguageEntry>>
ParseAcceptLanguageHeader(std::string_view header);

[[nodiscard]] ParityResult VerifyLocaleHeaderParity(
    const LocaleProfile& profile,
    std::string_view accept_language_header);

[[nodiscard]] std::string NormalizeCanonicalBcp47Locale(
    const std::string& raw_locale);

[[nodiscard]] bool VerifyLocaleTimezoneCoherence(
    const std::string& locale,
    const std::string& timezone);

[[nodiscard]] bool VerifyRelativeTimeLocaleAnchor(
    const std::string& locale_tag) noexcept;

}  // namespace prism::intl

#endif  // PRISM_INTL_COLLATOR_LOCALE_H_
