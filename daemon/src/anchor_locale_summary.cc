// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Locale and Timezone Summary Aggregator

#include "anchor_locale_summary.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool IsControlByte(unsigned char uch) noexcept {
  return uch < 0x20U || uch == 0x7FU;
}

bool ContainsControlBytes(std::string_view input) noexcept {
  for (const char c : input) {
    if (IsControlByte(static_cast<unsigned char>(c))) {
      return true;
    }
  }
  return false;
}

double SanitizePercentage(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double clamped = std::clamp(value, 0.0, 100.0);
  return (clamped == 0.0) ? 0.0 : clamped;
}

std::string TrimAsciiSpaces(std::string_view input) {
  std::size_t start = 0;
  while (start < input.size() && input[start] == ' ') {
    ++start;
  }
  std::size_t end = input.size();
  while (end > start && input[end - 1] == ' ') {
    --end;
  }
  return std::string(input.substr(start, end - start));
}

std::string ToLowerAscii(std::string_view input) {
  std::string lowered;
  lowered.reserve(input.size());
  for (const char c : input) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc >= 'A' && uc <= 'Z') {
      lowered.push_back(static_cast<char>(uc - 'A' + 'a'));
    } else {
      lowered.push_back(c);
    }
  }
  return lowered;
}

std::string NormalizeTimezone(std::string_view timezone) {
  if (timezone.empty() || ContainsControlBytes(timezone)) {
    return "unknown";
  }
  std::string trimmed = TrimAsciiSpaces(timezone);
  if (trimmed.empty()) {
    return "unknown";
  }
  return trimmed;
}

