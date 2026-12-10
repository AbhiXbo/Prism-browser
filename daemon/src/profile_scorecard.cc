// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile Scorecard Aggregator

#include "profile_scorecard.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "profile_health_score.h"

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsControlByte(unsigned char uch) noexcept {
  return uch < 0x20U || uch == 0x7FU;
}

bool HasControlBytes(std::string_view value) noexcept {
  for (const char ch : value) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::size_t SaturatingAdd(std::size_t lhs, std::size_t rhs) noexcept {
  const std::size_t max_val = std::numeric_limits<std::size_t>::max();
  if (rhs > max_val - lhs) {
    return max_val;
  }
  return lhs + rhs;
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) noexcept {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_item > 0U && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count > rem / per_item) ? rem : (count * per_item);
  }
  return total;
}

double SanitizeScore(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double clamped = std::clamp(value, 0.0, 100.0);
  return (clamped == 0.0) ? 0.0 : clamped;
}

std::string GradeForScore(int score) {
  if (score >= 90) {
    return "A";
  }
  if (score >= 80) {
    return "B";
  }
  if (score >= 70) {
    return "C";
  }
  if (score >= 60) {
    return "D";
  }
  return "F";
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHex[] = "0123456789abcdef";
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
        if (IsControlByte(uch)) {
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
  const double safe_value = SanitizeScore(value);
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  out.append(oss.str());
}

void AppendEntriesArray(std::string& out,
                        const std::vector<ScorecardEntry>& entries) {
  out.push_back('[');
  for (std::size_t i = 0; i < entries.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const int clamped_score = std::clamp(entries[i].score, 0, 100);
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, entries[i].profile_id);
    out.append(",\"name\":");
    AppendJsonEscaped(out, entries[i].name);
    out.append(",\"score\":");
    out.append(std::to_string(clamped_score));
    out.append(",\"grade\":");
    AppendJsonEscaped(out, entries[i].grade);
    out.push_back('}');
  }
  out.push_back(']');
}

}  // namespace

FleetScorecard BuildFleetScorecard(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors) {
  FleetScorecard card;
  card.grade_distribution["A"] = 0;
  card.grade_distribution["B"] = 0;
  card.grade_distribution["C"] = 0;
  card.grade_distribution["D"] = 0;
  card.grade_distribution["F"] = 0;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    card.total_active_profiles = 0;
    card.average_score = 100.0;
    return card;
  }

  const std::vector<RegisteredEngine> engines = store.ListEngines();
  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();

  std::vector<ScorecardEntry> active_entries;
  active_entries.reserve(profiles.size());
  std::int64_t total_score = 0;

  for (const ProfileRecord& p : profiles) {
    if (p.deleted) {
      continue;
    }

    bool eng_reg = false;
    if (!p.engine_flavor.empty() && !HasControlBytes(p.engine_flavor)) {
      for (const RegisteredEngine& eng : engines) {
        if (!eng.engine.empty() && !HasControlBytes(eng.engine) &&
            eng.engine == p.engine_flavor) {
          eng_reg = true;
          break;
        }
      }
    }

    const std::vector<SnapshotRecord> profile_snapshots =
        (!p.id.empty() && !HasControlBytes(p.id))
            ? snapshots.ListSnapshots(p.id)
            : std::vector<SnapshotRecord>{};

    const ProfileHealthScore health = ComputeProfileHealthScore(
        p, anchors, relay_list, profile_snapshots, eng_reg);

    ScorecardEntry entry;
    entry.profile_id = health.profile_id;
    entry.name = health.profile_name;
    entry.score = std::clamp(health.score, 0, 100);
    entry.grade = (!health.grade.empty() && !HasControlBytes(health.grade))
                      ? health.grade
                      : GradeForScore(entry.score);

    ++card.grade_distribution[entry.grade];
    total_score += static_cast<std::int64_t>(entry.score);
    active_entries.push_back(std::move(entry));
  }

  card.total_active_profiles = active_entries.size();
  if (active_entries.empty()) {
    card.average_score = 100.0;
    return card;
  }

  card.average_score = SanitizeScore(
      static_cast<double>(total_score) /
      static_cast<double>(active_entries.size()));

  std::sort(active_entries.begin(), active_entries.end(),
            [](const ScorecardEntry& lhs, const ScorecardEntry& rhs) {
              if (lhs.score != rhs.score) {
                return lhs.score > rhs.score;
              }
              return lhs.profile_id < rhs.profile_id;
            });

  const std::size_t top_count = std::min<std::size_t>(active_entries.size(), 5U);
  card.top_profiles.assign(
      active_entries.begin(),
      active_entries.begin() + static_cast<std::ptrdiff_t>(top_count));

  for (const ScorecardEntry& entry : active_entries) {
    if (entry.score < 70) {
      card.needs_attention.push_back(entry);
    }
  }

  std::sort(card.needs_attention.begin(), card.needs_attention.end(),
            [](const ScorecardEntry& lhs, const ScorecardEntry& rhs) {
              if (lhs.score != rhs.score) {
                return lhs.score < rhs.score;
              }
              return lhs.profile_id < rhs.profile_id;
            });

  return card;
}

std::string FleetScorecardToJson(const FleetScorecard& card) {
  std::string out;
  const std::size_t total_entries =
      SaturatingAdd(card.top_profiles.size(), card.needs_attention.size());
  out.reserve(ComputeSafeReserve(256U, total_entries, 96U));

  out.append("{\"total_active_profiles\":");
  out.append(std::to_string(card.total_active_profiles));
  out.append(",\"average_score\":");
  AppendJsonDouble(out, card.average_score);
  out.append(",\"grade_distribution\":{");

  bool first_grade = true;
  for (const auto& [grade, count] : card.grade_distribution) {
    if (!first_grade) {
      out.push_back(',');
    }
    first_grade = false;
    AppendJsonEscaped(out, grade);
    out.push_back(':');
    out.append(std::to_string(count));
  }

  out.append("},\"top_profiles\":");
  AppendEntriesArray(out, card.top_profiles);
  out.append(",\"needs_attention\":");
  AppendEntriesArray(out, card.needs_attention);
  out.push_back('}');

  return out;
}

}  // namespace prismd
