// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Snapshot Coverage Summary

#include "fleet_snapshot_coverage.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool ContainsControlBytes(std::string_view value) {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  if (base >= kMaxJsonReserveBytes) {
    return kMaxJsonReserveBytes;
  }
  const std::size_t remaining = kMaxJsonReserveBytes - base;
  if (per_item == 0U || count == 0U) {
    return base;
  }
  if (count > remaining / per_item) {
    return kMaxJsonReserveBytes;
  }
  return base + count * per_item;
}

double SanitizeDouble(double value) {
  if (!std::isfinite(value) || value == 0.0) {
    return 0.0;
  }
  return value;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHex[] = "0123456789abcdef";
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
          out.append("\\u00");
          out.push_back(kHex[(uch >> 4U) & 0x0FU]);
          out.push_back(kHex[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

void AppendJsonDouble(std::string& out, double value) {
  double safe_value = SanitizeDouble(value);
  if (std::fabs(safe_value) < 0.005) {
    safe_value = 0.0;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  out.append(oss.str());
}

}  // namespace

FleetSnapshotCoverage BuildFleetSnapshotCoverage(
    const ProfileStore& store,
    const SnapshotStore& snapshots) {
  FleetSnapshotCoverage cov{};

  const std::vector<ProfileRecord> all_profiles = store.ListProfiles();
  if (all_profiles.empty()) {
    return cov;
  }

  constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();

  for (const ProfileRecord& p : all_profiles) {
    if (p.deleted || p.id.empty() || ContainsControlBytes(p.id)) {
      continue;
    }

    if (cov.total_profiles < kMaxSize) {
      ++cov.total_profiles;
    }

    const std::vector<SnapshotRecord> profile_snapshots =
        snapshots.ListSnapshots(p.id);
    const std::size_t count = profile_snapshots.size();
    if (count > kMaxSize - cov.total_snapshots) {
      cov.total_snapshots = kMaxSize;
    } else {
      cov.total_snapshots += count;
    }

    if (count > 0U) {
      if (cov.covered_profiles < kMaxSize) {
        ++cov.covered_profiles;
      }
    } else {
      if (cov.uncovered_profiles < kMaxSize) {
        ++cov.uncovered_profiles;
      }
      cov.uncovered_profile_ids.push_back(p.id);
    }
  }

  std::sort(cov.uncovered_profile_ids.begin(),
            cov.uncovered_profile_ids.end());

  if (cov.total_profiles > 0U) {
    const double denom = static_cast<double>(cov.total_profiles);
    cov.avg_snapshots_per_profile = SanitizeDouble(
        static_cast<double>(cov.total_snapshots) / denom);
    const double raw_pct = SanitizeDouble(
        100.0 * static_cast<double>(cov.covered_profiles) / denom);
    cov.coverage_pct = std::clamp(raw_pct, 0.0, 100.0);
  }

  return cov;
}

std::string FleetSnapshotCoverageToJson(const FleetSnapshotCoverage& cov) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, cov.uncovered_profile_ids.size(), 48U));

  out.append("{\"total_profiles\":");
  out.append(std::to_string(cov.total_profiles));
  out.append(",\"covered_profiles\":");
  out.append(std::to_string(cov.covered_profiles));
  out.append(",\"uncovered_profiles\":");
  out.append(std::to_string(cov.uncovered_profiles));
  out.append(",\"total_snapshots\":");
  out.append(std::to_string(cov.total_snapshots));
  out.append(",\"avg_snapshots_per_profile\":");
  AppendJsonDouble(out, cov.avg_snapshots_per_profile);
  out.append(",\"coverage_pct\":");
  AppendJsonDouble(out, cov.coverage_pct);
  out.append(",\"uncovered_profile_ids\":[");

  for (std::size_t i = 0; i < cov.uncovered_profile_ids.size(); ++i) {
    if (i > 0U) {
      out.push_back(',');
    }
    AppendJsonEscaped(out, cov.uncovered_profile_ids[i]);
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
