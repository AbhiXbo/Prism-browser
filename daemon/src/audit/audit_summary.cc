// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Summary Aggregator

#include "audit_summary.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxSummaryEntries = 10000;
constexpr std::size_t kSha256HexLength = 64;

bool IsControlByte(unsigned char uc) noexcept {
  return uc < 0x20U || uc == 0x7FU;
}

bool HasControlChar(std::string_view input) noexcept {
  for (const char ch : input) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::string SanitizeControlChars(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    if (IsControlByte(uc)) {
      out.push_back(' ');
    } else {
      out.push_back(static_cast<char>(uc));
    }
  }
  return out;
}

bool IsValidSha256Hex(std::string_view value) noexcept {
  if (value.size() != kSha256HexLength) {
    return false;
  }
  for (const char ch : value) {
    const bool is_digit = (ch >= '0' && ch <= '9');
    const bool is_lower_hex = (ch >= 'a' && ch <= 'f');
    if (!is_digit && !is_lower_hex) {
      return false;
    }
  }
  return true;
}

std::size_t SaturatingAddSize(std::size_t a, std::size_t b) noexcept {
  constexpr std::size_t kMax = std::numeric_limits<std::size_t>::max();
  if (a > kMax - b) {
    return kMax;
  }
  return a + b;
}

std::string EscapeJsonString(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uc = static_cast<unsigned char>(ch);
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
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uc));
          out.append(buf);
        } else {
          out.push_back(static_cast<char>(uc));
        }
        break;
    }
  }
  return out;
}

}  // namespace

AuditSummary SummarizeAuditLedger(const AuditLedger& ledger) {
  AuditSummary summary{};
  summary.chain_valid = ledger.VerifyChain();

  const std::vector<AuditEntry> entries = ledger.Tail(kMaxSummaryEntries);
  if (entries.empty()) {
    return summary;
  }

  bool has_prev = false;
  std::uint64_t prev_seq = 0;
  std::string prev_hash;

  for (const auto& entry : entries) {
    if (entry.seq == 0 && entry.hash.empty() && entry.timestamp_utc.empty()) {
      summary.chain_valid = false;
      continue;
    }

    const bool entry_has_bad_fields =
        entry.seq == 0 || entry.timestamp_utc.empty() ||
        HasControlChar(entry.timestamp_utc) || HasControlChar(entry.event) ||
        HasControlChar(entry.detail) || HasControlChar(entry.prev_hash) ||
        HasControlChar(entry.hash) || !IsValidSha256Hex(entry.hash);
    if (entry_has_bad_fields) {
      summary.chain_valid = false;
    }

    if (has_prev) {
      if (prev_seq == std::numeric_limits<std::uint64_t>::max() ||
          entry.seq != prev_seq + 1 || entry.prev_hash != prev_hash) {
        summary.chain_valid = false;
      }
    }

    summary.total_entries = SaturatingAddSize(summary.total_entries, 1U);

    const std::string safe_event =
        HasControlChar(entry.event) ? SanitizeControlChars(entry.event)
                                    : entry.event;
    auto& count = summary.event_counts[safe_event];
    count = SaturatingAddSize(count, 1U);

    if (!entry.hash.empty()) {
      summary.latest_hash =
          HasControlChar(entry.hash) ? SanitizeControlChars(entry.hash)
                                     : entry.hash;
    }

    has_prev = true;
    prev_seq = entry.seq;
    prev_hash = entry.hash;
  }

  return summary;
}

std::string AuditSummaryToJson(const AuditSummary& summary) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"total_entries\":" << summary.total_entries
      << ",\"chain_valid\":" << (summary.chain_valid ? "true" : "false")
      << ",\"latest_hash\":\"" << EscapeJsonString(summary.latest_hash)
      << "\",\"event_counts\":{";
  bool first = true;
  for (const auto& [event_name, count] : summary.event_counts) {
    if (!first) {
      out << ",";
    }
    first = false;
    out << "\"" << EscapeJsonString(event_name) << "\":" << count;
  }
  out << "}}";
  return out.str();
}

}  // namespace prismd
