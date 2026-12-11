// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_timezone_icu.h"

#include <array>

namespace prism::timezone {
namespace {

constexpr std::size_t kMaxTimezoneIdLength = 128;

struct AliasEntry {
  std::string_view alias;
  std::string_view canonical;
};

constexpr std::array<TimezoneEntry, kBuiltinTimezoneCount> kTimezones = {{
    {"UTC", "UTC", "UTC", 0, 0, DstHemisphere::kNone, 0, 0},
    {"America/New_York", "EST", "EDT", -300, -240, DstHemisphere::kNorthern,
     1772953200, 1793512800},
    {"America/Chicago", "CST", "CDT", -360, -300, DstHemisphere::kNorthern,
     1772956800, 1793516400},
    {"America/Denver", "MST", "MDT", -420, -360, DstHemisphere::kNorthern,
     1772960400, 1793520000},
    {"America/Los_Angeles", "PST", "PDT", -480, -420, DstHemisphere::kNorthern,
     1772964000, 1793523600},
    {"America/Toronto", "EST", "EDT", -300, -240, DstHemisphere::kNorthern,
     1772953200, 1793512800},
    {"America/Mexico_City", "CST", "CST", -360, -360, DstHemisphere::kNone, 0,
     0},
    {"America/Sao_Paulo", "BRT", "BRT", -180, -180, DstHemisphere::kNone, 0, 0},
    {"Pacific/Honolulu", "HST", "HST", -600, -600, DstHemisphere::kNone, 0, 0},
    {"Europe/London", "GMT", "BST", 0, 60, DstHemisphere::kNorthern,
     1774746000, 1792890000},
    {"Europe/Berlin", "CET", "CEST", 60, 120, DstHemisphere::kNorthern,
     1774746000, 1792890000},
    {"Europe/Paris", "CET", "CEST", 60, 120, DstHemisphere::kNorthern,
     1774746000, 1792890000},
    {"Europe/Madrid", "CET", "CEST", 60, 120, DstHemisphere::kNorthern,
     1774746000, 1792890000},
    {"Europe/Moscow", "MSK", "MSK", 180, 180, DstHemisphere::kNone, 0, 0},
    {"Europe/Istanbul", "TRT", "TRT", 180, 180, DstHemisphere::kNone, 0, 0},
    {"Africa/Cairo", "EET", "EEST", 120, 180, DstHemisphere::kNorthern,
     1776981600, 1793307600},
    {"Africa/Johannesburg", "SAST", "SAST", 120, 120, DstHemisphere::kNone, 0,
     0},
    {"Asia/Dubai", "GST", "GST", 240, 240, DstHemisphere::kNone, 0, 0},
    {"Asia/Kolkata", "IST", "IST", 330, 330, DstHemisphere::kNone, 0, 0},
    {"Asia/Singapore", "SGT", "SGT", 480, 480, DstHemisphere::kNone, 0, 0},
    {"Asia/Shanghai", "CST", "CST", 480, 480, DstHemisphere::kNone, 0, 0},
    {"Asia/Tokyo", "JST", "JST", 540, 540, DstHemisphere::kNone, 0, 0},
    {"Asia/Seoul", "KST", "KST", 540, 540, DstHemisphere::kNone, 0, 0},
    {"Australia/Sydney", "AEST", "AEDT", 600, 660, DstHemisphere::kSouthern,
     1791043200, 1775318400},
    {"Pacific/Auckland", "NZST", "NZDT", 720, 780, DstHemisphere::kSouthern,
     1790431200, 1775311200},
}};

constexpr std::array<AliasEntry, 13> kAliases = {{
    {"Etc/UTC", "UTC"},
    {"Etc/GMT", "UTC"},
    {"GMT", "UTC"},
    {"US/Eastern", "America/New_York"},
    {"US/Central", "America/Chicago"},
    {"US/Mountain", "America/Denver"},
    {"US/Pacific", "America/Los_Angeles"},
    {"US/Hawaii", "Pacific/Honolulu"},
    {"Canada/Eastern", "America/Toronto"},
    {"Europe/Belfast", "Europe/London"},
    {"Asia/Calcutta", "Asia/Kolkata"},
    {"Asia/Chongqing", "Asia/Shanghai"},
    {"NZ", "Pacific/Auckland"},
}};

const TimezoneEntry* FindCanonicalEntry(std::string_view canonical_id) noexcept {
  for (const auto& entry : kTimezones) {
    if (entry.iana_id == canonical_id) {
      return &entry;
    }
  }
  return nullptr;
}

}  // namespace

std::span<const TimezoneEntry> GetBuiltinTimezones() noexcept {
  return std::span<const TimezoneEntry>(kTimezones.data(), kTimezones.size());
}

std::string_view CanonicalizeTimezoneId(std::string_view tz_id) noexcept {
  if (tz_id.empty() || tz_id.size() > kMaxTimezoneIdLength) {
    return {};
  }
  if (const auto* entry = FindCanonicalEntry(tz_id); entry != nullptr) {
    return entry->iana_id;
  }
  for (const auto& alias : kAliases) {
    if (alias.alias == tz_id) {
      return alias.canonical;
    }
  }
  return {};
}

std::optional<TimezoneEntry> FindTimezone(std::string_view tz_id) noexcept {
  const std::string_view canonical = CanonicalizeTimezoneId(tz_id);
  if (canonical.empty()) {
    return std::nullopt;
  }
  const auto* entry = FindCanonicalEntry(canonical);
  if (entry == nullptr) {
    return std::nullopt;
  }
  return *entry;
}

bool IsDstActive(const TimezoneEntry& entry, int64_t epoch_sec) noexcept {
  switch (entry.dst_hemisphere) {
    case DstHemisphere::kNone:
      return false;
    case DstHemisphere::kNorthern:
      return epoch_sec >= entry.dst_start_2026_utc &&
             epoch_sec < entry.dst_end_2026_utc;
    case DstHemisphere::kSouthern:
      return epoch_sec < entry.dst_end_2026_utc ||
             epoch_sec >= entry.dst_start_2026_utc;
  }
  return false;
}

std::optional<int32_t> GetUtcOffsetMinutes(std::string_view tz,
                                           int64_t epoch_sec) noexcept {
  const auto entry = FindTimezone(tz);
  if (!entry.has_value()) {
    return std::nullopt;
  }
  return IsDstActive(*entry, epoch_sec) ? entry->dst_offset_min
                                        : entry->std_offset_min;
}

std::optional<int32_t> GetJsTimezoneOffsetMinutes(std::string_view tz,
                                                  int64_t epoch_sec) noexcept {
  const auto utc_offset = GetUtcOffsetMinutes(tz, epoch_sec);
  if (!utc_offset.has_value()) {
    return std::nullopt;
  }
  return -(*utc_offset);
}

std::optional<std::string_view> GetTimezoneAbbreviation(
    std::string_view tz, int64_t epoch_sec) noexcept {
  const auto entry = FindTimezone(tz);
  if (!entry.has_value()) {
    return std::nullopt;
  }
  return IsDstActive(*entry, epoch_sec) ? entry->dst_abbrev : entry->std_abbrev;
}

std::optional<std::string> FormatUtcOffsetIso8601(std::string_view tz,
                                                  int64_t epoch_sec) {
  const auto utc_offset = GetUtcOffsetMinutes(tz, epoch_sec);
  if (!utc_offset.has_value()) {
    return std::nullopt;
  }
  const int32_t offset = *utc_offset;
  const char sign = (offset < 0) ? '-' : '+';
  const int64_t abs_min =
      (offset < 0) ? -static_cast<int64_t>(offset) : static_cast<int64_t>(offset);
  if (abs_min > 23 * 60 + 59) {
    return std::nullopt;
  }
  const int32_t hours = static_cast<int32_t>(abs_min / 60);
  const int32_t mins = static_cast<int32_t>(abs_min % 60);

  std::string out(6, '0');
  out[0] = sign;
  out[1] = static_cast<char>('0' + (hours / 10));
  out[2] = static_cast<char>('0' + (hours % 10));
  out[3] = ':';
  out[4] = static_cast<char>('0' + (mins / 10));
  out[5] = static_cast<char>('0' + (mins % 10));
  return out;
}

ParityResult VerifyTimezoneParity(std::string_view intl_tz,
                                  std::string_view temporal_tz,
                                  int32_t js_offset_min,
                                  int64_t epoch_sec) noexcept {
  ParityResult result{};
  result.actual_js_offset_min = js_offset_min;

  if (intl_tz != temporal_tz) {
    result.status = ParityStatus::kIdentifierMismatch;
    return result;
  }

  const auto entry = FindTimezone(intl_tz);
  if (!entry.has_value()) {
    result.status = ParityStatus::kUnknownTimezone;
    return result;
  }

  const bool is_dst = IsDstActive(*entry, epoch_sec);
  const int32_t expected_utc_offset =
      is_dst ? entry->dst_offset_min : entry->std_offset_min;
  const int32_t expected_js_offset = -expected_utc_offset;

  result.canonical_iana_id = entry->iana_id;
  result.expected_js_offset_min = expected_js_offset;
  result.is_dst = is_dst;

  if (intl_tz != entry->iana_id) {
    result.status = ParityStatus::kNonCanonicalIdentifier;
    return result;
  }

  if (js_offset_min != expected_js_offset) {
    result.status = ParityStatus::kOffsetMismatch;
    return result;
  }

  result.status = ParityStatus::kOk;
  return result;
}

std::string_view ParityStatusToString(ParityStatus status) noexcept {
  switch (status) {
    case ParityStatus::kOk:
      return "OK";
    case ParityStatus::kUnknownTimezone:
      return "UNKNOWN_TIMEZONE";
    case ParityStatus::kIdentifierMismatch:
      return "IDENTIFIER_MISMATCH";
    case ParityStatus::kNonCanonicalIdentifier:
      return "NON_CANONICAL_IDENTIFIER";
    case ParityStatus::kOffsetMismatch:
      return "OFFSET_MISMATCH";
  }
  return "UNKNOWN";
}

}  // namespace prism::timezone
