// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Rotation & Concentration Analyzer

#include "proxy_rotation.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "proxy_validator.h"

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool ContainsControlOrNul(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (ch == '\0' || uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool ContainsWhitespaceOrControl(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (ch == '\0' || uch <= 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::string ToLowerAscii(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (const char ch : text) {
    if (ch >= 'A' && ch <= 'Z') {
      out.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

bool IsValidIdentifier(std::string_view id) {
  return !id.empty() && id.size() <= kMaxProxyRotationIdentifierLength &&
         !ContainsControlOrNul(id);
}

bool IsValidScheme(std::string_view scheme) {
  if (scheme.empty() || scheme.size() > kMaxProxyRotationSchemeLength ||
      ContainsWhitespaceOrControl(scheme)) {
    return false;
  }
  const std::string lower = ToLowerAscii(scheme);
  return lower == "http" || lower == "https" || lower == "socks5";
}

bool IsValidHost(std::string_view host) {
  if (host.empty() || host.size() > kMaxProxyRotationHostnameLength ||
      ContainsWhitespaceOrControl(host)) {
    return false;
  }
  for (const char ch : host) {
    if (ch == '/' || ch == '?' || ch == '#' || ch == '@' || ch == '[' ||
        ch == ']') {
      return false;
    }
  }
  return true;
}

void SaturatingIncrement(std::size_t& value) {
  if (value < std::numeric_limits<std::size_t>::max()) {
    ++value;
  }
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  if (base >= kMaxJsonReserveBytes) {
    return kMaxJsonReserveBytes;
  }
  const std::size_t remaining = kMaxJsonReserveBytes - base;
  if (per_item == 0 || count > remaining / per_item) {
    return kMaxJsonReserveBytes;
  }
  return base + count * per_item;
}

std::string FormatEndpointKey(std::string_view scheme,
                              std::string_view host,
                              uint16_t port) {
  const std::string norm_scheme = ToLowerAscii(scheme);
  const std::string norm_host = ToLowerAscii(host);
  std::string key;
  key.reserve(norm_scheme.size() + 3 + norm_host.size() + 8);
  key.append(norm_scheme);
  key.append("://");
  if (norm_host.find(':') != std::string::npos) {
    key.push_back('[');
    key.append(norm_host);
    key.push_back(']');
  } else {
    key.append(norm_host);
  }
  key.push_back(':');
  key.append(std::to_string(port));
  return key;
}

bool IsAuthorityTerminator(char ch) {
  const unsigned char uch = static_cast<unsigned char>(ch);
  return uch <= 0x20U || uch == 0x7FU || ch == '/' || ch == '?' || ch == '#' ||
         ch == '"' || ch == '\'' || ch == ',' || ch == ')' || ch == '>' ||
         ch == '}' || ch == ';';
}

std::string RedactEmbeddedCredentials(std::string_view text) {
  if (text.find("://") == std::string_view::npos ||
      text.find('@') == std::string_view::npos) {
    return std::string(text);
  }

  std::string out;
  out.reserve(text.size());
  std::size_t cursor = 0;
  while (cursor < text.size()) {
    const std::size_t sep = text.find("://", cursor);
    if (sep == std::string_view::npos) {
      out.append(text.substr(cursor));
      break;
    }
    const std::size_t auth_start = sep + 3;
    out.append(text.substr(cursor, auth_start - cursor));

    std::size_t auth_end = auth_start;
    while (auth_end < text.size() && !IsAuthorityTerminator(text[auth_end])) {
      ++auth_end;
    }

    const std::string_view authority =
        text.substr(auth_start, auth_end - auth_start);
    const std::size_t at_pos = authority.rfind('@');
    if (at_pos != std::string_view::npos) {
      out.append(authority.substr(at_pos + 1));
    } else {
      out.append(authority);
    }
    cursor = auth_end;
  }
  return out;
}

std::string SanitizeEndpointKeyForJson(std::string_view raw_key) {
  if (raw_key.find('@') == std::string_view::npos) {
    return std::string(raw_key);
  }
  if (raw_key.size() <= kMaxProxyRotationUrlLength) {
    const std::string normalized =
        NormalizeProxyEndpointKey(std::string(raw_key));
    if (!normalized.empty()) {
      return normalized;
    }
  }
  const std::size_t sep = raw_key.find("://");
  const std::size_t at_pos = raw_key.rfind('@');
  if (sep != std::string_view::npos && at_pos > sep + 2) {
    std::string sanitized;
    sanitized.reserve(sep + 3 + (raw_key.size() - at_pos - 1));
    sanitized.append(raw_key.substr(0, sep + 3));
    sanitized.append(raw_key.substr(at_pos + 1));
    return sanitized;
  }
  return std::string(raw_key.substr(at_pos + 1));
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

}  // namespace

std::string NormalizeProxyEndpointKey(const std::string& raw_url) {
  if (raw_url.empty() || raw_url.size() > kMaxProxyRotationUrlLength ||
      ContainsWhitespaceOrControl(raw_url)) {
    return {};
  }
  const ProxyValidationResult parsed = ValidateProxyUrl(raw_url);
  if (!parsed.valid || parsed.port == 0 || !IsValidScheme(parsed.scheme) ||
      !IsValidHost(parsed.host)) {
    return {};
  }
  return FormatEndpointKey(parsed.scheme, parsed.host, parsed.port);
}

ProxyRotationPlan BuildProxyRotationPlan(
    const std::vector<ProfileRecord>& profiles,
    const std::map<std::string, std::string>& proxy_urls_by_profile_id,
    std::size_t concentration_threshold) {
  ProxyRotationPlan plan;
  plan.threshold = concentration_threshold < 1 ? 1 : concentration_threshold;

  std::map<std::string, std::vector<std::string>> grouped;
  for (const auto& profile : profiles) {
    if (profile.deleted || !IsValidIdentifier(profile.id)) {
      continue;
    }
    SaturatingIncrement(plan.total_profiles);

    std::string endpoint_key;
    const auto it = proxy_urls_by_profile_id.find(profile.id);
    if (it != proxy_urls_by_profile_id.end()) {
      endpoint_key = NormalizeProxyEndpointKey(it->second);
    }

    if (endpoint_key.empty()) {
      SaturatingIncrement(plan.direct_profiles);
    } else {
      SaturatingIncrement(plan.proxied_profiles);
      grouped[endpoint_key].push_back(profile.id);
    }
  }

  plan.clusters.reserve(grouped.size());
  for (auto& [endpoint_key, ids] : grouped) {
    std::sort(ids.begin(), ids.end());
    ProxyCluster cluster;
    cluster.endpoint_key = endpoint_key;
    cluster.profile_count = ids.size();
    cluster.profile_ids = std::move(ids);
    cluster.over_concentrated = cluster.profile_count > plan.threshold;
    if (cluster.profile_count > plan.max_profiles_per_endpoint) {
      plan.max_profiles_per_endpoint = cluster.profile_count;
    }
    if (cluster.over_concentrated) {
      plan.rotation_recommended = true;
    }
    plan.clusters.push_back(std::move(cluster));
  }

  std::sort(plan.clusters.begin(), plan.clusters.end(),
            [](const ProxyCluster& lhs, const ProxyCluster& rhs) {
              if (lhs.profile_count != rhs.profile_count) {
                return lhs.profile_count > rhs.profile_count;
              }
              return lhs.endpoint_key < rhs.endpoint_key;
            });

  plan.unique_endpoints = plan.clusters.size();
  return plan;
}

ProxyRotationPlan BuildProxyRotationPlan(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<ProxyRelayInfo>& relays,
    std::size_t concentration_threshold) {
  std::map<std::string, std::string> proxy_urls;
  for (const auto& relay : relays) {
    if (!IsValidIdentifier(relay.profile_id) ||
        !IsValidScheme(relay.upstream_scheme) ||
        !IsValidHost(relay.upstream_host) || relay.upstream_port == 0) {
      continue;
    }
    proxy_urls[relay.profile_id] = FormatEndpointKey(
        relay.upstream_scheme, relay.upstream_host, relay.upstream_port);
  }
  return BuildProxyRotationPlan(profiles, proxy_urls, concentration_threshold);
}

ProxyRotationPlan BuildProxyRotationPlan(
    const std::vector<ProfileRecord>& profiles,
    std::size_t concentration_threshold) {
  const std::map<std::string, std::string> empty_proxies;
  return BuildProxyRotationPlan(profiles, empty_proxies,
                                concentration_threshold);
}

std::string ProxyRotationPlanToJson(const ProxyRotationPlan& plan) {
  std::string json;
  json.reserve(ComputeSafeReserve(256U, plan.clusters.size(), 128U));
  json.append("{\"total_profiles\":");
  json.append(std::to_string(plan.total_profiles));
  json.append(",\"proxied_profiles\":");
  json.append(std::to_string(plan.proxied_profiles));
  json.append(",\"direct_profiles\":");
  json.append(std::to_string(plan.direct_profiles));
  json.append(",\"unique_endpoints\":");
  json.append(std::to_string(plan.unique_endpoints));
  json.append(",\"max_profiles_per_endpoint\":");
  json.append(std::to_string(plan.max_profiles_per_endpoint));
  json.append(",\"threshold\":");
  json.append(std::to_string(plan.threshold));
  json.append(",\"rotation_recommended\":");
  json.append(plan.rotation_recommended ? "true" : "false");
  json.append(",\"clusters\":[");

  for (std::size_t i = 0; i < plan.clusters.size(); ++i) {
    if (i > 0) {
      json.push_back(',');
    }
    const ProxyCluster& cluster = plan.clusters[i];
    json.append("{\"endpoint_key\":");
    AppendJsonEscaped(json, SanitizeEndpointKeyForJson(cluster.endpoint_key));
    json.append(",\"profile_count\":");
    json.append(std::to_string(cluster.profile_count));
    json.append(",\"over_concentrated\":");
    json.append(cluster.over_concentrated ? "true" : "false");
    json.append(",\"profile_ids\":[");
    for (std::size_t j = 0; j < cluster.profile_ids.size(); ++j) {
      if (j > 0) {
        json.push_back(',');
      }
      AppendJsonEscaped(json, RedactEmbeddedCredentials(cluster.profile_ids[j]));
    }
    json.append("]}");
  }

  json.append("]}");
  return json;
}

}  // namespace prismd
