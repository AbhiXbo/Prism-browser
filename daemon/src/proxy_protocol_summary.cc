// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Protocol Summary

#include "proxy_protocol_summary.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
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

bool ContainsControlBytes(std::string_view value) {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::string ClassifyProxyScheme(std::string_view raw_scheme) {
  if (raw_scheme.empty() || ContainsControlBytes(raw_scheme)) {
    return "other";
  }

  std::size_t begin = 0;
  std::size_t end = raw_scheme.size();
  while (begin < end && raw_scheme[begin] == ' ') {
    ++begin;
  }
  while (end > begin && raw_scheme[end - 1] == ' ') {
    --end;
  }

  std::string_view trimmed = raw_scheme.substr(begin, end - begin);
  const std::size_t scheme_sep = trimmed.find("://");
  if (scheme_sep != std::string_view::npos) {
    trimmed = trimmed.substr(0, scheme_sep);
  } else if (!trimmed.empty() && trimmed.back() == ':') {
    trimmed.remove_suffix(1);
  }

  if (trimmed.empty()) {
    return "other";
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

  if (normalized == "http" || normalized == "https" ||
      normalized == "socks5" || normalized == "socks5h" ||
      normalized == "direct") {
    return normalized;
  }
  return "other";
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

ProxyProtocolSummary BuildProxyProtocolSummary(const ProfileStore& store,
                                               const ProxyRelayManager& relays) {
  ProxyProtocolSummary summary{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  const std::vector<ProxyRelayInfo> relay_list = relays.ListRelays();

  summary.active_relays = relay_list.size();

  if (profiles.empty()) {
    return summary;
  }

  std::unordered_map<std::string_view, std::string_view> relay_scheme_by_profile;
  if (!relay_list.empty()) {
    relay_scheme_by_profile.reserve(relay_list.size());
    for (const ProxyRelayInfo& relay : relay_list) {
      if (!relay.profile_id.empty() && !ContainsControlBytes(relay.profile_id)) {
        relay_scheme_by_profile[relay.profile_id] = relay.upstream_scheme;
      }
    }
  }

  std::map<std::string, std::size_t> protocol_counts;
  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    SaturatingIncrement(summary.total_profiles);

    const auto it =
        (profile.id.empty() || ContainsControlBytes(profile.id) ||
         relay_scheme_by_profile.empty())
            ? relay_scheme_by_profile.end()
            : relay_scheme_by_profile.find(profile.id);
    if (it == relay_scheme_by_profile.end()) {
      SaturatingIncrement(summary.profiles_without_proxy);
      SaturatingIncrement(protocol_counts["direct"]);
    } else {
      const std::string protocol = ClassifyProxyScheme(it->second);
      if (protocol == "direct") {
        SaturatingIncrement(summary.profiles_without_proxy);
      } else {
        SaturatingIncrement(summary.profiles_with_proxy);
      }
      SaturatingIncrement(protocol_counts[protocol]);
    }
  }

  if (summary.total_profiles == 0) {
    return summary;
  }

  summary.relay_coverage_pct = ComputeBoundedPercentage(
      summary.profiles_with_proxy, summary.total_profiles);

  summary.by_protocol.reserve(protocol_counts.size());
  for (const auto& [protocol, count] : protocol_counts) {
    ProxyProtocolBucket bucket{};
    bucket.protocol = protocol;
    bucket.count = count;
    bucket.percentage =
        ComputeBoundedPercentage(count, summary.total_profiles);
    summary.by_protocol.push_back(std::move(bucket));
  }

  std::sort(summary.by_protocol.begin(), summary.by_protocol.end(),
            [](const ProxyProtocolBucket& lhs, const ProxyProtocolBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.protocol < rhs.protocol;
            });

  return summary;
}

std::string ProxyProtocolSummaryToJson(const ProxyProtocolSummary& summary) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, summary.by_protocol.size(), 64U));

  out.append("{\"total_profiles\":");
  out.append(std::to_string(summary.total_profiles));
  out.append(",\"profiles_with_proxy\":");
  out.append(std::to_string(summary.profiles_with_proxy));
  out.append(",\"profiles_without_proxy\":");
  out.append(std::to_string(summary.profiles_without_proxy));
  out.append(",\"active_relays\":");
  out.append(std::to_string(summary.active_relays));
  out.append(",\"relay_coverage_pct\":");
  out.append(FormatFixedPercentage(summary.relay_coverage_pct));
  out.append(",\"by_protocol\":[");

  for (std::size_t i = 0; i < summary.by_protocol.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const ProxyProtocolBucket& bucket = summary.by_protocol[i];
    out.append("{\"protocol\":");
    AppendJsonEscaped(out, bucket.protocol);
    out.append(",\"count\":");
    out.append(std::to_string(bucket.count));
    out.append(",\"percentage\":");
    out.append(FormatFixedPercentage(bucket.percentage));
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
