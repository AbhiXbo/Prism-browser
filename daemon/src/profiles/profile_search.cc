// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile search and engine filtering helpers

#include "profile_search.h"

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace prismd {

namespace {

constexpr bool IsControlChar(char ch) noexcept {
  const auto uc = static_cast<unsigned char>(ch);
  return uc < 0x20U || uc == 0x7FU;
}

constexpr char ToLowerAscii(char ch) noexcept {
  const auto uc = static_cast<unsigned char>(ch);
  if (uc >= static_cast<unsigned char>('A') &&
      uc <= static_cast<unsigned char>('Z')) {
    return static_cast<char>(uc + (static_cast<unsigned char>('a') -
                                   static_cast<unsigned char>('A')));
  }
  return ch;
}

void TrimIncompleteTrailingUtf8(std::string& s) noexcept {
  if (s.empty()) {
    return;
  }
  const auto last = static_cast<unsigned char>(s.back());
  if (last < 0x80U) {
    return;
  }

  // Walk back over up to 3 trailing continuation bytes (10xxxxxx).
  std::size_t lead_idx = s.size() - 1;
  std::size_t steps = 0;
  while (lead_idx > 0 && steps < 3 &&
         (static_cast<unsigned char>(s[lead_idx]) & 0xC0U) == 0x80U) {
    --lead_idx;
    ++steps;
  }

  const auto lead = static_cast<unsigned char>(s[lead_idx]);
  std::size_t expected_len = 0;
  if ((lead & 0xE0U) == 0xC0U) {
    expected_len = 2;
  } else if ((lead & 0xF0U) == 0xE0U) {
    expected_len = 3;
  } else if ((lead & 0xF8U) == 0xF0U) {
    expected_len = 4;
  }

  const std::size_t actual_len = s.size() - lead_idx;
  if (expected_len > 0 && actual_len < expected_len) {
    s.resize(lead_idx);
  }
}

std::string SanitizeQueryInput(std::string_view raw,
                               std::size_t max_bytes) {
  if (raw.empty() || max_bytes == 0) {
    return {};
  }

  // Bound total inspected input bytes so huge adversarial payloads stay O(1).
  const std::size_t scan_limit = std::min(raw.size(), max_bytes * 2);
  std::string out;
  out.reserve(std::min(raw.size(), max_bytes));

  bool truncated = false;
  for (std::size_t i = 0; i < scan_limit; ++i) {
    const char ch = raw[i];
    if (IsControlChar(ch)) {
      continue;
    }
    if (out.size() >= max_bytes) {
      truncated = true;
      break;
    }
    out.push_back(ch);
  }

  if (truncated || scan_limit < raw.size()) {
    TrimIncompleteTrailingUtf8(out);
  }

  return out;
}

bool EqualsIgnoreCase(std::string_view lhs, std::string_view rhs) noexcept {
  if (lhs.size() != rhs.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.size(); ++i) {
    if (ToLowerAscii(lhs[i]) != ToLowerAscii(rhs[i])) {
      return false;
    }
  }
  return true;
}

bool ContainsIgnoreCase(std::string_view haystack,
                        std::string_view needle) noexcept {
  if (needle.empty()) {
    return true;
  }
  if (needle.size() > haystack.size()) {
    return false;
  }
  const auto it = std::search(
      haystack.begin(), haystack.end(), needle.begin(), needle.end(),
      [](char a, char b) noexcept {
        return ToLowerAscii(a) == ToLowerAscii(b);
      });
  return it != haystack.end();
}

}  // namespace

std::vector<ProfileRecord> FilterProfiles(const std::vector<ProfileRecord>& input,
                                          const std::string& search_query,
                                          const std::string& engine_filter) {
  const std::string sanitized_query =
      SanitizeQueryInput(search_query, kMaxProfileSearchQueryBytes);
  const std::string sanitized_engine =
      SanitizeQueryInput(engine_filter, kMaxProfileSearchQueryBytes);

  std::vector<ProfileRecord> result;
  result.reserve(input.size());

  for (const auto& record : input) {
    if (!sanitized_engine.empty() &&
        !EqualsIgnoreCase(record.engine_flavor, sanitized_engine)) {
      continue;
    }

    if (!sanitized_query.empty()) {
      const bool matches =
          ContainsIgnoreCase(record.name, sanitized_query) ||
          ContainsIgnoreCase(record.anchor_id, sanitized_query) ||
          ContainsIgnoreCase(record.id, sanitized_query);
      if (!matches) {
        continue;
      }
    }

    result.push_back(record);
  }

  return result;
}

}  // namespace prismd
