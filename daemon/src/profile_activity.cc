// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Activity Report

#include "profile_activity.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMinActivityLimit = 1;
constexpr std::size_t kMaxActivityLimit = 500;
constexpr std::size_t kMaxReadEntries = 100000;
constexpr std::size_t kHashPrefixLength = 16;
constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool HasControlBytes(std::string_view sv) {
  for (const char ch : sv) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::size_t AddSaturated(std::size_t current, std::size_t delta) {
  if (current >= kMaxJsonReserveBytes) {
    return kMaxJsonReserveBytes;
  }
  const std::size_t rem = kMaxJsonReserveBytes - current;
  return (delta >= rem) ? kMaxJsonReserveBytes : (current + delta);
}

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

ProfileActivityReport BuildProfileActivityReport(const ProfileRecord& profile,
                                                 const AuditLedger& ledger,
                                                 std::size_t limit) {
  const std::size_t clamped_limit =
      std::clamp(limit, kMinActivityLimit, kMaxActivityLimit);

  ProfileActivityReport report{};
  report.profile_id = profile.id;
  report.profile_name = profile.name;
  report.limit = clamped_limit;

  if (profile.id.empty() || HasControlBytes(profile.id)) {
    return report;
  }

  const std::vector<AuditEntry> entries = ledger.Tail(kMaxReadEntries);
  if (entries.empty()) {
    return report;
  }

  report.events.reserve(std::min(entries.size(), clamped_limit));

  for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
    const AuditEntry& entry = *it;
    const bool matches_detail =
        entry.detail.find(profile.id) != std::string::npos;
    const bool matches_event =
        entry.event.find(profile.id) != std::string::npos;
    if (!matches_detail && !matches_event) {
      continue;
    }

    ++report.total_matching_events;
    if (report.total_matching_events == 1) {
      report.last_event_at = entry.timestamp_utc;
    }

    if (report.events.size() < clamped_limit) {
      ProfileActivityEvent ev{};
      ev.timestamp = entry.timestamp_utc;
      ev.event_type = entry.event;
      ev.detail = entry.detail;
      ev.hash_prefix = entry.hash.size() > kHashPrefixLength
                           ? entry.hash.substr(0, kHashPrefixLength)
                           : entry.hash;
      report.events.push_back(std::move(ev));
    }
  }

  report.returned_events = report.events.size();
  return report;
}

std::string ProfileActivityToJson(const ProfileActivityReport& report) {
  std::string out;
  std::size_t reserve_bytes = AddSaturated(224U, report.profile_id.size());
  reserve_bytes = AddSaturated(reserve_bytes, report.profile_name.size());
  reserve_bytes = AddSaturated(reserve_bytes, report.last_event_at.size());
  reserve_bytes = ComputeSafeReserve(reserve_bytes, report.events.size(), 160U);
  out.reserve(reserve_bytes);

  out.append("{\"profile_id\":");
  AppendJsonEscaped(out, report.profile_id);
  out.append(",\"profile_name\":");
  AppendJsonEscaped(out, report.profile_name);
  out.append(",\"total_matching_events\":");
  out.append(std::to_string(report.total_matching_events));
  out.append(",\"returned_events\":");
  out.append(std::to_string(report.returned_events));
  out.append(",\"limit\":");
  out.append(std::to_string(report.limit));
  out.append(",\"last_event_at\":");
  AppendJsonEscaped(out, report.last_event_at);
  out.append(",\"events\":[");

  for (std::size_t i = 0; i < report.events.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const ProfileActivityEvent& ev = report.events[i];
    out.append("{\"timestamp\":");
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
