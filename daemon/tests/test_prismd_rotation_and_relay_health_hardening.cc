// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening & Edge-Case Unit Tests for Native C++20 Proxy Rotation and Relay Health

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "proxy_rotation.h"
#include "relay_health.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id = "anc-01",
                                  bool deleted = false) {
  prismd::ProfileRecord rec;
  rec.id = id;
  rec.name = name;
  rec.anchor_id = anchor_id;
  rec.engine_flavor = "chromium";
  rec.created_at = "2026-12-08T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 uint16_t local_port,
                                 const std::string& upstream_scheme,
                                 const std::string& upstream_host = "proxy.example.net",
                                 uint16_t upstream_port = 8080,
                                 bool authenticated = true,
                                 const std::string& local_host = "127.0.0.1") {
  prismd::ProxyRelayInfo info;
  info.profile_id = profile_id;
  info.local_host = local_host;
  info.local_port = local_port;
  info.upstream_scheme = upstream_scheme;
  info.upstream_host = upstream_host;
  info.upstream_port = upstream_port;
  info.authenticated = authenticated;
  return info;
}

std::string MakeValidHostnameOfLength(std::size_t target_len) {
  std::string host;
  host.reserve(target_len);
  while (host.size() < target_len) {
    if (!host.empty()) {
      host.push_back('.');
    }
    const std::size_t remaining = target_len - host.size();
    const std::size_t label_len = remaining > 60 ? 60 : remaining;
    host.append(label_len, 'a');
  }
  return host;
}

bool HasIssue(const std::vector<prismd::RelayHealthIssue>& issues,
              const std::string& profile_id,
              const std::string& code) {
  for (const auto& issue : issues) {
    if (issue.profile_id == profile_id && issue.code == code) {
      return true;
    }
  }
  return false;
}

// ============================================================================
// Part 1: proxy_rotation hardening tests
// ============================================================================

void TestProxyRotationEmptyPoolAndNoProxySafety() {
  // 1. Empty profiles with non-empty orphan proxy map & orphan relays
  const std::map<std::string, std::string> orphan_map = {
      {"ghost-1", "http://u:p@proxy.example.com:8080"},
      {"ghost-2", "socks5://u:p@proxy.example.com:1080"},
  };
  const std::vector<prismd::ProxyRelayInfo> orphan_relays = {
      MakeRelay("ghost-1", 18080, "http"),
      MakeRelay("ghost-2", 18081, "socks5"),
  };

  const prismd::ProxyRotationPlan empty_map_plan =
      prismd::BuildProxyRotationPlan({}, orphan_map, 0);
  Require(empty_map_plan.total_profiles == 0,
          "empty profiles with orphan map should have total_profiles == 0");
  Require(empty_map_plan.proxied_profiles == 0,
          "empty profiles with orphan map should have proxied_profiles == 0");
  Require(empty_map_plan.direct_profiles == 0,
          "empty profiles with orphan map should have direct_profiles == 0");
  Require(empty_map_plan.unique_endpoints == 0,
          "empty profiles with orphan map should have unique_endpoints == 0");
  Require(empty_map_plan.max_profiles_per_endpoint == 0,
          "empty profiles with orphan map should have max_profiles == 0");
  Require(empty_map_plan.threshold == 1,
          "threshold 0 must clamp to 1 on map overload");
  Require(!empty_map_plan.rotation_recommended,
          "empty profiles must never recommend rotation");
  Require(empty_map_plan.clusters.empty(),
          "empty profiles must produce zero clusters");

  const prismd::ProxyRotationPlan empty_relay_plan =
      prismd::BuildProxyRotationPlan({}, orphan_relays, 0);
  Require(empty_relay_plan.total_profiles == 0 &&
              empty_relay_plan.proxied_profiles == 0 &&
              empty_relay_plan.direct_profiles == 0 &&
              empty_relay_plan.unique_endpoints == 0 &&
              empty_relay_plan.threshold == 1 &&
              !empty_relay_plan.rotation_recommended &&
              empty_relay_plan.clusters.empty(),
          "empty profiles with orphan relays must produce empty clamped plan");

  // 2. All-deleted profiles with valid proxy entries
  const std::vector<prismd::ProfileRecord> deleted_only = {
      MakeProfile("p-del-1", "Del 1", "anc-1", /*deleted=*/true),
      MakeProfile("p-del-2", "Del 2", "anc-2", /*deleted=*/true),
  };
  const std::map<std::string, std::string> deleted_map = {
      {"p-del-1", "http://a:b@shared.example.com:8080"},
      {"p-del-2", "http://c:d@shared.example.com:8080"},
  };
  const prismd::ProxyRotationPlan deleted_plan =
      prismd::BuildProxyRotationPlan(deleted_only, deleted_map, 1);
  Require(deleted_plan.total_profiles == 0 &&
              deleted_plan.proxied_profiles == 0 &&
              deleted_plan.direct_profiles == 0 &&
              deleted_plan.clusters.empty() &&
              !deleted_plan.rotation_recommended,
          "all-deleted profiles must be completely excluded");

  // 3. Active profiles with no proxies across all 3 overloads & max threshold
  const std::vector<prismd::ProfileRecord> active_profiles = {
      MakeProfile("p-1", "One"),
      MakeProfile("p-2", "Two"),
      MakeProfile("p-3", "Three"),
  };
  const prismd::ProxyRotationPlan direct_only =
      prismd::BuildProxyRotationPlan(active_profiles, 0);
  Require(direct_only.total_profiles == 3 &&
              direct_only.proxied_profiles == 0 &&
              direct_only.direct_profiles == 3 &&
              direct_only.unique_endpoints == 0 &&
              direct_only.max_profiles_per_endpoint == 0 &&
              direct_only.threshold == 1 &&
              !direct_only.rotation_recommended &&
              direct_only.clusters.empty(),
          "no-proxy active profiles must all be counted as direct");

  const prismd::ProxyRotationPlan max_thresh_plan =
      prismd::BuildProxyRotationPlan(
          active_profiles,
          std::map<std::string, std::string>{
              {"p-1", "http://node.example.com:8080"},
              {"p-2", "http://node.example.com:8080"},
              {"p-3", "http://node.example.com:8080"},
          },
          std::numeric_limits<std::size_t>::max());
  Require(max_thresh_plan.threshold == std::numeric_limits<std::size_t>::max(),
          "size_t::max threshold should be preserved without overflow");
  Require(!max_thresh_plan.rotation_recommended,
          "size_t::max threshold should not recommend rotation");
  Require(max_thresh_plan.clusters.size() == 1 &&
              !max_thresh_plan.clusters[0].over_concentrated,
          "cluster should not be over_concentrated at size_t::max threshold");
}

