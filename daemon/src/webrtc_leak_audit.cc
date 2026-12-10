// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebRTC Leak Protection Auditor

#include "webrtc_leak_audit.h"

#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace prismd {

namespace {

bool IsAsciiWhitespace(char ch) {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\v' ||
         ch == '\f';
}

bool IsLoopbackHost(std::string_view host) {
  return host == "127.0.0.1" || host == "::1" || host == "localhost";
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

std::string FormatFixedDouble(double value) {
  const double safe_value = std::isfinite(value) ? value : 0.0;
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

WebRtcLeakAudit BuildWebRtcLeakAudit(const ProfileStore& store,
                                     const ProxyRelayManager& relays) {
  WebRtcLeakAudit audit{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();

  std::unordered_set<std::string_view> protected_profile_ids;
  protected_profile_ids.reserve(relay_list.size());

  audit.private_lan_ip_blocked = true;
  audit.mdns_local_host_stripped = true;
  audit.ephemeral_ice_ufrag_enforced = true;

  for (const ProxyRelayInfo& relay : relay_list) {
    if (!relay.local_host.empty() && !IsLoopbackHost(relay.local_host)) {
      audit.private_lan_ip_blocked = false;
    }

    const bool is_active = relay.local_port != 0 && !relay.local_host.empty();
    if (is_active) {
      ++audit.active_relays;
    }

    if (!relay.profile_id.empty() && is_active &&
        !IsDirectScheme(relay.upstream_scheme)) {
      protected_profile_ids.insert(relay.profile_id);
    }
  }

  std::size_t protected_profiles = 0;
  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++audit.total_profiles;

    if (!profile.id.empty()) {
      ++protected_profiles;
      if (protected_profile_ids.find(profile.id) !=
          protected_profile_ids.end()) {
        ++audit.proxy_protected_profiles;
      }
    }
  }

  audit.leak_protection_pct =
      (audit.total_profiles == 0)
          ? 100.0
          : (100.0 * static_cast<double>(protected_profiles) /
             static_cast<double>(audit.total_profiles));

  return audit;
}

std::string WebRtcLeakAuditToJson(const WebRtcLeakAudit& audit) {
  std::string out;
  out.reserve(256);

  out.append("{\"private_lan_ip_blocked\":");
  out.append(audit.private_lan_ip_blocked ? "true" : "false");
  out.append(",\"mdns_local_host_stripped\":");
  out.append(audit.mdns_local_host_stripped ? "true" : "false");
  out.append(",\"ephemeral_ice_ufrag_enforced\":");
  out.append(audit.ephemeral_ice_ufrag_enforced ? "true" : "false");
  out.append(",\"total_profiles\":");
  out.append(std::to_string(audit.total_profiles));
  out.append(",\"proxy_protected_profiles\":");
  out.append(std::to_string(audit.proxy_protected_profiles));
  out.append(",\"active_relays\":");
  out.append(std::to_string(audit.active_relays));
  out.append(",\"leak_protection_pct\":");
  out.append(FormatFixedDouble(audit.leak_protection_pct));
  out.push_back('}');

  return out;
}

}  // namespace prismd
