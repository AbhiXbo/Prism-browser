// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile Snapshot Age & Coverage Report

#include "snapshot_age_report.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::uint64_t kStaleSnapshotAgeSeconds = 30ULL * 24ULL * 3600ULL;

bool ContainsControlBytes(std::string_view value) {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool ParseFixedDigits(std::string_view sv, std::size_t pos, std::size_t len,
                      int& out) {
  if (pos + len > sv.size()) {
    return false;
  }
  int value = 0;
  for (std::size_t i = 0; i < len; ++i) {
    const char ch = sv[pos + i];
    if (ch < '0' || ch > '9') {
      return false;
    }
    value = value * 10 + (ch - '0');
  }
  out = value;
  return true;
}

// Pure C++20 UTC epoch parser for "YYYY-MM-DDTHH:MM:SSZ" (no locale/TZ dependence).
std::optional<std::int64_t> ParseIsoUtcEpochSeconds(std::string_view iso) {
  if (iso.size() != 20 || ContainsControlBytes(iso)) {
    return std::nullopt;
  }
  if (iso[4] != '-' || iso[7] != '-' || iso[10] != 'T' || iso[13] != ':' ||
      iso[16] != ':' || iso[19] != 'Z') {
    return std::nullopt;
  }

  int year = 0;
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  if (!ParseFixedDigits(iso, 0, 4, year) ||
      !ParseFixedDigits(iso, 5, 2, month) ||
      !ParseFixedDigits(iso, 8, 2, day) ||
      !ParseFixedDigits(iso, 11, 2, hour) ||
      !ParseFixedDigits(iso, 14, 2, minute) ||
      !ParseFixedDigits(iso, 17, 2, second)) {
    return std::nullopt;
  }

  if (month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 ||
      hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    return std::nullopt;
  }

  // Civil date to days since 1970-01-01 (Howard Hinnant's algorithm).
  std::int64_t y = static_cast<std::int64_t>(year) - (month <= 2 ? 1 : 0);
  const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
  const std::int64_t yoe = y - era * 400;
  const std::int64_t m = static_cast<std::int64_t>(month);
  const std::int64_t doy =
      (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + static_cast<std::int64_t>(day) - 1;
  const std::int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const std::int64_t days = era * 146097 + doe - 719468;

  return days * 86400LL + static_cast<std::int64_t>(hour) * 3600LL +
         static_cast<std::int64_t>(minute) * 60LL +
         static_cast<std::int64_t>(second);
}

std::uint64_t ComputeNonNegativeAgeSeconds(std::string_view created_at_iso,
                                           std::int64_t now_utc_seconds) {
  const std::optional<std::int64_t> created_utc =
      ParseIsoUtcEpochSeconds(created_at_iso);
  if (!created_utc.has_value()) {
    return 0;
  }
  if (now_utc_seconds <= *created_utc) {
    return 0;  // Guard against negative age / unsigned underflow on clock skew.
  }
  return static_cast<std::uint64_t>(now_utc_seconds - *created_utc);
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

void AppendJsonDouble(std::string& out, double value) {
  double safe_value = std::isfinite(value) ? value : 0.0;
  safe_value = std::clamp(safe_value, 0.0, 100.0);
  if (safe_value == 0.0) {
    safe_value = 0.0;  // Avoid emitting "-0.00".
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  out.append(oss.str());
}

}  // namespace

SnapshotAgeReport BuildSnapshotAgeReport(const ProfileStore& store,
                                         const SnapshotStore& snapshots) {
  SnapshotAgeReport report{};

  const std::vector<ProfileRecord> all_profiles = store.ListProfiles();
  if (all_profiles.empty()) {
    return report;
  }

  const std::int64_t now_utc_seconds = static_cast<std::int64_t>(
      std::chrono::duration_cast<std::chrono::seconds>(
          std::chrono::system_clock::now().time_since_epoch())
          .count());

  report.profiles.reserve(all_profiles.size());

  for (const ProfileRecord& p : all_profiles) {
    if (p.deleted) {
      continue;
    }

    const std::vector<SnapshotRecord> profile_snapshots =
        (!p.id.empty() && !ContainsControlBytes(p.id))
            ? snapshots.ListSnapshots(p.id)
            : std::vector<SnapshotRecord>{};

    ProfileSnapshotAgeEntry entry{};
    entry.profile_id = p.id;
    entry.name = p.name;
    entry.snapshot_count = profile_snapshots.size();

    if (!profile_snapshots.empty()) {
      const SnapshotRecord& latest = profile_snapshots.back();
      entry.latest_snapshot_id = latest.snapshot_id;
      const std::uint64_t age_seconds =
          ComputeNonNegativeAgeSeconds(latest.created_at, now_utc_seconds);
      entry.status =
          (age_seconds > kStaleSnapshotAgeSeconds) ? "stale" : "fresh";
      ++report.profiles_with_snapshots;
    } else {
      entry.status = "missing";
      ++report.profiles_without_snapshots;
    }

    if (entry.snapshot_count >
        std::numeric_limits<std::size_t>::max() - report.total_snapshots) {
      report.total_snapshots = std::numeric_limits<std::size_t>::max();
    } else {
      report.total_snapshots += entry.snapshot_count;
    }
    report.profiles.push_back(std::move(entry));
  }

  if (report.profiles.empty()) {
    return report;
  }

  std::sort(report.profiles.begin(), report.profiles.end(),
            [](const ProfileSnapshotAgeEntry& a,
               const ProfileSnapshotAgeEntry& b) {
              if (a.profile_id != b.profile_id) {
                return a.profile_id < b.profile_id;
              }
              return a.name < b.name;
            });

  report.total_profiles = report.profiles.size();
  report.coverage_pct =
      (report.total_profiles == 0)
          ? 0.0
          : std::clamp(100.0 * static_cast<double>(report.profiles_with_snapshots) /
                           static_cast<double>(report.total_profiles),
                       0.0, 100.0);

  return report;
}

std::string SnapshotAgeReportToJson(const SnapshotAgeReport& report) {
  std::string out;
  out.reserve(256 + report.profiles.size() * 160);

  out.append("{\"total_profiles\":");
  out.append(std::to_string(report.total_profiles));
  out.append(",\"profiles_with_snapshots\":");
  out.append(std::to_string(report.profiles_with_snapshots));
  out.append(",\"profiles_without_snapshots\":");
  out.append(std::to_string(report.profiles_without_snapshots));
  out.append(",\"total_snapshots\":");
  out.append(std::to_string(report.total_snapshots));
  out.append(",\"coverage_pct\":");
  AppendJsonDouble(out, report.coverage_pct);
  out.append(",\"profiles\":[");

  for (std::size_t i = 0; i < report.profiles.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const ProfileSnapshotAgeEntry& entry = report.profiles[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, entry.profile_id);
    out.append(",\"name\":");
    AppendJsonEscaped(out, entry.name);
    out.append(",\"snapshot_count\":");
    out.append(std::to_string(entry.snapshot_count));
    out.append(",\"latest_snapshot_id\":");
    AppendJsonEscaped(out, entry.latest_snapshot_id);
    out.append(",\"status\":");
    AppendJsonEscaped(out, entry.status);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