void TestProxyRotationNulControlCharAndOversizedHandling() {
  // Embedded NUL bytes in every URL component
  std::string nul_in_scheme = "http";
  nul_in_scheme.push_back('\0');
  nul_in_scheme.append("://proxy.example.com:8080");
  Require(prismd::NormalizeProxyEndpointKey(nul_in_scheme).empty(),
          "NUL byte in scheme must be rejected");

  std::string nul_in_creds = "http://user:pa";
  nul_in_creds.push_back('\0');
  nul_in_creds.append("ss@proxy.example.com:8080");
  Require(prismd::NormalizeProxyEndpointKey(nul_in_creds).empty(),
          "NUL byte in credentials must be rejected");

  std::string nul_in_host = "http://proxy";
  nul_in_host.push_back('\0');
  nul_in_host.append(".example.com:8080");
  Require(prismd::NormalizeProxyEndpointKey(nul_in_host).empty(),
          "NUL byte in host must be rejected");

  std::string nul_trailing = "http://proxy.example.com:8080";
  nul_trailing.push_back('\0');
  Require(prismd::NormalizeProxyEndpointKey(nul_trailing).empty(),
          "trailing NUL byte must be rejected");

  // Control characters and whitespace
  const std::vector<char> forbidden_chars = {
      '\x01', '\x07', '\x08', '\t', '\n', '\v', '\f', '\r', '\x1f', ' ', '\x7f',
  };
  for (const char ch : forbidden_chars) {
    std::string url = "http://proxy.example.com:8080";
    url.insert(url.begin() + 10, ch);
    Require(prismd::NormalizeProxyEndpointKey(url).empty(),
            "control char or whitespace in URL must be rejected");
  }

  // Oversized URL (> kMaxProxyRotationUrlLength)
  const std::string huge_user(prismd::kMaxProxyRotationUrlLength, 'u');
  const std::string oversized_url =
      "http://" + huge_user + ":p@proxy.example.com:8080";
  Require(oversized_url.size() > prismd::kMaxProxyRotationUrlLength,
          "test setup: oversized URL must exceed limit");
  Require(prismd::NormalizeProxyEndpointKey(oversized_url).empty(),
          "URL exceeding kMaxProxyRotationUrlLength must be rejected");

  // Hostname boundary: 253 valid vs 254 rejected
  const std::string max_host =
      MakeValidHostnameOfLength(prismd::kMaxProxyRotationHostnameLength);
  const std::string too_long_host =
      MakeValidHostnameOfLength(prismd::kMaxProxyRotationHostnameLength + 1);
  Require(prismd::NormalizeProxyEndpointKey("http://" + max_host + ":8080") ==
              ("http://" + max_host + ":8080"),
          "253-char hostname must be accepted");
  Require(prismd::NormalizeProxyEndpointKey("http://" + too_long_host + ":8080")
              .empty(),
          "254-char hostname must be rejected");

  // Invalid profile IDs (empty, NUL, control chars, DEL, > 256) are skipped
  std::string nul_id = "p-nul";
  nul_id.push_back('\0');
  nul_id.append("tail");

  std::string ctrl_id = "p-ctrl";
  ctrl_id.push_back('\x1f');

  std::string del_id = "p-delchar";
  del_id.push_back('\x7f');

  const std::string exact_max_id(prismd::kMaxProxyRotationIdentifierLength, 'x');
  const std::string oversized_id(prismd::kMaxProxyRotationIdentifierLength + 1,
                                 'y');

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("", "Empty ID"),
      MakeProfile(nul_id, "NUL ID"),
      MakeProfile(ctrl_id, "Ctrl ID"),
      MakeProfile("p-nl\nid", "Newline ID"),
      MakeProfile(del_id, "DEL ID"),
      MakeProfile(oversized_id, "Oversized ID"),
      MakeProfile(exact_max_id, "Exact Max ID"),
      MakeProfile("p-direct-bad-url", "Bad URL"),
  };

  std::string bad_proxy_url = "http://proxy.example.com:8080";
  bad_proxy_url.push_back('\x07');

  const std::map<std::string, std::string> proxy_map = {
      {nul_id, "http://proxy.example.com:8080"},
      {oversized_id, "http://proxy.example.com:8080"},
      {exact_max_id, "https://u:p@valid.example.com:8443"},
      {"p-direct-bad-url", bad_proxy_url},
  };

  const prismd::ProxyRotationPlan plan =
      prismd::BuildProxyRotationPlan(profiles, proxy_map, 2);
  Require(plan.total_profiles == 2,
          "only exact_max_id and p-direct-bad-url should be counted");
  Require(plan.proxied_profiles == 1,
          "exact_max_id with valid proxy should be proxied");
  Require(plan.direct_profiles == 1,
          "profile with control-char proxy URL should fall back to direct");
  Require(plan.clusters.size() == 1 &&
              plan.clusters[0].endpoint_key == "https://valid.example.com:8443" &&
              plan.clusters[0].profile_ids.size() == 1 &&
              plan.clusters[0].profile_ids[0] == exact_max_id,
          "exact 256-char profile_id must be preserved in cluster");

  // Relay overload: reject NUL/control/forbidden-char/oversized relay fields
  std::string nul_host = "proxy";
  nul_host.push_back('\0');
  nul_host.append(".net");

  const std::vector<prismd::ProfileRecord> relay_profiles = {
      MakeProfile("p-bad-scheme", "Bad Scheme"),
      MakeProfile("p-bad-host-nul", "Bad Host NUL"),
      MakeProfile("p-bad-host-at", "Bad Host At"),
      MakeProfile("p-bad-host-slash", "Bad Host Slash"),
      MakeProfile("p-bad-host-len", "Bad Host Len"),
      MakeProfile("p-zero-port", "Zero Port"),
      MakeProfile("p-ipv6-ok", "IPv6 OK"),
  };

  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-bad-scheme", 18001, "ftp", "proxy.net", 8080),
      MakeRelay("p-bad-scheme", 18002, "http\n", "proxy.net", 8080),
      MakeRelay("p-bad-host-nul", 18003, "http", nul_host, 8080),
      MakeRelay("p-bad-host-at", 18004, "http", "u:p@proxy.net", 8080),
      MakeRelay("p-bad-host-slash", 18005, "http", "proxy.net/path", 8080),
      MakeRelay("p-bad-host-len", 18006, "http", too_long_host, 8080),
      MakeRelay("p-zero-port", 18007, "http", "proxy.net", 0),
      MakeRelay("p-ipv6-ok", 18008, "SOCKS5", "2001:DB8::42", 1080),
  };

  const prismd::ProxyRotationPlan relay_plan =
      prismd::BuildProxyRotationPlan(relay_profiles, relays, 2);
  Require(relay_plan.total_profiles == 7,
          "all 7 valid relay_profiles should be counted");
  Require(relay_plan.proxied_profiles == 1,
          "only valid IPv6 relay should be counted as proxied");
  Require(relay_plan.direct_profiles == 6,
          "all 6 invalid/zero-port relays must fall back to direct");
  Require(relay_plan.clusters.size() == 1 &&
              relay_plan.clusters[0].endpoint_key ==
                  "socks5://[2001:db8::42]:1080",
          "IPv6 relay host must be bracketed and lowercased");
}

