// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Launch Readiness Matrix Aggregator

#include "fleet_readiness_matrix.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "launch_preflight.h"

namespace prismd {

namespace {

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

std::string SanitizeControlBytes(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (!IsControlByte(uch)) {
      clean.push_back(ch);
    }
  }
  return clean;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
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

void AppendJsonDouble(std::string& out, double value) {
  double safe_value =
      std::isfinite(value) ? std::clamp(value, 0.0, 100.0) : 0.0;
  if (safe_value == 0.0) {
    safe_value = 0.0;  // Avoid emitting "-0.00".
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  out.append(oss.str());
}

void AppendCountMap(std::string& out,
                    const std::map<std::string, std::size_t>& counts) {
  out.push_back('{');
  bool first = true;
  for (const auto& [code, count] : counts) {
    if (!first) {
      out.push_back(',');
    }
    first = false;
    AppendJsonEscaped(out, code);
    out.push_back(':');
    out.append(std::to_string(count));
  }
  out.push_back('}');
}

void AppendStringArray(std::string& out,
                       const std::vector<std::string>& items) {
  out.push_back('[');
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    AppendJsonEscaped(out, items[i]);
  }
  out.push_back(']');
}

}  // namespace

FleetReadinessMatrix BuildFleetReadinessMatrix(
    const ProfileStore& store,
    const ProxyRelayManager& relays,
    const std::vector<AnchorSummary>& anchors) {
  FleetReadinessMatrix matrix;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    matrix.readiness_pct = 100.0;
    return matrix;
  }

  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();
  const std::vector<RegisteredEngine> engines = store.ListEngines();

  std::set<std::string> registered_engines;
  for (const RegisteredEngine& engine : engines) {
    const std::string clean_engine = SanitizeControlBytes(engine.engine);
    if (!clean_engine.empty()) {
      registered_engines.insert(clean_engine);
    }
  }

  for (const ProfileRecord& p : profiles) {
    if (p.deleted) {
      continue;
    }
    ++matrix.total_active_profiles;

    const std::string clean_flavor = SanitizeControlBytes(p.engine_flavor);
    const bool eng_reg =
        !clean_flavor.empty() &&
        registered_engines.find(clean_flavor) != registered_engines.end();
    const LaunchPreflightReport report =
        RunLaunchPreflight(p, anchors, relay_list, eng_reg);

    if (report.ready) {
      ++matrix.ready_profiles;
    } else {
      ++matrix.blocked_profiles;
      const std::string clean_id = SanitizeControlBytes(p.id);
      matrix.blocked_profile_ids.push_back(clean_id.empty() ? "unknown"
                                                            : clean_id);
    }

    for (const PreflightCheck& blocker : report.blockers) {
      const std::string clean_code = SanitizeControlBytes(blocker.code);
      ++matrix.blocker_counts[clean_code.empty() ? "UNKNOWN_BLOCKER"
                                                 : clean_code];
    }
    for (const PreflightCheck& warning : report.warnings) {
      const std::string clean_code = SanitizeControlBytes(warning.code);
      ++matrix.warning_counts[clean_code.empty() ? "UNKNOWN_WARNING"
                                                 : clean_code];
    }
  }

  std::sort(matrix.blocked_profile_ids.begin(),
            matrix.blocked_profile_ids.end());

  if (matrix.total_active_profiles == 0) {
    matrix.readiness_pct = 100.0;
  } else {
    const double pct =
        100.0 * static_cast<double>(matrix.ready_profiles) /
        static_cast<double>(matrix.total_active_profiles);
    matrix.readiness_pct =
        std::isfinite(pct) ? std::clamp(pct, 0.0, 100.0) : 0.0;
  }

  return matrix;
}

std::string FleetReadinessMatrixToJson(const FleetReadinessMatrix& matrix) {
  std::string out;
  out.reserve(256 + (matrix.blocker_counts.size() +
                     matrix.warning_counts.size() +
                     matrix.blocked_profile_ids.size()) *
                        48);

  out.append("{\"total_active_profiles\":");
  out.append(std::to_string(matrix.total_active_profiles));
  out.append(",\"ready_profiles\":");
  out.append(std::to_string(matrix.ready_profiles));
  out.append(",\"blocked_profiles\":");
  out.append(std::to_string(matrix.blocked_profiles));
  out.append(",\"readiness_pct\":");
  AppendJsonDouble(out, matrix.readiness_pct);
  out.append(",\"blocker_counts\":");
  AppendCountMap(out, matrix.blocker_counts);
  out.append(",\"warning_counts\":");
  AppendCountMap(out, matrix.warning_counts);
  out.append(",\"blocked_profile_ids\":");
  AppendStringArray(out, matrix.blocked_profile_ids);
  out.push_back('}');

  return out;
}

}  // namespace prismd
