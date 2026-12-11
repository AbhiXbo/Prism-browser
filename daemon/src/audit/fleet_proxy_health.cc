// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Proxy Health Evaluator

#include "fleet_proxy_health.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 16U * 1024U * 1024U;

bool IsControlByte(char ch) {
  const unsigned char uch = static_cast<unsigned char>(ch);
  return uch < 0x20U || uch == 0x7FU;
}

bool HasControlByte(std::string_view value) {
  for (const char ch : value) {
    if (IsControlByte(ch)) {
      return true;
    }
  }
  return false;
}

std::string StripControlBytes(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    if (!IsControlByte(ch)) {
      clean.push_back(ch);
    }
  }
  return clean;
}

bool IsAsciiWhitespace(char ch) {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\v' ||
         ch == '\f';
}

bool IsValidLocalHost(std::string_view host) {
  if (host.empty()) {
    return false;
  }
  bool has_non_space = false;
  for (const char ch : host) {
    if (IsControlByte(ch)) {
      return false;
    }
    if (ch != ' ') {
      has_non_space = true;
    }
  }
  return has_non_space;
}

bool IsDirectScheme(std::string_view raw_scheme) {
  std::size_t begin = 0;
  std::size_t end = raw_scheme.size();
  while (begin < end && IsAsciiWhitespace(raw_scheme[begin])) {
    ++begin;
  }
  while (end > begin && IsAsciiWhitespace(raw_scheme[end - 1])) {
    --end;
  }

  std::string_view trimmed = raw_scheme.substr(begin, end - begin);
  if (HasControlByte(trimmed)) {
    return false;
  }
  const std::size_t scheme_sep = trimmed.find("://");
  if (scheme_sep != std::string_view::npos) {
    trimmed = trimmed.substr(0, scheme_sep);
  } else if (!trimmed.empty() && trimmed.back() == ':') {
    trimmed.remove_suffix(1);
  }

  std::string normalized;
  normalized.reserve(trimmed.size());
  for (const char ch : trimmed) {
    if (ch >= 'A' && ch <= 'Z') {
      normalized.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      normalized.push_back(ch);
    }
  }

  return normalized == "direct";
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

FleetProxyHealth BuildFleetProxyHealth(const ProfileStore& store,
                                       const ProxyRelayManager& relays) {
  FleetProxyHealth health{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    return health;
  }

  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();

  std::unordered_map<std::string_view, const ProxyRelayInfo*> relay_by_profile;
  relay_by_profile.reserve(relay_list.size());
  for (const ProxyRelayInfo& relay : relay_list) {
    if (!relay.profile_id.empty() && !HasControlByte(relay.profile_id)) {
      relay_by_profile[relay.profile_id] = &relay;
    }
  }

  health.profiles.reserve(profiles.size());
  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++health.total_profiles;

    ProfileProxyHealthEntry entry{};
    entry.profile_id = StripControlBytes(profile.id);
    entry.name = StripControlBytes(profile.name);

    const auto it = (profile.id.empty() || HasControlByte(profile.id))
                        ? relay_by_profile.end()
                        : relay_by_profile.find(profile.id);
    if (it == relay_by_profile.end() ||
        IsDirectScheme(it->second->upstream_scheme)) {
      entry.has_proxy = false;
      entry.relay_active = false;
      entry.status = "direct";
      ++health.direct_profiles;
    } else {
      const ProxyRelayInfo& relay = *it->second;
      entry.has_proxy = true;
      ++health.profiles_with_proxy;

      const bool active = relay.local_port != 0 &&
                          IsValidLocalHost(relay.local_host) &&
                          !HasControlByte(relay.upstream_scheme);
      entry.relay_active = active;
      if (active) {
        entry.status = "active";
        ++health.profiles_with_active_relay;
      } else {
        entry.status = "inactive";
        ++health.profiles_with_inactive_relay;
      }
    }

    health.profiles.push_back(std::move(entry));
  }

  std::sort(health.profiles.begin(), health.profiles.end(),
            [](const ProfileProxyHealthEntry& lhs,
               const ProfileProxyHealthEntry& rhs) {
              if (lhs.profile_id != rhs.profile_id) {
                return lhs.profile_id < rhs.profile_id;
              }
              return lhs.name < rhs.name;
            });

  const double coverage =
      (health.total_profiles == 0)
          ? 0.0
          : (100.0 * static_cast<double>(health.profiles_with_active_relay) /
             static_cast<double>(health.total_profiles));
  health.active_relay_coverage_pct =
      std::isfinite(coverage) ? std::clamp(coverage, 0.0, 100.0) : 0.0;

  return health;
}

std::string FleetProxyHealthToJson(const FleetProxyHealth& health) {
  std::string out;
  out.reserve(SafeReserveSize(256U, health.profiles.size(), 128U));

  out.append("{\"total_profiles\":");
  out.append(std::to_string(health.total_profiles));
  out.append(",\"profiles_with_proxy\":");
  out.append(std::to_string(health.profiles_with_proxy));
  out.append(",\"profiles_with_active_relay\":");
  out.append(std::to_string(health.profiles_with_active_relay));
  out.append(",\"profiles_with_inactive_relay\":");
  out.append(std::to_string(health.profiles_with_inactive_relay));
  out.append(",\"direct_profiles\":");
  out.append(std::to_string(health.direct_profiles));
  out.append(",\"active_relay_coverage_pct\":");
  out.append(FormatFixedPercentage(health.active_relay_coverage_pct));
  out.append(",\"profiles\":[");

  for (std::size_t i = 0; i < health.profiles.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const ProfileProxyHealthEntry& entry = health.profiles[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, entry.profile_id);
    out.append(",\"name\":");
    AppendJsonEscaped(out, entry.name);
    out.append(",\"has_proxy\":");
    out.append(entry.has_proxy ? "true" : "false");
    out.append(",\"relay_active\":");
    out.append(entry.relay_active ? "true" : "false");
    out.append(",\"status\":");
    AppendJsonEscaped(out, entry.status);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