void TestProxyRotationJsonCredentialRedactionAndEscaping() {
  // Defensive JSON serialization test with directly constructed ProxyRotationPlan
  // containing raw credentials, malformed URLs with credentials, bare '@',
  // embedded URLs in profile_ids, and control/NUL characters.
  prismd::ProxyRotationPlan plan;
  plan.total_profiles = 3;
  plan.proxied_profiles = 3;
  plan.direct_profiles = 0;
  plan.unique_endpoints = 3;
  plan.max_profiles_per_endpoint = 1;
  plan.threshold = 2;
  plan.rotation_recommended = false;

  prismd::ProxyCluster c1;
  c1.endpoint_key = "HTTP://alice:SuperSecret01!@Proxy-One.Example:8080";
  c1.profile_count = 1;
  c1.over_concentrated = false;
  c1.profile_ids = {"id-1 http://bob:HiddenPass02@node.internal:3128/path"};
  plan.clusters.push_back(c1);

  prismd::ProxyCluster c2;
  c2.endpoint_key = "socks5://carol:P@ss03@bad host/extra";
  c2.profile_count = 1;
  c2.over_concentrated = false;
  std::string tricky_id = "id\"\\2\b\f\n\r\t";
  tricky_id.push_back('\0');
  tricky_id.push_back('\x01');
  tricky_id.push_back('\x1f');
  tricky_id.push_back('\x7f');
  c2.profile_ids = {tricky_id};
  plan.clusters.push_back(c2);

  prismd::ProxyCluster c3;
  c3.endpoint_key = "dave:RawLeak04@bare-host.example:9090";
  c3.profile_count = 1;
  c3.over_concentrated = false;
  c3.profile_ids = {
      "a=https://eve:Sec05@h1.test:443?k=1;b=socks5://frank:Sec06@h2.test:1080"};
  plan.clusters.push_back(c3);

  const std::string json = prismd::ProxyRotationPlanToJson(plan);

  // Verify sanitized endpoint keys
  Require(json.find(R"("endpoint_key":"http://proxy-one.example:8080")") !=
              std::string::npos,
          "valid raw URL in endpoint_key must be normalized and stripped");
  Require(json.find(R"("endpoint_key":"socks5://bad host/extra")") !=
              std::string::npos,
          "malformed URL with credentials in endpoint_key must strip userinfo");
  Require(json.find(R"("endpoint_key":"bare-host.example:9090")") !=
              std::string::npos,
          "bare user:pass@host in endpoint_key must strip prefix before '@'");

  // Verify redacted profile_ids & JSON escaping including NUL and DEL
  Require(json.find(R"("id-1 http://node.internal:3128/path")") !=
              std::string::npos,
          "embedded URL credentials in profile_id must be redacted");
  Require(json.find(R"("id\"\\2\b\f\n\r\t\u0000\u0001\u001f\u007f")") !=
              std::string::npos,
          "JSON escaping must escape quotes, backslashes, NUL, control chars, and DEL");
  Require(json.find(R"("a=https://h1.test:443?k=1;b=socks5://h2.test:1080")") !=
              std::string::npos,
          "multiple embedded URLs in a single profile_id must all be redacted");

  // Verify zero secret leakage and zero raw control characters
  const std::vector<std::string> forbidden = {
      "@",          "alice", "SuperSecret01!", "bob",   "HiddenPass02",
      "carol",      "P@ss03", "dave",          "RawLeak04", "eve",
      "Sec05",      "frank",  "Sec06",
  };
  for (const std::string& token : forbidden) {
    Require(json.find(token) == std::string::npos,
            "ProxyRotationPlanToJson must never leak credentials or '@'");
  }
  for (const char ch : json) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    Require(uch >= 0x20U && uch != 0x7FU,
            "ProxyRotationPlanToJson output must contain no raw control chars");
  }
}

void TestProxyRotationDeterminismUnderPermutations() {
  const std::vector<prismd::ProfileRecord> profiles_a = {
      MakeProfile("p-05", "Five"),
      MakeProfile("p-02", "Two"),
      MakeProfile("p-04", "Four"),
      MakeProfile("p-01", "One"),
      MakeProfile("p-03", "Three"),
      MakeProfile("p-06", "Six"),
  };
  const std::vector<prismd::ProfileRecord> profiles_b(profiles_a.rbegin(),
                                                      profiles_a.rend());

  const std::map<std::string, std::string> proxy_map = {
      {"p-01", "http://u1:p1@b.example.com:8080"},
      {"p-02", "http://u2:p2@a.example.com:8080"},
      {"p-03", "http://u3:p3@b.example.com:8080"},
      {"p-04", "http://u4:p4@a.example.com:8080"},
      {"p-05", "socks5://u5:p5@c.example.com:1080"},
      {"p-06", "socks5://u6:p6@c.example.com:1080"},
  };

  const prismd::ProxyRotationPlan plan_a =
      prismd::BuildProxyRotationPlan(profiles_a, proxy_map, 2);
  const prismd::ProxyRotationPlan plan_b =
      prismd::BuildProxyRotationPlan(profiles_b, proxy_map, 2);

  const std::string json_a = prismd::ProxyRotationPlanToJson(plan_a);
  const std::string json_b = prismd::ProxyRotationPlanToJson(plan_b);
  Require(json_a == json_b,
          "reordered profile inputs must produce byte-for-byte identical JSON");

  // All 3 clusters have size 2 -> strictly sorted by endpoint_key ascending:
  // http://a.example.com:8080, http://b.example.com:8080, socks5://c.example.com:1080
  Require(plan_a.clusters.size() == 3, "should produce 3 tied clusters");
  Require(plan_a.clusters[0].endpoint_key == "http://a.example.com:8080" &&
              plan_a.clusters[1].endpoint_key == "http://b.example.com:8080" &&
              plan_a.clusters[2].endpoint_key == "socks5://c.example.com:1080",
          "tied clusters must sort deterministically by endpoint_key ascending");
  Require(plan_a.clusters[0].profile_ids ==
              std::vector<std::string>({"p-02", "p-04"}),
          "cluster[0] profile_ids must be sorted ascending");
  Require(plan_a.clusters[1].profile_ids ==
              std::vector<std::string>({"p-01", "p-03"}),
          "cluster[1] profile_ids must be sorted ascending");
  Require(plan_a.clusters[2].profile_ids ==
              std::vector<std::string>({"p-05", "p-06"}),
          "cluster[2] profile_ids must be sorted ascending");

  // Relay overload determinism when duplicate relays exist for a profile
  const std::vector<prismd::ProxyRelayInfo> relays_dup = {
      MakeRelay("p-01", 18001, "http", "old.example.com", 8080),
      MakeRelay("p-01", 18002, "socks5", "new.example.com", 1080),
      MakeRelay("p-02", 18003, "socks5", "new.example.com", 1080),
  };
  const prismd::ProxyRotationPlan dup_relay_plan =
      prismd::BuildProxyRotationPlan(profiles_a, relays_dup, 1);
  Require(dup_relay_plan.proxied_profiles == 2 &&
              dup_relay_plan.direct_profiles == 4 &&
              dup_relay_plan.rotation_recommended &&
              dup_relay_plan.clusters.size() == 1 &&
              dup_relay_plan.clusters[0].endpoint_key ==
                  "socks5://new.example.com:1080",
          "later valid relay for same profile_id should override earlier entry");
}

// ============================================================================
// Part 2: relay_health hardening tests
// ============================================================================

void TestRelayHealthEmptyRelaySet() {
  // Both relays and profiles empty
  const prismd::RelayHealthReport both_empty =
      prismd::EvaluateRelayHealth({}, {});
  Require(both_empty.status == "healthy",
          "empty relays and profiles should be healthy");
  Require(both_empty.total_relays == 0 && both_empty.healthy_relays == 0 &&
              both_empty.orphaned_relays == 0 &&
              both_empty.authenticated_relays == 0 &&
              both_empty.unauthenticated_relays == 0 &&
              both_empty.port_conflicts == 0 && both_empty.by_scheme.empty() &&
              both_empty.issues.empty(),
          "empty relays and profiles should zero all counters");

  const std::string json = prismd::RelayHealthToJson(both_empty);
  Require(
      json ==
          R"({"status":"healthy","total_relays":0,"healthy_relays":0,"orphaned_relays":0,"authenticated_relays":0,"unauthenticated_relays":0,"port_conflicts":0,"by_scheme":{},"issues":[]})",
      "empty relay health JSON must match canonical schema");

  // Empty relays with deleted and invalid-ID profiles
  std::string bad_profile_id = "p-bad";
  bad_profile_id.push_back('\0');
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-active", "Active"),
      MakeProfile("p-del", "Deleted", "anc-1", /*deleted=*/true),
      MakeProfile(bad_profile_id, "Invalid ID"),
  };
  const prismd::RelayHealthReport no_relays =
      prismd::EvaluateRelayHealth({}, profiles);
  Require(no_relays.status == "healthy" && no_relays.total_relays == 0 &&
              no_relays.issues.empty(),
          "empty relays with arbitrary profiles must remain healthy");
}

void TestRelayHealthInvalidControlCharHostIdAndSchemeHandling() {
  // Exact boundary lengths should succeed
  const std::string max_id(prismd::kMaxRelayIdentifierLength, 'i');
  const std::string max_host =
      MakeValidHostnameOfLength(prismd::kMaxRelayHostnameLength);
  const std::string max_scheme(prismd::kMaxRelaySchemeLength, 's');

  const std::string over_id(prismd::kMaxRelayIdentifierLength + 1, 'x');
  const std::string over_host =
      MakeValidHostnameOfLength(prismd::kMaxRelayHostnameLength + 1);
  const std::string over_scheme(prismd::kMaxRelaySchemeLength + 1, 'h');

  std::string nul_id = "p-nul";
  nul_id.push_back('\0');
  nul_id.append("end");

  std::string ctrl_host = "proxy";
  ctrl_host.push_back('\x07');
  ctrl_host.append(".net");

  std::string del_local_host = "127.0.0.1";
  del_local_host.push_back('\x7f');

  std::string nul_scheme = "http";
  nul_scheme.push_back('\0');

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile(max_id, "Max Valid"),
      // Even if a profile record itself carries an invalid ID, EvaluateRelayHealth
      // must NOT treat it as active.
      MakeProfile(nul_id, "Invalid Profile Record"),
      MakeProfile("p-valid-1", "Valid 1"),
      MakeProfile("p-valid-2", "Valid 2"),
      MakeProfile("p-valid-3", "Valid 3"),
      MakeProfile("p-valid-4", "Valid 4"),
      MakeProfile("p-valid-5", "Valid 5"),
      MakeProfile("p-valid-6", "Valid 6"),
  };

  const std::vector<prismd::ProxyRelayInfo> relays = {
      // 0: Exact boundary valid relay (256-char id, 253-char host, 16-char scheme)
      MakeRelay(max_id, 21001, max_scheme, max_host, 8080, true, "127.0.0.1"),
      // 1: Valid RFC scheme punctuation (HTTP+1.1-test) and empty hosts allowed
      MakeRelay("p-valid-1", 21002, "HTTP+1.1-test", "", 8080, false, ""),
      // 2: Invalid profile_id (NUL) -> INVALID_PROFILE_ID + ORPHANED_RELAY
      MakeRelay(nul_id, 21003, "http", "proxy.net", 8080, true, "127.0.0.1"),
      // 3: Oversized profile_id (257) -> truncated to 256 in issues
      MakeRelay(over_id, 21004, "http", "proxy.net", 8080, false, "127.0.0.1"),
      // 4: Invalid upstream_scheme (starts with digit, >16, NUL)
      MakeRelay("p-valid-2", 21005, "5socks", "proxy.net", 8080, true),
      MakeRelay("p-valid-3", 21006, over_scheme, "proxy.net", 8080, false),
      MakeRelay("p-valid-4", 21007, nul_scheme, "proxy.net", 8080, true),
      // 5: Invalid upstream_host (control char, embedded '@', oversized)
      MakeRelay("p-valid-5", 21008, "http", ctrl_host, 8080, true),
      MakeRelay("p-valid-5", 21009, "http", "bob:SecretPass@proxy.net", 8080,
                false),
      MakeRelay("p-valid-5", 21010, "http", over_host, 8080, true),
      // 6: Invalid local_host (DEL char, whitespace, slash)
      MakeRelay("p-valid-6", 21011, "socks5", "proxy.net", 1080, true,
                del_local_host),
      MakeRelay("p-valid-6", 21012, "socks5", "proxy.net", 1080, false,
                "127.0.0.1 /bad"),
  };

  const prismd::RelayHealthReport report =
      prismd::EvaluateRelayHealth(relays, profiles);

  Require(report.status == "degraded", "invalid fields must degrade status");
  Require(report.total_relays == 12, "total_relays should be 12");
  Require(report.healthy_relays == 2,
          "only max-boundary relay and valid RFC scheme relay should be healthy");
  Require(report.orphaned_relays == 2,
          "nul_id and over_id relays should be counted as orphaned");
  Require(report.port_conflicts == 0, "all ports are unique");
  Require(report.authenticated_relays + report.unauthenticated_relays ==
              report.total_relays,
          "auth + unauth must equal total_relays");

  // Scheme buckets
  Require(report.by_scheme.at(max_scheme) == 1,
          "16-char valid scheme should be bucketed by name");
  Require(report.by_scheme.at("http+1.1-test") == 1,
          "RFC scheme with +, ., - should be lowercased and accepted");
  Require(report.by_scheme.at("invalid") == 3,
          "3 invalid schemes should map to invalid bucket");
  Require(report.by_scheme.at("http") == 5, "5 http relays expected");
  Require(report.by_scheme.at("socks5") == 2, "2 socks5 relays expected");

  // Verify specific issue codes
  Require(HasIssue(report.issues, nul_id, "INVALID_PROFILE_ID") &&
              HasIssue(report.issues, nul_id, "ORPHANED_RELAY"),
          "nul_id relay must emit INVALID_PROFILE_ID and ORPHANED_RELAY");

  const std::string truncated_over_id(prismd::kMaxRelayIdentifierLength, 'x');
  Require(HasIssue(report.issues, truncated_over_id, "INVALID_PROFILE_ID") &&
              HasIssue(report.issues, truncated_over_id, "ORPHANED_RELAY"),
          "oversized profile_id must be truncated to 256 chars in issues");

  Require(HasIssue(report.issues, "p-valid-2", "INVALID_SCHEME") &&
              HasIssue(report.issues, "p-valid-3", "INVALID_SCHEME") &&
              HasIssue(report.issues, "p-valid-4", "INVALID_SCHEME"),
          "invalid schemes must emit INVALID_SCHEME");
  Require(HasIssue(report.issues, "p-valid-5", "INVALID_UPSTREAM_HOST"),
          "invalid upstream_host must emit INVALID_UPSTREAM_HOST");
  Require(HasIssue(report.issues, "p-valid-6", "INVALID_LOCAL_HOST"),
          "invalid local_host must emit INVALID_LOCAL_HOST");

  // Verify embedded upstream_host credentials never appear in any issue detail
  const std::string json = prismd::RelayHealthToJson(report);
  Require(json.find("SecretPass") == std::string::npos &&
              json.find("bob:") == std::string::npos,
          "INVALID_UPSTREAM_HOST must never leak upstream_host credentials");
}

void TestRelayHealthCounterSafetyZeroPortAndDeterminism() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "One"),
      MakeProfile("p-2", "Two"),
      MakeProfile("p-3", "Three"),
  };

  // 3 relays sharing port 22000 + 3 relays on port 0 (no conflict on port 0)
  const std::vector<prismd::ProxyRelayInfo> relays_a = {
      MakeRelay("p-3", 22000, "http", "proxy.net", 8080, true),
      MakeRelay("p-1", 22000, "socks5", "proxy.net", 1080, false),
      MakeRelay("p-2", 22000, "https", "proxy.net", 8443, true),
      MakeRelay("p-1", 0, "http", "proxy.net", 8080, true),
      MakeRelay("p-2", 0, "", "proxy.net", 8080, false),
      MakeRelay("p-3", 0, "socks5", "proxy.net", 1080, true),
  };
  const std::vector<prismd::ProxyRelayInfo> relays_b(relays_a.rbegin(),
                                                     relays_a.rend());

  const prismd::RelayHealthReport rep_a =
      prismd::EvaluateRelayHealth(relays_a, profiles);
  const prismd::RelayHealthReport rep_b =
      prismd::EvaluateRelayHealth(relays_b, profiles);

  Require(rep_a.status == "degraded", "3-way port conflict must degrade");
  Require(rep_a.total_relays == 6, "total_relays should be 6");
  Require(rep_a.healthy_relays == 3,
          "all 3 port-0 relays with active profiles should be healthy");
  Require(rep_a.orphaned_relays == 0, "orphaned_relays should be 0");
  Require(rep_a.port_conflicts == 3, "3 relays on port 22000 -> 3 conflicts");
  Require(rep_a.authenticated_relays == 4, "authenticated_relays should be 4");
  Require(rep_a.unauthenticated_relays == 2,
          "unauthenticated_relays should be 2");
  Require(rep_a.issues.size() == 3, "should emit 3 PORT_CONFLICT issues");
  for (const auto& issue : rep_a.issues) {
    Require(issue.code == "PORT_CONFLICT" &&
                issue.detail == "Local port 22000 is shared by 3 relays.",
            "3-way conflict detail should report 3 relays");
  }

  // Scheme sum invariant
  std::size_t scheme_sum = 0;
  for (const auto& [scheme, count] : rep_a.by_scheme) {
    (void)scheme;
    scheme_sum += count;
  }
  Require(scheme_sum == rep_a.total_relays,
          "sum of by_scheme counts must equal total_relays");

  // Determinism across reversed relay input
  Require(prismd::RelayHealthToJson(rep_a) == prismd::RelayHealthToJson(rep_b),
          "reordered relays must produce byte-for-byte identical JSON");

  // Compound all-6-issues relay (invalid scheme, id, upstream_host, local_host,
  // orphaned, port conflict)
  std::string bad_id = "bad\x01id";
  const std::vector<prismd::ProxyRelayInfo> compound = {
      MakeRelay(bad_id, 23000, "9bad", "bad/host", 8080, false, "bad@local"),
      MakeRelay("p-1", 23000, "http", "proxy.net", 8080, true, "127.0.0.1"),
  };
  const prismd::RelayHealthReport comp_rep =
      prismd::EvaluateRelayHealth(compound, profiles);
  Require(comp_rep.status == "degraded" && comp_rep.healthy_relays == 0 &&
              comp_rep.orphaned_relays == 1 && comp_rep.port_conflicts == 2 &&
              comp_rep.issues.size() == 7,
          "compound relay should emit all 6 issues + 1 peer PORT_CONFLICT");

  // Extreme size_t::max counters serialize safely without overflow
  prismd::RelayHealthReport extreme;
  extreme.status = "degraded";
  extreme.total_relays = std::numeric_limits<std::size_t>::max();
  extreme.healthy_relays = 0;
  extreme.orphaned_relays = std::numeric_limits<std::size_t>::max();
  extreme.authenticated_relays = std::numeric_limits<std::size_t>::max();
  extreme.unauthenticated_relays = 0;
  extreme.port_conflicts = std::numeric_limits<std::size_t>::max();
  extreme.by_scheme["http"] = std::numeric_limits<std::size_t>::max();
  const std::string extreme_json = prismd::RelayHealthToJson(extreme);
  const std::string max_str =
      std::to_string(std::numeric_limits<std::size_t>::max());
  Require(extreme_json.find("\"total_relays\":" + max_str) != std::string::npos,
          "RelayHealthToJson must serialize size_t::max safely");
}

