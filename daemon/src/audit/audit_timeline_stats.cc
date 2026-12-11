// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Timeline Statistics

#include "audit_timeline_stats.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxTimelineEntries = 100000;
constexpr std::size_t kDatePrefixLength = 10;
constexpr std::size_t kMaxReserveBytes = 1024 * 1024;

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

bool IsAsciiDigit(char ch) {
  return ch >= '0' && ch <= '9';
}

int ParseTwoDigits(char tens, char ones) {
  return (tens - '0') * 10 + (ones - '0');
}

int DaysInMonth(int year, int month) {
  switch (month) {
    case 1:
    case 3:
    case 5:
    case 7:
    case 8:
    case 10:
    case 12:
      return 31;
    case 4:
    case 6:
    case 9:
    case 11:
      return 30;
    case 2: {
      const bool is_leap =
          (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
      return is_leap ? 29 : 28;
    }
    default:
      return 0;
  }
}

bool IsValidDatePrefix(std::string_view ts) {
  if (ts.size() < kDatePrefixLength) {
    return false;
  }
  if (!(IsAsciiDigit(ts[0]) && IsAsciiDigit(ts[1]) && IsAsciiDigit(ts[2]) &&
        IsAsciiDigit(ts[3]) && ts[4] == '-' && IsAsciiDigit(ts[5]) &&
        IsAsciiDigit(ts[6]) && ts[7] == '-' && IsAsciiDigit(ts[8]) &&
        IsAsciiDigit(ts[9]))) {
    return false;
  }
  if (ts.size() > kDatePrefixLength) {
    const char sep = ts[kDatePrefixLength];
    if (sep != 'T' && sep != 't' && sep != ' ' && sep != 'Z' && sep != 'z') {
      return false;
    }
  }

  const int year =
      ParseTwoDigits(ts[0], ts[1]) * 100 + ParseTwoDigits(ts[2], ts[3]);
  const int month = ParseTwoDigits(ts[5], ts[6]);
  const int day = ParseTwoDigits(ts[8], ts[9]);

  if (year < 1970 || year > 2999) {
    return false;
  }
  if (month < 1 || month > 12) {
    return false;
  }
  const int max_day = DaysInMonth(year, month);
  return day >= 1 && day <= max_day;
}

std::string SanitizeControlBytes(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (!IsControlByte(uch)) {
      clean.push_back(ch);
    }
  }
  return clean;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (ch) {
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
        if (IsControlByte(uch)) {
          out.append("\\u00");
          out.push_back(kHexDigits[(uch >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

void AppendCountMapJson(std::string& out,
                        const std::map<std::string, std::size_t>& counts) {
  out.push_back('{');
  bool first = true;
  for (const auto& [key, count] : counts) {
    if (!first) {
      out.push_back(',');
    }
    first = false;
    AppendJsonEscaped(out, key);
    out.push_back(':');
    out.append(std::to_string(count));
  }
  out.push_back('}');
}

std::size_t ComputeSafeReserve(std::size_t base_bytes,
                               std::size_t item_count,
                               std::size_t bytes_per_item) {
  if (bytes_per_item == 0 || item_count > kMaxReserveBytes / bytes_per_item) {
    return kMaxReserveBytes;
  }
  const std::size_t items_bytes = item_count * bytes_per_item;
  if (items_bytes > kMaxReserveBytes - base_bytes) {
    return kMaxReserveBytes;
  }
  return base_bytes + items_bytes;
}

}  // namespace

AuditTimelineStats ComputeAuditTimelineStats(const AuditLedger& ledger) {
  AuditTimelineStats stats{};
  stats.chain_valid = ledger.VerifyChain();

  const std::vector<AuditEntry> entries = ledger.Tail(kMaxTimelineEntries);
  const std::size_t entry_count =
      std::min(entries.size(), kMaxTimelineEntries);
  stats.total_entries = entry_count;
  if (entry_count == 0) {
    return stats;
  }

  for (std::size_t i = 0; i < entry_count; ++i) {
    const AuditEntry& entry = entries[i];
    const std::string day =
        IsValidDatePrefix(entry.timestamp_utc)
            ? entry.timestamp_utc.substr(0, kDatePrefixLength)
            : std::string("unknown");
    std::string event_key = SanitizeControlBytes(entry.event);
    if (event_key.empty()) {
      event_key = "unknown";
    }
    ++stats.by_day[day];
    ++stats.by_event_type[event_key];
  }

  stats.distinct_days = stats.by_day.size();
  stats.distinct_event_types = stats.by_event_type.size();

  std::size_t best_count = 0;
  for (const auto& [event_type, count] : stats.by_event_type) {
    if (count > best_count) {
      best_count = count;
      stats.most_frequent_event = event_type;
    }
  }

  return stats;
}

std::string AuditTimelineStatsToJson(const AuditTimelineStats& stats) {
  std::string out;
  const std::size_t map_items =
      stats.by_day.size() +
      std::min(stats.by_event_type.size(),
               kMaxReserveBytes - std::min(stats.by_day.size(), kMaxReserveBytes));
  out.reserve(ComputeSafeReserve(256, map_items, 48));

  out.append("{\"total_entries\":");
  out.append(std::to_string(stats.total_entries));
  out.append(",\"chain_valid\":");
  out.append(stats.chain_valid ? "true" : "false");
  out.append(",\"distinct_days\":");
  out.append(std::to_string(stats.distinct_days));
  out.append(",\"distinct_event_types\":");
  out.append(std::to_string(stats.distinct_event_types));
  out.append(",\"most_frequent_event\":");
  AppendJsonEscaped(out, stats.most_frequent_event);
  out.append(",\"by_day\":");
  AppendCountMapJson(out, stats.by_day);
  out.append(",\"by_event_type\":");
  AppendCountMapJson(out, stats.by_event_type);
  out.push_back('}');

  return out;
}

}  // namespace prismd
