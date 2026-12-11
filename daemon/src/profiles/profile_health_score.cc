// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Health Score Calculator

#include "profile_health_score.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

bool ContainsControlBytes(std::string_view value) {
  for (const char ch : value) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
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
        if (IsControlByte(uch)) {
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

void AppendJsonBool(std::string& out, bool value) {
  out.append(value ? "true" : "false");
}

void AppendFactorsArray(std::string& out,
                        const std::vector<HealthFactor>& factors) {
  out.push_back('[');
  for (std::size_t i = 0; i < factors.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    out.append("{\"code\":");
    AppendJsonEscaped(out, factors[i].code);
    out.append(",\"delta\":");
    out.append(std::to_string(factors[i].delta));
    out.append(",\"detail\":");
    AppendJsonEscaped(out, factors[i].detail);
    out.push_back('}');
  }
  out.push_back(']');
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

}  // namespace

ProfileHealthScore ComputeProfileHealthScore(
    const ProfileRecord& profile,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    const std::vector<SnapshotRecord>& snapshots,
    bool engine_registered) {
  ProfileHealthScore report;
  report.profile_id = profile.id;
  report.profile_name = profile.name;

  bool anchor_valid = false;
  if (!anchors.empty() && !profile.anchor_id.empty() &&
      !ContainsControlBytes(profile.anchor_id)) {
    for (const AnchorSummary& anchor : anchors) {
      if (!anchor.anchor_id.empty() &&
          !ContainsControlBytes(anchor.anchor_id) &&
          anchor.anchor_id == profile.anchor_id) {
        anchor_valid = true;
        break;
      }
    }
  }
  report.anchor_valid = anchor_valid;

  bool relay_active = false;
  if (!relays.empty() && !profile.id.empty() &&
      !ContainsControlBytes(profile.id)) {
    for (const ProxyRelayInfo& relay : relays) {
      if (!relay.profile_id.empty() &&
          !ContainsControlBytes(relay.profile_id) &&
          relay.profile_id == profile.id) {
        relay_active = true;
        break;
      }
    }
  }
  report.relay_active = relay_active;

  report.has_snapshot = !snapshots.empty();
  report.engine_registered = engine_registered;

  int score = 100;

  if (profile.deleted) {
    score -= 100;
    report.factors.push_back(
        HealthFactor{"PROFILE_DELETED", -100, "Profile is marked deleted."});
  }

  if (!report.anchor_valid) {
    score -= 40;
    report.factors.push_back(
        HealthFactor{"INVALID_ANCHOR", -40,
                     "Profile anchor_id is missing from the hardware anchor catalog."});
  }

  if (!report.relay_active) {
    score -= 25;
    report.factors.push_back(
        HealthFactor{"NO_PROXY_RELAY", -25,
                     "No active loopback proxy relay is bound to this profile."});
  }

  if (!report.has_snapshot) {
    score -= 15;
    report.factors.push_back(
        HealthFactor{"NO_SNAPSHOTS", -15,
                     "Profile has no recorded recovery snapshots."});
  }

  if (!report.engine_registered) {
    score -= 20;
    report.factors.push_back(
        HealthFactor{"ENGINE_UNREGISTERED", -20,
                     "Profile engine flavor is not registered in the engine registry."});
  }

  report.score = std::clamp(score, 0, 100);
  report.grade = GradeForScore(report.score);
  return report;
}

std::string ProfileHealthScoreToJson(const ProfileHealthScore& report) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, report.factors.size(), 128U));

  const int clamped_score = std::clamp(report.score, 0, 100);

  out.append("{\"profile_id\":");
  AppendJsonEscaped(out, report.profile_id);
  out.append(",\"profile_name\":");
  AppendJsonEscaped(out, report.profile_name);
  out.append(",\"score\":");
  out.append(std::to_string(clamped_score));
  out.append(",\"grade\":");
  AppendJsonEscaped(out, report.grade);
  out.append(",\"anchor_valid\":");
  AppendJsonBool(out, report.anchor_valid);
  out.append(",\"relay_active\":");
  AppendJsonBool(out, report.relay_active);
  out.append(",\"has_snapshot\":");
  AppendJsonBool(out, report.has_snapshot);
  out.append(",\"engine_registered\":");
  AppendJsonBool(out, report.engine_registered);
  out.append(",\"factors\":");
  AppendFactorsArray(out, report.factors);
  out.push_back('}');

  return out;
}

}  // namespace prismd