void TestRelayHealthCredentialRedactionAndJsonEscaping() {
  // 1. Live evaluation where an invalid profile_id contains embedded credentials
  //    and control characters -> redacted by SanitizeIdentifierForIssue and
  //    escaped by RelayHealthToJson.
  std::string cred_profile_id = "http://alice:TopSecret99!@corp.proxy:8080\x01";
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay(cred_profile_id, 24000, "http", "bob:LeakPass88@upstream.net",
                8080, true, "127.0.0.1"),
  };
  const prismd::RelayHealthReport eval_report =
      prismd::EvaluateRelayHealth(relays, {});
  const std::string eval_json = prismd::RelayHealthToJson(eval_report);

  Require(eval_json.find(R"("profile_id":"http://corp.proxy:8080\u0001")") !=
              std::string::npos,
          "profile_id credentials must be stripped and control char escaped");
  Require(eval_json.find("alice") == std::string::npos &&
              eval_json.find("TopSecret99!") == std::string::npos &&
              eval_json.find("bob") == std::string::npos &&
              eval_json.find("LeakPass88") == std::string::npos,
          "evaluated relay health JSON must never leak credentials");

  // 2. Direct struct injection into RelayHealthToJson covering every string
  //    field with credentials, NUL, DEL, control chars, quotes, and backslashes.
  prismd::RelayHealthReport custom;
  custom.status = "degraded http://s_user:s_pass@status.host:80/check";
  custom.total_relays = 1;
  custom.healthy_relays = 0;
  custom.orphaned_relays = 1;
  custom.authenticated_relays = 1;
  custom.unauthenticated_relays = 0;
  custom.port_conflicts = 0;

  std::string scheme_key = "socks5://k_user:k_p@ss@scheme.host:1080";
  scheme_key.push_back('\0');
  scheme_key.push_back('\x7f');
  custom.by_scheme[scheme_key] = 1;

  std::string detail = "via https://d_u1:d_p1@h1.net:443, "
                       "socks5://d_u2:d_p2@h2.net:1080?x=1 \"\\";
  detail.push_back('\0');
  detail.push_back('\x01');
  detail.push_back('\x1f');
  detail.push_back('\x7f');
  detail.append("\b\f\n\r\t");

  custom.issues.push_back(prismd::RelayHealthIssue{
      "p http://id_u:id_p@id.host:8080",
      "CODE https://c_u:c_p@code.host:443",
      detail,
  });

  const std::string json = prismd::RelayHealthToJson(custom);

  Require(json.find(R"("status":"degraded http://status.host:80/check")") !=
              std::string::npos,
          "status embedded credentials must be redacted");
  Require(json.find(R"("socks5://scheme.host:1080\u0000\u007f":1)") !=
              std::string::npos,
          "by_scheme key credentials must be redacted and NUL/DEL escaped");
  Require(json.find(R"("profile_id":"p http://id.host:8080")") !=
              std::string::npos,
          "issue profile_id embedded credentials must be redacted");
  Require(json.find(R"("code":"CODE https://code.host:443")") !=
              std::string::npos,
          "issue code embedded credentials must be redacted");
  Require(
      json.find(
          R"("detail":"via https://h1.net:443, socks5://h2.net:1080?x=1 \"\\\u0000\u0001\u001f\u007f\b\f\n\r\t")") !=
          std::string::npos,
      "issue detail must redact multiple URLs and escape all control chars");

  const std::vector<std::string> forbidden = {
      "@",      "s_user", "s_pass", "k_user", "k_p@ss", "d_u1",
      "d_p1",   "d_u2",   "d_p2",   "id_u",   "id_p",   "c_u",
      "c_p",
  };
  for (const std::string& token : forbidden) {
    Require(json.find(token) == std::string::npos,
            "RelayHealthToJson must never leak any embedded credentials or '@'");
  }
  for (const char ch : json) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    Require(uch >= 0x20U && uch != 0x7FU,
            "RelayHealthToJson output must contain no raw control chars");
  }
}

}  // namespace

int main() {
  TestProxyRotationEmptyPoolAndNoProxySafety();
  TestProxyRotationNulControlCharAndOversizedHandling();
  TestProxyRotationJsonCredentialRedactionAndEscaping();
  TestProxyRotationDeterminismUnderPermutations();

  TestRelayHealthEmptyRelaySet();
  TestRelayHealthInvalidControlCharHostIdAndSchemeHandling();
  TestRelayHealthCounterSafetyZeroPortAndDeterminism();
  TestRelayHealthCredentialRedactionAndJsonEscaping();

  std::cout << R"({"suite":"prismd_rotation_and_relay_health_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
