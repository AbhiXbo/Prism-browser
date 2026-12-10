// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Audit Timeline Report

#include "fleet_timeline.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMinTimelineLimit = 1;
constexpr std::size_t kMaxTimelineLimit = 500;
constexpr std::size_t kMaxReadEntries = 100000;
constexpr std::size_t kHashPrefixLength = 16;
constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_item > 0 && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count > rem / per_item) ? rem : (count * per_item);
  }
  return total;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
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
        if (uch < 0x20U || uch == 0x7FU) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uch));
          out.append(buf);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

}  // namespace

FleetTimelineReport BuildFleetTimeline(const AuditLedger& ledger,
                                       std::size_t limit) {
  const std::size_t clamped_limit =
      std::clamp(limit, kMinTimelineLimit, kMaxTimelineLimit);

  FleetTimelineReport report{};
  report.limit = clamped_limit;
  report.chain_valid = ledger.VerifyChain();

  const std::vector<AuditEntry> entries = ledger.Tail(kMaxReadEntries);
  report.total_events = entries.size();
  if (entries.empty()) {
    report.returned_events = 0;
    return report;
  }

  const std::size_t count = std::min(entries.size(), clamped_limit);
  report.events.reserve(count);

  for (std::size_t i = 0; i < count; ++i) {
    const AuditEntry& entry = entries[entries.size() - 1 - i];
    TimelineEvent ev{};
    if constexpr (sizeof(std::size_t) < sizeof(uint64_t)) {
      constexpr uint64_t kMaxIndex =
          static_cast<uint64_t>(std::numeric_limits<std::size_t>::max());
      ev.index = entry.seq > kMaxIndex
                     ? std::numeric_limits<std::size_t>::max()
                     : static_cast<std::size_t>(entry.seq);
    } else {
      ev.index = static_cast<std::size_t>(entry.seq);
    }
    ev.timestamp = entry.timestamp_utc;
    ev.event_type = entry.event;
    ev.detail = entry.detail;
    ev.hash_prefix = entry.hash.size() > kHashPrefixLength
                         ? entry.hash.substr(0, kHashPrefixLength)
                         : entry.hash;
    report.events.push_back(std::move(ev));
  }

  report.returned_events = report.events.size();
  return report;
}

std::string FleetTimelineToJson(const FleetTimelineReport& report) {
  std::string out;
  out.reserve(ComputeSafeReserve(160U, report.events.size(), 160U));

  out.append("{\"total_events\":");
  out.append(std::to_string(report.total_events));
  out.append(",\"returned_events\":");
  out.append(std::to_string(report.returned_events));
  out.append(",\"limit\":");
  out.append(std::to_string(report.limit));
  out.append(",\"chain_valid\":");
  out.append(report.chain_valid ? "true" : "false");
  out.append(",\"events\":[");

  for (std::size_t i = 0; i < report.events.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const TimelineEvent& ev = report.events[i];
    out.append("{\"index\":");
    out.append(std::to_string(ev.index));
    out.append(",\"timestamp\":");
    AppendJsonEscaped(out, ev.timestamp);
    out.append(",\"event_type\":");
    AppendJsonEscaped(out, ev.event_type);
    out.append(",\"detail\":");
    AppendJsonEscaped(out, ev.detail);
    out.append(",\"hash_prefix\":");
    AppendJsonEscaped(out, ev.hash_prefix);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
