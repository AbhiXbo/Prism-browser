// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Snapshot Comparison and JSON Diff Reporting Utilities

#include "snapshot_diff.h"

#include <cstddef>
#include <string>
#include <string_view>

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

void AppendJsonEscaped(std::string& out, std::string_view input) {
  out.push_back('"');
  for (const char ch : input) {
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
        if (uch < 0x20U) {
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

void RecordIfChanged(SnapshotDiffReport& report, const char* field,
                     const std::string& before_value,
                     const std::string& after_value) {
  if (before_value != after_value) {
    report.changed_fields.emplace_back(field);
    report.changes.push_back(
        SnapshotFieldChange{field, before_value, after_value});
  }
}

}  // namespace

SnapshotDiffReport CompareSnapshots(const SnapshotRecord& a,
                                    const SnapshotRecord& b) {
  SnapshotDiffReport report;
  const std::string profile_a = StripControlChars(a.profile_id);
  const std::string profile_b = StripControlChars(b.profile_id);
  report.profile_id = profile_a.empty() ? profile_b : profile_a;
  report.snapshot_a_id = StripControlChars(a.snapshot_id);
  report.snapshot_b_id = StripControlChars(b.snapshot_id);

  const bool missing_snapshot_id =
      report.snapshot_a_id.empty() || report.snapshot_b_id.empty();
  if (missing_snapshot_id) {
    report.changed_fields.emplace_back("snapshot_id");
    report.changes.push_back(SnapshotFieldChange{
        "snapshot_id",
        report.snapshot_a_id.empty() ? "<missing>" : report.snapshot_a_id,
        report.snapshot_b_id.empty() ? "<missing>" : report.snapshot_b_id});
  }

  RecordIfChanged(report, "profile_id", profile_a, profile_b);
  RecordIfChanged(report, "label", a.label, b.label);
  RecordIfChanged(report, "sha256", a.sha256, b.sha256);

  report.identical = !missing_snapshot_id && report.changed_fields.empty();
  return report;
}

std::string SnapshotDiffToJson(const SnapshotDiffReport& report) {
  std::string out;
  out.reserve(192 + report.changed_fields.size() * 24 +
              report.changes.size() * 96);

  out.append("{\"profile_id\":");
  AppendJsonEscaped(out, report.profile_id);
  out.append(",\"snapshot_a_id\":");
  AppendJsonEscaped(out, report.snapshot_a_id);
  out.append(",\"snapshot_b_id\":");
  AppendJsonEscaped(out, report.snapshot_b_id);
  out.append(",\"identical\":");
  out.append(report.identical ? "true" : "false");
  out.append(",\"changed_fields\":[");

  for (std::size_t i = 0; i < report.changed_fields.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    AppendJsonEscaped(out, report.changed_fields[i]);
  }

  out.append("],\"changes\":[");

  for (std::size_t i = 0; i < report.changes.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const auto& change = report.changes[i];
    out.append("{\"field\":");
    AppendJsonEscaped(out, change.field);
    out.append(",\"before_value\":");
    AppendJsonEscaped(out, change.before_value);
    out.append(",\"after_value\":");
    AppendJsonEscaped(out, change.after_value);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