std::string DeriveLocaleFromTimezone(std::string_view timezone) {
  if (timezone.empty() || ContainsControlBytes(timezone)) {
    return {};
  }
  const std::string tz = ToLowerAscii(TrimAsciiSpaces(timezone));
  if (tz.empty()) {
    return {};
  }

  // Exact common IANA timezone -> BCP-47 locale mappings.
  if (tz == "america/new_york" || tz == "america/chicago" ||
      tz == "america/denver" || tz == "america/los_angeles" ||
      tz == "america/phoenix" || tz == "america/anchorage" ||
      tz == "america/detroit" || tz == "pacific/honolulu" ||
      tz == "us/eastern" || tz == "us/central" || tz == "us/mountain" ||
      tz == "us/pacific") {
    return "en-US";
  }
  if (tz == "america/toronto" || tz == "america/vancouver" ||
      tz == "america/montreal" || tz == "america/edmonton" ||
      tz == "america/winnipeg" || tz == "america/halifax") {
    return "en-CA";
  }
  if (tz == "europe/london") {
    return "en-GB";
  }
  if (tz == "europe/dublin") {
    return "en-IE";
  }
  if (tz == "europe/berlin") {
    return "de-DE";
  }
  if (tz == "europe/vienna") {
    return "de-AT";
  }
  if (tz == "europe/zurich") {
    return "de-CH";
  }
  if (tz == "europe/paris") {
    return "fr-FR";
  }
  if (tz == "europe/madrid") {
    return "es-ES";
  }
  if (tz == "europe/rome") {
    return "it-IT";
  }
  if (tz == "europe/amsterdam") {
    return "nl-NL";
  }
  if (tz == "europe/brussels") {
    return "nl-BE";
  }
  if (tz == "europe/warsaw") {
    return "pl-PL";
  }
  if (tz == "europe/stockholm") {
    return "sv-SE";
  }
  if (tz == "europe/oslo") {
    return "nb-NO";
  }
  if (tz == "europe/copenhagen") {
    return "da-DK";
  }
  if (tz == "europe/helsinki") {
    return "fi-FI";
  }
  if (tz == "europe/lisbon") {
    return "pt-PT";
  }
  if (tz == "europe/prague") {
    return "cs-CZ";
  }
  if (tz == "europe/athens") {
    return "el-GR";
  }
  if (tz == "europe/bucharest") {
    return "ro-RO";
  }
  if (tz == "europe/budapest") {
    return "hu-HU";
  }
  if (tz == "europe/kyiv" || tz == "europe/kiev") {
    return "uk-UA";
  }
  if (tz == "europe/istanbul") {
    return "tr-TR";
  }
  if (tz == "europe/moscow") {
    return "ru-RU";
  }
  if (tz == "asia/kolkata" || tz == "asia/calcutta") {
    return "en-IN";
  }
  if (tz == "asia/tokyo") {
    return "ja-JP";
  }
  if (tz == "asia/seoul") {
    return "ko-KR";
  }
  if (tz == "asia/shanghai" || tz == "asia/chongqing" ||
      tz == "asia/beijing") {
    return "zh-CN";
  }
  if (tz == "asia/taipei") {
    return "zh-TW";
  }
  if (tz == "asia/hong_kong") {
    return "zh-HK";
  }
  if (tz == "asia/singapore") {
    return "en-SG";
  }
  if (tz == "asia/bangkok") {
    return "th-TH";
  }
  if (tz == "asia/ho_chi_minh" || tz == "asia/saigon") {
    return "vi-VN";
  }
  if (tz == "asia/jakarta") {
    return "id-ID";
  }
  if (tz == "asia/manila") {
    return "en-PH";
  }
  if (tz == "asia/dubai") {
    return "ar-AE";
  }
  if (tz == "asia/riyadh") {
    return "ar-SA";
  }
  if (tz == "asia/jerusalem") {
    return "he-IL";
  }
  if (tz == "australia/sydney" || tz == "australia/melbourne" ||
      tz == "australia/brisbane" || tz == "australia/perth" ||
      tz == "australia/adelaide") {
    return "en-AU";
  }
  if (tz == "pacific/auckland") {
    return "en-NZ";
  }
  if (tz == "america/sao_paulo") {
    return "pt-BR";
  }
  if (tz == "america/mexico_city") {
    return "es-MX";
  }
  if (tz == "america/argentina/buenos_aires" ||
      tz == "america/buenos_aires") {
    return "es-AR";
  }
  if (tz == "america/bogota") {
    return "es-CO";
  }
  if (tz == "america/santiago") {
    return "es-CL";
  }
  if (tz == "africa/johannesburg") {
    return "en-ZA";
  }
  if (tz == "africa/cairo") {
    return "ar-EG";
  }
  if (tz == "africa/lagos") {
    return "en-NG";
  }

  return {};
}

std::string DeriveLocaleFromAnchorId(std::string_view anchor_id) {
  if (anchor_id.empty() || ContainsControlBytes(anchor_id)) {
    return {};
  }
  const std::string lower = ToLowerAscii(TrimAsciiSpaces(anchor_id));
  const std::size_t sep = lower.rfind('-');
  if (sep == std::string::npos || sep + 1 >= lower.size()) {
    return {};
  }
  const std::string_view suffix = std::string_view(lower).substr(sep + 1);
  if (suffix == "us") return "en-US";
  if (suffix == "gb" || suffix == "uk") return "en-GB";
  if (suffix == "ca") return "en-CA";
  if (suffix == "au") return "en-AU";
  if (suffix == "in") return "en-IN";
  if (suffix == "de") return "de-DE";
  if (suffix == "fr") return "fr-FR";
  if (suffix == "es") return "es-ES";
  if (suffix == "it") return "it-IT";
  if (suffix == "nl") return "nl-NL";
  if (suffix == "jp") return "ja-JP";
  if (suffix == "kr") return "ko-KR";
  if (suffix == "cn") return "zh-CN";
  if (suffix == "br") return "pt-BR";
  if (suffix == "sg") return "en-SG";
  return {};
}

