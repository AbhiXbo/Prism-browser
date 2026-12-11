// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Health Summary Aggregator

#include "fleet_health_summary.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "profile_health_score.h"

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

bool ContainsControlByte(std::string_view input) {
  for (const char ch : input) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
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

void AppendJsonDouble(std::string& out, double value) {
  double safe_value = std::isfinite(value) ? value : 0.0;
  if (safe_value == 0.0) {
    safe_value = 0.0;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  std::string formatted = oss.str();
  if (formatted == "-0.00") {
    formatted = "0.00";
  }
  out.append(formatted);
}

std::string ComputeFleetGrade(double average_score) {
  if (!std::isfinite(average_score)) {
    return "F";
  }
  if (average_score >= 90.0) {
    return "A";
  }
  if (average_score >= 80.0) {
    return "B";
  }
  if (average_score >= 70.0) {
    return "C";
  }
  if (average_score >= 50.0) {
    return "D";
  }
  return "F";
}

double ComputePercentage(std::size_t count, std::size_t total) {
  if (total == 0U || count == 0U) {
    return 0.0;
  }
  const std::size_t bounded = std::min(count, total);
  const double pct =
      (static_cast<double>(bounded) * 100.0) / static_cast<double>(total);
  return std::isfinite(pct) ? pct : 0.0;
}

std::int64_t SaturatingAddNonNegative(std::int64_t lhs, int rhs) {
  const std::int64_t add = static_cast<std::int64_t>(std::max(0, rhs));
  const std::int64_t max_val = std::numeric_limits<std::int64_t>::max();
  if (add > max_val - lhs) {
    return max_val;
  }
  return lhs + add;
}

void AppendBucketsArray(std::string& out,
                        const std::vector<FleetHealthBucket>& buckets) {
  out.push_back('[');
  for (std::size_t i = 0; i < buckets.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    out.append("{\"status\":");
    AppendJsonEscaped(out, buckets[i].status);
    out.append(",\"count\":");
    out.append(std::to_string(buckets[i].count));
    out.append(",\"percentage\":");
    AppendJsonDouble(out, buckets[i].percentage);
    out.push_back('}');
  }
  out.push_back(']');
}

}  // namespace

FleetHealthSummary BuildFleetHealthSummary(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors) {
  FleetHealthSummary summary;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  const std::vector<RegisteredEngine> engines = store.ListEngines();
  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();

  std::int64_t total_score = 0;

  for (const ProfileRecord& p : profiles) {
    if (p.deleted) {
      continue;
    }

    bool eng_reg = false;
    for (const RegisteredEngine& eng : engines) {
      if (eng.engine == p.engine_flavor) {
        eng_reg = true;
        break;
      }
    }

    const std::vector<SnapshotRecord> profile_snapshots =
        (p.id.empty() || ContainsControlByte(p.id))
            ? std::vector<SnapshotRecord>{}
            : snapshots.ListSnapshots(p.id);

    const ProfileHealthScore health = ComputeProfileHealthScore(
        p, anchors, relay_list, profile_snapshots, eng_reg);
    const int clamped_score = std::clamp(health.score, 0, 100);

    ++summary.total_profiles;
    total_score = SaturatingAddNonNegative(total_score, clamped_score);

    if (clamped_score >= 80) {
      ++summary.healthy_profiles;
    } else if (clamped_score >= 50) {
      ++summary.warning_profiles;
    } else {
      ++summary.critical_profiles;
    }
  }

  if (summary.total_profiles == 0U) {
    summary.average_health_score = 0.0;
    summary.fleet_grade = "N/A";
  } else {
    const double avg = static_cast<double>(total_score) /
                       static_cast<double>(summary.total_profiles);
    summary.average_health_score = std::isfinite(avg) ? avg : 0.0;
    summary.fleet_grade = ComputeFleetGrade(summary.average_health_score);
  }

  summary.status_buckets = {
      FleetHealthBucket{
          "healthy",
          summary.healthy_profiles,
          ComputePercentage(summary.healthy_profiles, summary.total_profiles)},
      FleetHealthBucket{
          "warning",
          summary.warning_profiles,
          ComputePercentage(summary.warning_profiles, summary.total_profiles)},
      FleetHealthBucket{
          "critical",
          summary.critical_profiles,
          ComputePercentage(summary.critical_profiles, summary.total_profiles)},
  };

  return summary;
}

std::string FleetHealthSummaryToJson(const FleetHealthSummary& summary) {
  std::string out;
  const std::size_t bucket_budget =
      summary.status_buckets.size() > (kMaxJsonReserveBytes / 64U)
          ? kMaxJsonReserveBytes
          : summary.status_buckets.size() * 64U;
  out.reserve(std::min<std::size_t>(256U + bucket_budget, kMaxJsonReserveBytes));

  out.append("{\"total_profiles\":");
  out.append(std::to_string(summary.total_profiles));
  out.append(",\"healthy_profiles\":");
  out.append(std::to_string(summary.healthy_profiles));
  out.append(",\"warning_profiles\":");
  out.append(std::to_string(summary.warning_profiles));
  out.append(",\"critical_profiles\":");
  out.append(std::to_string(summary.critical_profiles));
  out.append(",\"average_health_score\":");
  AppendJsonDouble(out, summary.average_health_score);
  out.append(",\"fleet_grade\":");
  AppendJsonEscaped(out, summary.fleet_grade);
  out.append(",\"status_buckets\":");
  AppendBucketsArray(out, summary.status_buckets);
  out.push_back('}');

  return out;
}

}  // namespace prismd
