// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Case-Insensitive Audit Ledger Event Prefix Query

#include "audit_query.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kSha256HexLength = 64;
constexpr std::size_t kMaxTimestampBytes = 64;
constexpr std::size_t kMaxEventFilterBytes = 64 * 1024;
constexpr std::size_t kMaxEntryFieldBytes = 64 * 1024;
constexpr const char* kGenesisHash = "GENESIS";

constexpr bool IsControlByte(unsigned char uc) noexcept {
  return uc < 0x20U || uc == 0x7FU;
}

bool HasControlChar(std::string_view input) noexcept {
  for (char c : input) {
    if (IsControlByte(static_cast<unsigned char>(c))) {
      return true;
    }
  }
  return false;
}

constexpr unsigned char ToLowerAscii(unsigned char uc) noexcept {
  return (uc >= 'A' && uc <= 'Z')
             ? static_cast<unsigned char>(uc + ('a' - 'A'))
             : uc;
}

bool StartsWithIgnoreCaseAscii(std::string_view text,
                               std::string_view prefix) noexcept {
  if (prefix.size() > text.size()) {
    return false;
  }
  for (std::size_t i = 0; i < prefix.size(); ++i) {
    const unsigned char ca = ToLowerAscii(static_cast<unsigned char>(text[i]));
    const unsigned char cb =
        ToLowerAscii(static_cast<unsigned char>(prefix[i]));
    if (ca != cb) {
      return false;
    }
  }
  return true;
}

bool IsValidSha256Hex(std::string_view value) noexcept {
  if (value.size() != kSha256HexLength) {
    return false;
  }
  for (char c : value) {
    const bool is_digit = (c >= '0' && c <= '9');
    const bool is_lower_hex = (c >= 'a' && c <= 'f');
    if (!is_digit && !is_lower_hex) {
      return false;
    }
  }
  return true;
}

bool IsWellFormedAuditEntry(const AuditEntry& entry) noexcept {
  if (entry.seq == 0) {
    return false;
  }
  if (entry.timestamp_utc.empty() ||
      entry.timestamp_utc.size() > kMaxTimestampBytes ||
      HasControlChar(entry.timestamp_utc)) {
    return false;
  }
  if (entry.event.size() > kMaxEntryFieldBytes || HasControlChar(entry.event)) {
    return false;
  }
  if (entry.detail.size() > kMaxEntryFieldBytes ||
      HasControlChar(entry.detail)) {
    return false;
  }
  const bool prev_is_genesis =
      (entry.seq == 1 && entry.prev_hash == kGenesisHash);
  if (!prev_is_genesis && !IsValidSha256Hex(entry.prev_hash)) {
    return false;
  }
  if (!IsValidSha256Hex(entry.hash)) {
    return false;
  }
  return true;
}

std::vector<AuditEntry> CollectMatchingEntries(const AuditLedger& ledger,
                                               std::string_view event_prefix) {
  if (event_prefix.size() > kMaxEventFilterBytes ||
      HasControlChar(event_prefix)) {
    return {};
  }

  const std::vector<AuditEntry> entries =
      ledger.Tail(AuditLedger::kMaxTailEntries);
  if (entries.empty()) {
    return {};
  }

  std::vector<AuditEntry> matched;
  matched.reserve(entries.size());
  for (const auto& entry : entries) {
    if (!IsWellFormedAuditEntry(entry)) {
      continue;
    }
    if (event_prefix.empty() ||
        StartsWithIgnoreCaseAscii(entry.event, event_prefix)) {
      matched.push_back(entry);
    }
  }
  return matched;
}

}  // namespace

std::vector<AuditEntry> FilterAuditByEvent(const AuditLedger& ledger,
                                           const std::string& event_prefix,
                                           std::size_t limit) {
  if (limit == 0) {
    return {};
  }
  const std::size_t bounded_limit = std::min(limit, kMaxAuditQueryLimit);

  std::vector<AuditEntry> matched = CollectMatchingEntries(ledger, event_prefix);
  if (matched.size() > bounded_limit) {
    const std::size_t skip = matched.size() - bounded_limit;
    const auto keep_begin =
        matched.begin() + static_cast<std::ptrdiff_t>(skip);
    return std::vector<AuditEntry>(keep_begin, matched.end());
  }
  return matched;
}

std::vector<AuditEntry> FilterAuditByEventPage(const AuditLedger& ledger,
                                               const std::string& event_prefix,
                                               std::size_t offset,
                                               std::size_t limit) {
  if (limit == 0) {
    return {};
  }
  const std::size_t bounded_limit = std::min(limit, kMaxAuditQueryLimit);

  std::vector<AuditEntry> matched = CollectMatchingEntries(ledger, event_prefix);
  if (offset >= matched.size()) {
    return {};
  }

  const std::size_t available = matched.size() - offset;
  const std::size_t count = std::min(bounded_limit, available);
  const auto page_begin =
      matched.begin() + static_cast<std::ptrdiff_t>(offset);
  const auto page_end = page_begin + static_cast<std::ptrdiff_t>(count);
  return std::vector<AuditEntry>(page_begin, page_end);
}

std::string EscapeAuditJsonString(std::string_view input) {
  static constexpr char kHexDigits[] = "0123456789abcdef";

  std::string out;
  out.reserve(input.size() + 16);
  for (char c : input) {
    const unsigned char uc = static_cast<unsigned char>(c);
    switch (uc) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (IsControlByte(uc)) {
          out.append("\\u00");
          out.push_back(kHexDigits[(uc >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uc & 0x0FU]);
        } else {
          out.push_back(static_cast<char>(uc));
        }
        break;
    }
  }
  return out;
}

std::string AuditEntriesToJson(const std::vector<AuditEntry>& entries) {
  std::vector<const AuditEntry*> valid;
  valid.reserve(entries.size());
  for (const auto& entry : entries) {
    if (entry.seq == 0 || entry.timestamp_utc.empty() || entry.hash.empty()) {
      continue;
    }
    valid.push_back(&entry);
  }

  std::string out;
  out.reserve(32 + valid.size() * 192);
  out.append("{\"count\":");
  out.append(std::to_string(valid.size()));
  out.append(",\"entries\":[");
  for (std::size_t i = 0; i < valid.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const AuditEntry& entry = *valid[i];
    out.append("{\"seq\":");
    out.append(std::to_string(entry.seq));
    out.append(",\"timestamp_utc\":\"");
    out.append(EscapeAuditJsonString(entry.timestamp_utc));
    out.append("\",\"event\":\"");
    out.append(EscapeAuditJsonString(entry.event));
    out.append("\",\"detail\":\"");
    out.append(EscapeAuditJsonString(entry.detail));
    out.append("\",\"hash\":\"");
    out.append(EscapeAuditJsonString(entry.hash));
    out.append("\"}");
  }
  out.append("]}");
  return out;
}

}  // namespace prismd