template <typename AnchorT>
std::string ResolveAnchorLocale(const AnchorT& anchor) {
  if constexpr (requires { anchor.locale; }) {
    if (!ContainsControlBytes(anchor.locale)) {
      std::string explicit_locale = TrimAsciiSpaces(anchor.locale);
      if (!explicit_locale.empty()) {
        return explicit_locale;
      }
    }
  }
  std::string from_tz = DeriveLocaleFromTimezone(anchor.timezone);
  if (!from_tz.empty()) {
    return from_tz;
  }
  std::string from_id = DeriveLocaleFromAnchorId(anchor.anchor_id);
  if (!from_id.empty()) {
    return from_id;
  }
  return "unknown";
}

std::vector<AnchorLocaleBucket> BuildSortedBuckets(
    const std::map<std::string, std::size_t>& counts,
    std::size_t total_anchors) {
  std::vector<AnchorLocaleBucket> buckets;
  buckets.reserve(counts.size());

  for (const auto& [name, count] : counts) {
    AnchorLocaleBucket bucket{};
    bucket.name = name;
    bucket.count = count;
    bucket.percentage =
        (total_anchors == 0)
            ? 0.0
            : SanitizePercentage(100.0 * static_cast<double>(count) /
                                 static_cast<double>(total_anchors));
    buckets.push_back(std::move(bucket));
  }

  std::sort(buckets.begin(), buckets.end(),
            [](const AnchorLocaleBucket& lhs, const AnchorLocaleBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.name < rhs.name;
            });

  return buckets;
}

std::string JsonEscape(std::string_view s) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  std::string out;
  out.reserve(s.size() + 8);
  for (const char c : s) {
    const unsigned char uc = static_cast<unsigned char>(c);
    switch (uc) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (IsControlByte(uc)) {
          out += "\\u00";
          out.push_back(kHexDigits[(uc >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uc & 0x0FU]);
        } else {
          out.push_back(c);
        }
        break;
    }
  }
  return out;
}

void AppendBucketArray(std::ostringstream& out,
                       const std::vector<AnchorLocaleBucket>& buckets) {
  out << '[';
  for (std::size_t i = 0; i < buckets.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& bucket = buckets[i];
    const double safe_pct = SanitizePercentage(bucket.percentage);
    out << "{\"name\":\"" << JsonEscape(bucket.name)
        << "\",\"count\":" << bucket.count
        << ",\"percentage\":" << std::fixed << std::setprecision(2) << safe_pct
        << '}';
  }
  out << ']';
}

}  // namespace

AnchorLocaleSummary BuildAnchorLocaleSummary(
    const std::vector<AnchorSummary>& anchors) {
  AnchorLocaleSummary summary{};
  if (anchors.empty()) {
    return summary;
  }

  summary.total_anchors = anchors.size();

  std::map<std::string, std::size_t> locale_counts;
  std::map<std::string, std::size_t> timezone_counts;

  for (const auto& anchor : anchors) {
    ++locale_counts[ResolveAnchorLocale(anchor)];
    ++timezone_counts[NormalizeTimezone(anchor.timezone)];
  }

  summary.by_locale = BuildSortedBuckets(locale_counts, summary.total_anchors);
  summary.by_timezone =
      BuildSortedBuckets(timezone_counts, summary.total_anchors);
  summary.unique_locales = summary.by_locale.size();
  summary.unique_timezones = summary.by_timezone.size();

  return summary;
}

std::string AnchorLocaleSummaryToJson(const AnchorLocaleSummary& summary) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  out << "{\"total_anchors\":" << summary.total_anchors
      << ",\"unique_locales\":" << summary.unique_locales
      << ",\"unique_timezones\":" << summary.unique_timezones
      << ",\"by_locale\":";
  AppendBucketArray(out, summary.by_locale);
  out << ",\"by_timezone\":";
  AppendBucketArray(out, summary.by_timezone);
  out << '}';

  return out.str();
}

}  // namespace prismd
