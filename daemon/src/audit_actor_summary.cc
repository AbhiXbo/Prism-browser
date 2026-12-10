// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Actor and Action Summary

#include "audit_actor_summary.h"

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

constexpr std::size_t kMaxAuditActorEntries = 100000;
constexpr std::size_t kMaxReserveBytes = 1024 * 1024;

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

bool IsAsciiWhitespace(char ch) {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\v' ||
         ch == '\f';
}

bool IsTokenDelimiter(char ch) {
  return IsAsciiWhitespace(ch) || ch == ';' || ch == ',' || ch == '|';
}

std::string_view TrimAscii(std::string_view value) {
  std::size_t begin = 0;
  std::size_t end = value.size();
  while (begin < end && IsAsciiWhitespace(value[begin])) {
    ++begin;
  }
  while (end > begin && IsAsciiWhitespace(value[end - 1])) {
    --end;
  }
  return value.substr(begin, end - begin);
}

std::string ExtractActor(const AuditEntry& entry) {
  constexpr std::string_view kActorKey = "actor=";
  const std::string_view detail = entry.detail;

  std::size_t pos = 0;
  while (pos < detail.size()) {
    const std::size_t found = detail.find(kActorKey, pos);
    if (found == std::string_view::npos) {
      break;
    }
    const bool valid_boundary =
        (found == 0) || IsTokenDelimiter(detail[found - 1]);
    if (valid_boundary) {
      const std::size_t value_start = found + kActorKey.size();
      std::size_t value_end = value_start;
      while (value_end < detail.size() &&
             !IsTokenDelimiter(detail[value_end])) {
        ++value_end;
      }
      const std::string_view token =
          TrimAscii(detail.substr(value_start, value_end - value_start));
      if (!token.empty()) {
        return std::string(token);
      }
    }
    pos = found + kActorKey.size();
  }

  const std::string_view event = TrimAscii(entry.event);
  const std::size_t dot_pos = event.find('.');
  if (dot_pos != std::string_view::npos && dot_pos > 0) {
    const std::string_view prefix = TrimAscii(event.substr(0, dot_pos));
    if (!prefix.empty()) {
      return std::string(prefix);
    }
  }

  return "unknown";
}

std::string ExtractAction(const AuditEntry& entry) {
  const std::string_view event = TrimAscii(entry.event);
  if (event.empty()) {
    return "unknown";
  }
  return std::string(event);
}

double ComputeClampedPercentage(std::size_t count, std::size_t total_events) {
  if (total_events == 0) {
    return 0.0;
  }
  const std::size_t clamped_count = std::min(count, total_events);
  const double pct = 100.0 * static_cast<double>(clamped_count) /
                     static_cast<double>(total_events);
  if (!std::isfinite(pct) || pct <= 0.0) {
    return 0.0;
  }
  if (pct >= 100.0) {
    return 100.0;
  }
  return pct;
}

std::vector<AuditActorBucket> BuildSortedBuckets(
    const std::map<std::string, std::size_t>& counts,
    std::size_t total_events) {
  std::vector<AuditActorBucket> buckets;
  buckets.reserve(counts.size());

  for (const auto& [name, count] : counts) {
    AuditActorBucket bucket{};
    bucket.name = name;
    bucket.count = count;
    bucket.percentage = ComputeClampedPercentage(count, total_events);
    buckets.push_back(std::move(bucket));
  }

  std::sort(buckets.begin(), buckets.end(),
            [](const AuditActorBucket& lhs, const AuditActorBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.name < rhs.name;
            });

  return buckets;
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

std::string FormatFixedPercentage(double value) {
  double safe_value = 0.0;
  if (std::isfinite(value)) {
    if (value <= 0.0) {
      safe_value = 0.0;
    } else if (value >= 100.0) {
      safe_value = 100.0;
    } else {
      safe_value = value;
    }
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

void AppendBucketsJson(std::string& out,
                       const std::vector<AuditActorBucket>& buckets) {
  out.push_back('[');
  for (std::size_t i = 0; i < buckets.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const AuditActorBucket& bucket = buckets[i];
    out.append("{\"name\":");
    AppendJsonEscaped(out, bucket.name);
    out.append(",\"count\":");
    out.append(std::to_string(bucket.count));
    out.append(",\"percentage\":");
    out.append(FormatFixedPercentage(bucket.percentage));
    out.push_back('}');
  }
  out.push_back(']');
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

AuditActorSummary BuildAuditActorSummary(const AuditLedger& ledger) {
  AuditActorSummary summary{};
  const std::vector<AuditEntry> entries = ledger.Tail(kMaxAuditActorEntries);
  const std::size_t entry_count =
      std::min(entries.size(), kMaxAuditActorEntries);
  summary.total_events = entry_count;

  if (entry_count == 0) {
    return summary;
  }

  std::map<std::string, std::size_t> actor_counts;
  std::map<std::string, std::size_t> action_counts;

  for (std::size_t i = 0; i < entry_count; ++i) {
    const AuditEntry& entry = entries[i];
    ++actor_counts[ExtractActor(entry)];
    ++action_counts[ExtractAction(entry)];
  }

  summary.unique_actors = actor_counts.size();
  summary.unique_actions = action_counts.size();
  summary.by_actor = BuildSortedBuckets(actor_counts, summary.total_events);
  summary.by_action = BuildSortedBuckets(action_counts, summary.total_events);

  return summary;
}

std::string AuditActorSummaryToJson(const AuditActorSummary& summary) {
  std::string out;
  const std::size_t bucket_items =
      summary.by_actor.size() +
      std::min(summary.by_action.size(),
               kMaxReserveBytes -
                   std::min(summary.by_actor.size(), kMaxReserveBytes));
  out.reserve(ComputeSafeReserve(256, bucket_items, 64));

  out.append("{\"total_events\":");
  out.append(std::to_string(summary.total_events));
  out.append(",\"unique_actors\":");
  out.append(std::to_string(summary.unique_actors));
  out.append(",\"unique_actions\":");
  out.append(std::to_string(summary.unique_actions));
  out.append(",\"by_actor\":");
  AppendBucketsJson(out, summary.by_actor);
  out.append(",\"by_action\":");
  AppendBucketsJson(out, summary.by_action);
  out.push_back('}');

  return out;
}

}  // namespace prismd
