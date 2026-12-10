// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Snapshot Summary & JSON Serialization

#include "snapshot_summary.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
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

std::string SanitizeControlBytes(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (!IsControlByte(uch)) {
      out.push_back(ch);
    }
  }
  return out;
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
        if (IsControlByte(uch)) {
          char buf[8];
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

std::size_t SaturatingAdd(std::size_t lhs, std::size_t rhs) {
  const std::size_t max_val = std::numeric_limits<std::size_t>::max();
  if (rhs > max_val - lhs) {
    return max_val;
  }
  return lhs + rhs;
}

}  // namespace

FleetSnapshotSummary SummarizeFleetSnapshots(const ProfileStore& store,
                                             const SnapshotStore& snapshots) {
  FleetSnapshotSummary summary{};
  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    return summary;
  }

  for (const auto& p : profiles) {
    if (p.deleted) {
      continue;
    }

    const std::string profile_key = SanitizeControlBytes(p.id);
    if (profile_key.empty() ||
        summary.by_profile.find(profile_key) != summary.by_profile.end()) {
      continue;
    }

    summary.total_active_profiles =
        SaturatingAdd(summary.total_active_profiles, 1U);
    const std::vector<SnapshotRecord> list = snapshots.ListSnapshots(p.id);
    const std::size_t count = list.size();

    summary.by_profile[profile_key] = count;
    summary.total_snapshots = SaturatingAdd(summary.total_snapshots, count);
    if (count > 0U) {
      summary.profiles_with_snapshots =
          SaturatingAdd(summary.profiles_with_snapshots, 1U);
    } else {
      summary.profiles_without_snapshots =
          SaturatingAdd(summary.profiles_without_snapshots, 1U);
    }
    if (count > summary.max_snapshots_per_profile) {
      summary.max_snapshots_per_profile = count;
    }

    for (const auto& snap : list) {
      const std::string created_at = SanitizeControlBytes(snap.created_at);
      if (created_at.empty()) {
        continue;
      }
      if (summary.oldest_snapshot_at.empty() ||
          created_at < summary.oldest_snapshot_at) {
        summary.oldest_snapshot_at = created_at;
      }
      if (summary.newest_snapshot_at.empty() ||
          created_at > summary.newest_snapshot_at) {
        summary.newest_snapshot_at = created_at;
      }
    }
  }

  return summary;
}

std::string SnapshotSummaryToJson(const FleetSnapshotSummary& summary) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, summary.by_profile.size(), 48U));

  out.append("{\"total_active_profiles\":");
  out.append(std::to_string(summary.total_active_profiles));
  out.append(",\"profiles_with_snapshots\":");
  out.append(std::to_string(summary.profiles_with_snapshots));
  out.append(",\"profiles_without_snapshots\":");
  out.append(std::to_string(summary.profiles_without_snapshots));
  out.append(",\"total_snapshots\":");
  out.append(std::to_string(summary.total_snapshots));
  out.append(",\"max_snapshots_per_profile\":");
  out.append(std::to_string(summary.max_snapshots_per_profile));
  out.append(",\"oldest_snapshot_at\":");
  AppendJsonEscaped(out, summary.oldest_snapshot_at);
  out.append(",\"newest_snapshot_at\":");
  AppendJsonEscaped(out, summary.newest_snapshot_at);
  out.append(",\"by_profile\":{");

  bool first = true;
  for (const auto& [profile_id, count] : summary.by_profile) {
    if (!first) {
      out.push_back(',');
    }
    first = false;
    AppendJsonEscaped(out, profile_id);
    out.push_back(':');
    out.append(std::to_string(count));
  }

  out.append("}}");
  return out;
}

}  // namespace prismd
