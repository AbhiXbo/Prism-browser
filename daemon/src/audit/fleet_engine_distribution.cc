// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Engine Distribution

#include "fleet_engine_distribution.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool IsControlByte(unsigned char uch) noexcept {
  return uch < 0x20U || uch == 0x7FU;
}

bool ContainsControlBytes(std::string_view value) noexcept {
  for (const char ch : value) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

double SanitizePercentage(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double clamped = std::clamp(value, 0.0, 100.0);
  return (clamped == 0.0) ? 0.0 : clamped;
}

std::string NormalizeEngineFlavor(std::string_view raw_engine) {
  if (raw_engine.empty() || ContainsControlBytes(raw_engine)) {
    return "unknown";
  }

  std::size_t begin = 0;
  std::size_t end = raw_engine.size();
  while (begin < end && raw_engine[begin] == ' ') {
    ++begin;
  }
  while (end > begin && raw_engine[end - 1] == ' ') {
    --end;
  }

  std::string_view trimmed = raw_engine.substr(begin, end - begin);
  if (trimmed.empty()) {
    return "unknown";
  }

  std::string normalized;
  normalized.reserve(trimmed.size());
  for (const char ch : trimmed) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch >= 'A' && uch <= 'Z') {
      normalized.push_back(static_cast<char>(uch - 'A' + 'a'));
    } else {
      normalized.push_back(ch);
    }
  }

  if (normalized == "chromium" || normalized == "gecko") {
    return normalized;
  }
  return "unknown";
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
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

std::string FormatFixedDouble(double value) {
  const double safe_value = SanitizePercentage(value);
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

FleetEngineDistribution BuildFleetEngineDistribution(const ProfileStore& store) {
  FleetEngineDistribution dist{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    dist.dominant_engine = "none";
    return dist;
  }

  std::map<std::string, std::size_t> engine_counts;
  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++dist.total_profiles;

    const std::string engine = NormalizeEngineFlavor(profile.engine_flavor);
    if (engine == "chromium") {
      ++dist.chromium_count;
    } else if (engine == "gecko") {
      ++dist.gecko_count;
    }
    ++engine_counts[engine];
  }

  if (dist.total_profiles == 0) {
    dist.dominant_engine = "none";
    return dist;
  }

  dist.unique_engines = engine_counts.size();
  dist.by_engine.reserve(engine_counts.size());

  for (const auto& [engine, count] : engine_counts) {
    EngineDistributionBucket bucket{};
    bucket.engine = engine;
    bucket.count = count;
    bucket.percentage =
        (dist.total_profiles == 0)
            ? 0.0
            : SanitizePercentage(100.0 * static_cast<double>(count) /
                                 static_cast<double>(dist.total_profiles));
    dist.by_engine.push_back(std::move(bucket));
  }

  std::sort(dist.by_engine.begin(), dist.by_engine.end(),
            [](const EngineDistributionBucket& lhs,
               const EngineDistributionBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.engine < rhs.engine;
            });

  dist.dominant_engine =
      dist.by_engine.empty() ? "none" : dist.by_engine.front().engine;

  return dist;
}

std::string FleetEngineDistributionToJson(const FleetEngineDistribution& dist) {
  std::string out;
  out.reserve(256 + dist.by_engine.size() * 64);

  out.append("{\"total_profiles\":");
  out.append(std::to_string(dist.total_profiles));
  out.append(",\"unique_engines\":");
  out.append(std::to_string(dist.unique_engines));
  out.append(",\"chromium_count\":");
  out.append(std::to_string(dist.chromium_count));
  out.append(",\"gecko_count\":");
  out.append(std::to_string(dist.gecko_count));
  out.append(",\"dominant_engine\":");
  AppendJsonEscaped(out, dist.dominant_engine);
  out.append(",\"by_engine\":[");

  for (std::size_t i = 0; i < dist.by_engine.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const EngineDistributionBucket& bucket = dist.by_engine[i];
    out.append("{\"engine\":");
    AppendJsonEscaped(out, bucket.engine);
    out.append(",\"count\":");
    out.append(std::to_string(bucket.count));
    out.append(",\"percentage\":");
    out.append(FormatFixedDouble(bucket.percentage));
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
