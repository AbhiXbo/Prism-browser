// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger Verification Report

#include "audit_verify_report.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr char kHexDigits[] = "0123456789abcdef";

std::string StripControlChars(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      continue;
    }
    out.push_back(ch);
  }
  return out;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (uch) {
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

}  // namespace

AuditVerifyReport BuildAuditVerifyReport(const AuditLedger& ledger) {
  AuditVerifyReport report{};
  report.chain_valid = ledger.VerifyChain();

  const std::vector<AuditEntry> entries =
      ledger.Tail(AuditLedger::kMaxTailEntries);
  if (entries.empty()) {
    report.total_entries = 0;
    report.distinct_event_types = 0;
    return report;
  }

  report.total_entries = entries.size();
  report.first_timestamp = StripControlChars(entries.front().timestamp_utc);
  report.last_timestamp = StripControlChars(entries.back().timestamp_utc);
  report.head_hash = StripControlChars(entries.back().hash);

  for (std::size_t i = 0; i < entries.size(); ++i) {
    const AuditEntry& entry = entries[i];
    if (entry.seq == 0U || entry.hash.empty()) {
      report.chain_valid = false;
    }
    if (i > 0U) {
      const AuditEntry& prev = entries[i - 1U];
      if (prev.seq == std::numeric_limits<std::uint64_t>::max() ||
          entry.seq != prev.seq + 1U || entry.prev_hash != prev.hash) {
        report.chain_valid = false;
      }
    }

    std::string event_name = StripControlChars(entry.event);
    if (event_name.empty()) {
      event_name = "unknown";
    }
    ++report.event_type_counts[event_name];
  }
  report.distinct_event_types = report.event_type_counts.size();

  return report;
}

std::string AuditVerifyReportToJson(const AuditVerifyReport& report) {
  std::string out;
  constexpr std::size_t kBaseReserve = 256U;
  constexpr std::size_t kPerEventReserve = 48U;
  constexpr std::size_t kMaxReserve = 1024U * 1024U;
  const std::size_t event_count = report.event_type_counts.size();
  const std::size_t reserve_bytes =
      event_count > (kMaxReserve - kBaseReserve) / kPerEventReserve
          ? kMaxReserve
          : kBaseReserve + event_count * kPerEventReserve;
  out.reserve(reserve_bytes);

  out.append("{\"chain_valid\":");
  out.append(report.chain_valid ? "true" : "false");
  out.append(",\"total_entries\":");
  out.append(std::to_string(report.total_entries));
  out.append(",\"first_timestamp\":");
  AppendJsonEscaped(out, report.first_timestamp);
  out.append(",\"last_timestamp\":");
  AppendJsonEscaped(out, report.last_timestamp);
  out.append(",\"head_hash\":");
  AppendJsonEscaped(out, report.head_hash);
  out.append(",\"distinct_event_types\":");
  out.append(std::to_string(report.distinct_event_types));
  out.append(",\"event_type_counts\":{");

  bool first = true;
  for (const auto& [event_type, count] : report.event_type_counts) {
    if (!first) {
      out.push_back(',');
    }
    first = false;
    AppendJsonEscaped(out, event_type);
    out.push_back(':');
    out.append(std::to_string(count));
  }

  out.append("}}");
  return out;
}

}  // namespace prismd
