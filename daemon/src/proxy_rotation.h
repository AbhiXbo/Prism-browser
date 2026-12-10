// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Rotation & Concentration Analyzer

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

inline constexpr std::size_t kMaxProxyRotationUrlLength = 2048;
inline constexpr std::size_t kMaxProxyRotationIdentifierLength = 256;
inline constexpr std::size_t kMaxProxyRotationHostnameLength = 253;
inline constexpr std::size_t kMaxProxyRotationSchemeLength = 16;

struct ProxyCluster {
  std::string endpoint_key;
  std::size_t profile_count = 0;
  std::vector<std::string> profile_ids;
  bool over_concentrated = false;
};

struct ProxyRotationPlan {
  std::size_t total_profiles = 0;
  std::size_t proxied_profiles = 0;
  std::size_t direct_profiles = 0;
  std::size_t unique_endpoints = 0;
  std::size_t max_profiles_per_endpoint = 0;
  std::size_t threshold = 2;
  bool rotation_recommended = false;
  std::vector<ProxyCluster> clusters;
};

// Normalizes a proxy URL into "scheme://host:port" (or "scheme://[ipv6]:port")
// with lowercase scheme/host and all user:pass credentials stripped.
// Rejects NUL bytes, control characters, whitespace, and oversized URLs.
// Returns an empty string if raw_url is empty or invalid.
std::string NormalizeProxyEndpointKey(const std::string& raw_url);

// Analyzes proxy concentration across active (non-deleted) profiles using an
// explicit map of profile_id -> raw proxy URL (credentials are stripped).
ProxyRotationPlan BuildProxyRotationPlan(
    const std::vector<ProfileRecord>& profiles,
    const std::map<std::string, std::string>& proxy_urls_by_profile_id,
    std::size_t concentration_threshold = 2);

// Analyzes proxy concentration across active (non-deleted) profiles using
// active ProxyRelayManager relay records.
ProxyRotationPlan BuildProxyRotationPlan(
    const std::vector<ProfileRecord>& profiles,
    const std::vector<ProxyRelayInfo>& relays,
    std::size_t concentration_threshold = 2);

// Convenience overload when no relay or proxy URL mapping is supplied
// (ProfileRecord itself does not store proxy URLs; all active profiles are
// treated as direct connections).
ProxyRotationPlan BuildProxyRotationPlan(
    const std::vector<ProfileRecord>& profiles,
    std::size_t concentration_threshold = 2);

// Serializes a ProxyRotationPlan into deterministic JSON with strict escaping
// and credential redaction.
std::string ProxyRotationPlanToJson(const ProxyRotationPlan& plan);

}  // namespace prismd
