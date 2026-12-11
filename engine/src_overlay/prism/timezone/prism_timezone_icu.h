// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_TIMEZONE_ICU_H_
#define PRISM_TIMEZONE_ICU_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace prism::timezone {

inline constexpr std::size_t kBuiltinTimezoneCount = 25;

// 2026 UTC calendar bounds: [2026-01-01T00:00:00Z, 2027-01-01T00:00:00Z).
inline constexpr int64_t kYear2026StartUtc = 1767225600;
inline constexpr int64_t kYear2026EndUtc = 1798761600;

enum class DstHemisphere : uint8_t {
  kNone = 0,
  kNorthern = 1,
  kSouthern = 2,
};

struct TimezoneEntry {
  std::string_view iana_id;
  std::string_view std_abbrev;
  std::string_view dst_abbrev;
  int32_t std_offset_min;
  int32_t dst_offset_min;
  DstHemisphere dst_hemisphere;
  int64_t dst_start_2026_utc;
  int64_t dst_end_2026_utc;
};

enum class ParityStatus : uint8_t {
  kOk = 0,
  kUnknownTimezone = 1,
  kIdentifierMismatch = 2,
  kNonCanonicalIdentifier = 3,
  kOffsetMismatch = 4,
};

struct ParityResult {
  ParityStatus status = ParityStatus::kOk;
  std::string_view canonical_iana_id;
  int32_t expected_js_offset_min = 0;
  int32_t actual_js_offset_min = 0;
  bool is_dst = false;

  [[nodiscard]] constexpr bool ok() const noexcept {
    return status == ParityStatus::kOk;
  }
};

[[nodiscard]] std::span<const TimezoneEntry> GetBuiltinTimezones() noexcept;

[[nodiscard]] std::string_view CanonicalizeTimezoneId(
    std::string_view tz_id) noexcept;

[[nodiscard]] std::optional<TimezoneEntry> FindTimezone(
    std::string_view tz_id) noexcept;

[[nodiscard]] bool IsDstActive(const TimezoneEntry& entry,
                               int64_t epoch_sec) noexcept;

[[nodiscard]] std::optional<int32_t> GetUtcOffsetMinutes(
    std::string_view tz, int64_t epoch_sec) noexcept;

[[nodiscard]] std::optional<int32_t> GetJsTimezoneOffsetMinutes(
    std::string_view tz, int64_t epoch_sec) noexcept;

[[nodiscard]] std::optional<std::string_view> GetTimezoneAbbreviation(
    std::string_view tz, int64_t epoch_sec) noexcept;

[[nodiscard]] std::optional<std::string> FormatUtcOffsetIso8601(
    std::string_view tz, int64_t epoch_sec);

[[nodiscard]] ParityResult VerifyTimezoneParity(
    std::string_view intl_tz,
    std::string_view temporal_tz,
    int32_t js_offset_min,
    int64_t epoch_sec) noexcept;

[[nodiscard]] std::string_view ParityStatusToString(
    ParityStatus status) noexcept;

}  // namespace prism::timezone

#endif  // PRISM_TIMEZONE_ICU_H_
