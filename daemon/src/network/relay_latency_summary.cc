// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Relay Latency & Readiness Summary Evaluator

#include "relay_latency_summary.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;
constexpr char kHexDigits[] = "0123456789abcdef";

void SaturatingIncrement(std::size_t& counter) {
  if (counter < std::numeric_limits<std::size_t>::max()) {
    ++counter;
  }
}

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

std::string NormalizeScheme(std::string_view raw_scheme) {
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
    return {};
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
  return normalized;
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_item > 0U && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count > rem / per_item) ? rem : (count * per_item);
  }
  return total;
}

double ComputeBoundedPercentage(std::size_t numerator,
                                std::size_t denominator) {
  if (denominator == 0U) {
    return 0.0;
  }
  const std::size_t clamped_num = std::min(numerator, denominator);
  const double ratio = 100.0 * static_cast<double>(clamped_num) /
                       static_cast<double>(denominator);
  if (!std::isfinite(ratio)) {
    return 0.0;
  }
  return std::clamp(ratio, 0.0, 100.0);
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

std::string FormatFixedPercentage(double value) {
  double safe_value = std::isfinite(value) ? value : 0.0;
  safe_value = std::clamp(safe_value, 0.0, 100.0);
  if (safe_value < 0.005) {
    safe_value = 0.0;  // Avoid emitting "-0.00".
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

RelayLatencySummary BuildRelayLatencySummary(const ProfileStore& store,
                                             const ProxyRelayManager& relays) {
  RelayLatencySummary summary{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    return summary;
  }

  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();
  if (relay_list.empty()) {
    return summary;
  }

  std::unordered_map<std::string_view, const ProxyRelayInfo*> relay_by_profile;
  relay_by_profile.reserve(relay_list.size());
  for (const ProxyRelayInfo& relay : relay_list) {
    if (!relay.profile_id.empty() && !HasControlByte(relay.profile_id)) {
      relay_by_profile[relay.profile_id] = &relay;
    }
  }

  summary.relays.reserve(std::min(profiles.size(), relay_by_profile.size()));
  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted || profile.id.empty() || HasControlByte(profile.id)) {
      continue;
    }

    const auto it = relay_by_profile.find(profile.id);
    if (it == relay_by_profile.end()) {
      continue;
    }

    const ProxyRelayInfo& relay = *it->second;
    const std::string scheme = NormalizeScheme(relay.upstream_scheme);
    if (scheme == "direct") {
      continue;
    }

    SaturatingIncrement(summary.total_configured_relays);

    const bool active = relay.local_port != 0 &&
                        IsValidLocalHost(relay.local_host) &&
                        !HasControlByte(relay.upstream_scheme);
    if (active) {
      SaturatingIncrement(summary.active_relays);
    } else {
      SaturatingIncrement(summary.inactive_relays);
    }

    if (scheme == "http" || scheme == "https") {
      SaturatingIncrement(summary.http_relays);
    } else if (scheme == "socks5" || scheme == "socks5h") {
      SaturatingIncrement(summary.socks5_relays);
    }

    RelayStatusItem item{};
    item.profile_id = profile.id;
    item.scheme = scheme;
    item.active = active;
    summary.relays.push_back(std::move(item));
  }

  std::sort(summary.relays.begin(), summary.relays.end(),
            [](const RelayStatusItem& lhs, const RelayStatusItem& rhs) {
              if (lhs.profile_id != rhs.profile_id) {
                return lhs.profile_id < rhs.profile_id;
              }
              return lhs.scheme < rhs.scheme;
            });

  summary.ready_ratio_pct = ComputeBoundedPercentage(
      summary.active_relays, summary.total_configured_relays);

  return summary;
}

std::string RelayLatencySummaryToJson(const RelayLatencySummary& summary) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, summary.relays.size(), 96U));

  out.append("{\"total_configured_relays\":");
  out.append(std::to_string(summary.total_configured_relays));
  out.append(",\"active_relays\":");
  out.append(std::to_string(summary.active_relays));
  out.append(",\"inactive_relays\":");
  out.append(std::to_string(summary.inactive_relays));
  out.append(",\"http_relays\":");
  out.append(std::to_string(summary.http_relays));
  out.append(",\"socks5_relays\":");
  out.append(std::to_string(summary.socks5_relays));
  out.append(",\"ready_ratio_pct\":");
  out.append(FormatFixedPercentage(summary.ready_ratio_pct));
  out.append(",\"relays\":[");

  for (std::size_t i = 0; i < summary.relays.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const RelayStatusItem& item = summary.relays[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, item.profile_id);
    out.append(",\"scheme\":");
    AppendJsonEscaped(out, item.scheme);
    out.append(",\"active\":");
    out.append(item.active ? "true" : "false");
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
