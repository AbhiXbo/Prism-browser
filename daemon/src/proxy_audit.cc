// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Coverage Auditor

#include "proxy_audit.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 16U * 1024U * 1024U;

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

std::string FormatFixedPercentage(double value) {
  double safe_value =
      std::isfinite(value) ? std::clamp(value, 0.0, 100.0) : 0.0;
  if (safe_value < 0.005) {
    safe_value = 0.0;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

std::size_t SafeReserveSize(std::size_t base_bytes,
                            std::size_t item_count,
                            std::size_t bytes_per_item) {
  if (base_bytes >= kMaxJsonReserveBytes || bytes_per_item == 0U) {
    return std::min(base_bytes, kMaxJsonReserveBytes);
  }
  const std::size_t remaining = kMaxJsonReserveBytes - base_bytes;
  if (item_count > remaining / bytes_per_item) {
    return kMaxJsonReserveBytes;
  }
  return base_bytes + item_count * bytes_per_item;
}

}  // namespace

ProxyCoverageAudit AuditProxyCoverage(const ProfileStore& store,
                                      const ProxyRelayManager& relays) {
  ProxyCoverageAudit audit{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();

  std::unordered_set<std::string_view> active_relay_profile_ids;
  active_relay_profile_ids.reserve(relay_list.size());
  for (const ProxyRelayInfo& relay : relay_list) {
    if (relay.authenticated) {
      ++audit.authenticated_relays;
    } else {
      ++audit.unauthenticated_relays;
    }
    if (!relay.profile_id.empty()) {
      active_relay_profile_ids.insert(relay.profile_id);
    }
  }

  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++audit.total_active_profiles;
    if (!profile.id.empty() &&
        active_relay_profile_ids.find(profile.id) !=
            active_relay_profile_ids.end()) {
      ++audit.proxied_profiles;
    } else {
      ++audit.direct_profiles;
      audit.unprotected_profile_ids.push_back(profile.id);
    }
  }

  std::sort(audit.unprotected_profile_ids.begin(),
            audit.unprotected_profile_ids.end());

  const double coverage =
      (audit.total_active_profiles == 0)
          ? 100.0
          : (100.0 * static_cast<double>(audit.proxied_profiles) /
             static_cast<double>(audit.total_active_profiles));
  audit.coverage_pct =
      std::isfinite(coverage) ? std::clamp(coverage, 0.0, 100.0) : 0.0;

  return audit;
}

std::string ProxyCoverageAuditToJson(const ProxyCoverageAudit& audit) {
  std::string out;
  out.reserve(SafeReserveSize(256U, audit.unprotected_profile_ids.size(), 32U));

  out.append("{\"total_active_profiles\":");
  out.append(std::to_string(audit.total_active_profiles));
  out.append(",\"proxied_profiles\":");
  out.append(std::to_string(audit.proxied_profiles));
  out.append(",\"direct_profiles\":");
  out.append(std::to_string(audit.direct_profiles));
  out.append(",\"coverage_pct\":");
  out.append(FormatFixedPercentage(audit.coverage_pct));
  out.append(",\"authenticated_relays\":");
  out.append(std::to_string(audit.authenticated_relays));
  out.append(",\"unauthenticated_relays\":");
  out.append(std::to_string(audit.unauthenticated_relays));
  out.append(",\"unprotected_profile_ids\":[");

  for (std::size_t i = 0; i < audit.unprotected_profile_ids.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    AppendJsonEscaped(out, audit.unprotected_profile_ids[i]);
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
