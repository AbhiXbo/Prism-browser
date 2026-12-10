// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Profile Drift Analyzer and Proxy Rotation Planner

#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "profile_drift.h"
#include "proxy_rotation.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id,
                                  bool deleted = false) {
  prismd::ProfileRecord rec;
  rec.id = id;
  rec.name = name;
  rec.anchor_id = anchor_id;
  rec.engine_flavor = "chromium";
  rec.created_at = "2026-12-07T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::HardwareAnchor MakeAnchor(const std::string& anchor_id,
                                  const std::string& os_family,
                                  const std::string& gpu_renderer = "ANGLE",
                                  const std::string& timezone = "UTC") {
  prismd::HardwareAnchor anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = timezone;
  return anchor;
}

void TestProfileDriftEmptyFleet() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
      MakeAnchor("anchor-mac-01", "macos"),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift({}, anchors);
  Require(report.total_profiles == 0, "empty fleet total_profiles should be 0");
  Require(report.clean_profiles == 0, "empty fleet clean_profiles should be 0");
  Require(report.drifted_profiles == 0,
          "empty fleet drifted_profiles should be 0");
  Require(report.unknown_anchor_count == 0,
          "empty fleet unknown_anchor_count should be 0");
  Require(report.os_mismatch_count == 0,
          "empty fleet os_mismatch_count should be 0");
  Require(report.duplicate_seed_count == 0,
          "empty fleet duplicate_seed_count should be 0");
  Require(report.findings.empty(), "empty fleet findings should be empty");

  const std::string json = prismd::ProfileDriftReportToJson(report);
  Require(
      json ==
          R"({"total_profiles":0,"clean_profiles":0,"drifted_profiles":0,"unknown_anchor_count":0,"os_mismatch_count":0,"duplicate_seed_count":0,"findings":[]})",
      "empty fleet drift JSON should match expected canonical output");
}

void TestProfileDriftCleanWithKnownAnchors() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-win-01", "Win11"),
      MakeAnchor("anchor-mac-01", "Darwin"),
      MakeAnchor("anchor-linux-01", "Ubuntu"),
  };

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-001", "Windows Desk", "anchor-win-01"),
      MakeProfile("p-002", "MacBook Studio", "anchor-mac-01"),
      MakeProfile("p-003", "Neutral Name", "anchor-linux-01"),
      MakeProfile("p-004", "No Anchor Yet", ""),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, anchors);
  Require(report.total_profiles == 4, "clean fleet total_profiles should be 4");
  Require(report.clean_profiles == 4, "clean fleet clean_profiles should be 4");
  Require(report.drifted_profiles == 0,
          "clean fleet drifted_profiles should be 0");
  Require(report.unknown_anchor_count == 0,
          "clean fleet unknown_anchor_count should be 0");
  Require(report.os_mismatch_count == 0,
          "clean fleet os_mismatch_count should be 0");
  Require(report.duplicate_seed_count == 0,
          "clean fleet duplicate_seed_count should be 0");
  Require(report.findings.empty(), "clean fleet should have no findings");
}

void TestProfileDriftUnknownAnchor() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-001", "Windows Good", "anchor-win-01"),
      MakeProfile("p-002", "Ghost Anchor Profile", "anchor-missing-99"),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, anchors);
  Require(report.total_profiles == 2, "total_profiles should be 2");
  Require(report.clean_profiles == 1, "clean_profiles should be 1");
  Require(report.drifted_profiles == 1, "drifted_profiles should be 1");
  Require(report.unknown_anchor_count == 1, "unknown_anchor_count should be 1");
  Require(report.os_mismatch_count == 0, "os_mismatch_count should be 0");
  Require(report.duplicate_seed_count == 0, "duplicate_seed_count should be 0");
  Require(report.findings.size() == 1, "should emit exactly 1 finding");

  const prismd::DriftFinding& f = report.findings[0];
  Require(f.profile_id == "p-002", "finding profile_id should be p-002");
  Require(f.profile_name == "Ghost Anchor Profile",
          "finding profile_name should match");
  Require(f.severity == "error", "UNKNOWN_ANCHOR severity should be error");
  Require(f.code == "UNKNOWN_ANCHOR", "finding code should be UNKNOWN_ANCHOR");
  Require(f.detail.find("anchor-missing-99") != std::string::npos,
          "UNKNOWN_ANCHOR detail should mention missing anchor_id");
}

void TestProfileDriftOsMismatch() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-hw-01", "windows"),
      MakeAnchor("anchor-hw-02", "macos"),
  };

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-001", "macOS Campaign", "anchor-hw-01"),
      MakeProfile("p-002", "Ubuntu Runner", "anchor-hw-02"),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, anchors);
  Require(report.total_profiles == 2, "total_profiles should be 2");
  Require(report.clean_profiles == 0, "clean_profiles should be 0");
  Require(report.drifted_profiles == 2, "drifted_profiles should be 2");
  Require(report.unknown_anchor_count == 0, "unknown_anchor_count should be 0");
  Require(report.os_mismatch_count == 2, "os_mismatch_count should be 2");
  Require(report.duplicate_seed_count == 0, "duplicate_seed_count should be 0");
  Require(report.findings.size() == 2, "should emit 2 OS_MISMATCH findings");

  Require(report.findings[0].profile_id == "p-001",
          "first finding should be for p-001");
  Require(report.findings[0].severity == "warning",
          "OS_MISMATCH severity should be warning");
  Require(report.findings[0].code == "OS_MISMATCH",
          "first finding code should be OS_MISMATCH");
  Require(report.findings[0].detail.find("'macos'") != std::string::npos &&
              report.findings[0].detail.find("'windows'") != std::string::npos,
          "first OS_MISMATCH detail should name both profile and anchor OS");

  Require(report.findings[1].profile_id == "p-002",
          "second finding should be for p-002");
  Require(report.findings[1].code == "OS_MISMATCH",
          "second finding code should be OS_MISMATCH");
  Require(report.findings[1].detail.find("'linux'") != std::string::npos &&
              report.findings[1].detail.find("'macos'") != std::string::npos,
          "second OS_MISMATCH detail should name linux and macos");
}

void TestProfileDriftDuplicateHardwareSeed() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-shared-01", "windows"),
      MakeAnchor("anchor-unique-02", "linux"),
  };

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-001", "Win Alpha", "anchor-shared-01"),
      MakeProfile("p-002", "Win Beta", "anchor-shared-01"),
      MakeProfile("p-003", "Linux Solo", "anchor-unique-02"),
      // Also test profile with both OS_MISMATCH and DUPLICATE_HARDWARE_SEED:
      MakeProfile("p-004", "macOS Shared", "anchor-shared-01"),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, anchors);
  Require(report.total_profiles == 4, "total_profiles should be 4");
  Require(report.clean_profiles == 1, "only p-003 should be clean");
  Require(report.drifted_profiles == 3,
          "p-001, p-002, and p-004 should each count once in drifted_profiles");
  Require(report.unknown_anchor_count == 0, "unknown_anchor_count should be 0");
  Require(report.os_mismatch_count == 1,
          "p-004 should trigger 1 OS_MISMATCH finding");
  Require(report.duplicate_seed_count == 3,
          "3 profiles sharing anchor-shared-01 should produce 3 duplicate findings");
  Require(report.findings.size() == 4,
          "should emit 1 OS_MISMATCH + 3 DUPLICATE_HARDWARE_SEED findings");

  int dup_seen = 0;
  for (const auto& f : report.findings) {
    if (f.code == "DUPLICATE_HARDWARE_SEED") {
      ++dup_seen;
      Require(f.severity == "warning",
              "DUPLICATE_HARDWARE_SEED severity should be warning");
      Require(f.detail.find("anchor-shared-01") != std::string::npos,
              "duplicate finding should name shared anchor");
      Require(f.detail.find("shared across 3 profiles") != std::string::npos,
              "duplicate finding should report group size 3");
      Require(f.detail.find("(peers: ") != std::string::npos,
              "duplicate finding should list peer profile IDs");
      Require(f.detail.find(f.profile_id) == std::string::npos,
              "peer list must not include the profile's own ID");
    }
  }
  Require(dup_seen == 3, "should observe 3 DUPLICATE_HARDWARE_SEED findings");
}

void TestProfileDriftDeletedExclusion() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-active", "Win Active", "anchor-win-01", /*deleted=*/false),
      MakeProfile("p-del-dup", "Win Deleted Dup", "anchor-win-01",
                  /*deleted=*/true),
      MakeProfile("p-del-unknown", "Deleted Unknown", "anchor-nonexistent",
                  /*deleted=*/true),
      MakeProfile("p-del-mismatch", "macOS Deleted", "anchor-win-01",
                  /*deleted=*/true),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, anchors);
  Require(report.total_profiles == 1,
          "deleted profiles must be excluded from total_profiles");
  Require(report.clean_profiles == 1,
          "active profile should remain clean when duplicates are deleted");
  Require(report.drifted_profiles == 0,
          "deleted profiles must not cause drift");
  Require(report.unknown_anchor_count == 0,
          "deleted profile with unknown anchor must be ignored");
  Require(report.os_mismatch_count == 0,
          "deleted profile with OS mismatch must be ignored");
  Require(report.duplicate_seed_count == 0,
          "deleted profile sharing anchor must not trigger duplicate seed");
  Require(report.findings.empty(),
          "no findings should be emitted for deleted profiles");
}

void TestProfileDriftReportToJsonEscaping() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };

  std::string tricky_name = "macOS \"Quoted\"\\Node\t1\n";
  tricky_name.push_back('\x01');

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-\"1\"", tricky_name, "anchor-win-01"),
      MakeProfile("p-2", "Bad Anchor", "anchor\\missing"),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, anchors);
  const std::string json = prismd::ProfileDriftReportToJson(report);

  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "drift JSON must be a JSON object");
  Require(json.find('\n') == std::string::npos,
          "drift JSON must escape raw newlines");
  Require(json.find(R"("total_profiles":2,"clean_profiles":0,"drifted_profiles":2)") !=
              std::string::npos,
          "drift JSON must include accurate top-level counts");
  Require(json.find(R"("unknown_anchor_count":1,"os_mismatch_count":1,"duplicate_seed_count":0)") !=
              std::string::npos,
          "drift JSON must include accurate category counts");
  Require(json.find(R"("profile_id":"p-\"1\"")") != std::string::npos,
          "drift JSON must escape quotes in profile_id");
  Require(json.find(R"("profile_name":"macOS \"Quoted\"\\Node\t1\n\u0001")") !=
              std::string::npos,
          "drift JSON must escape quotes, backslashes, tabs, newlines, and control chars");
  Require(json.find(R"("code":"OS_MISMATCH")") != std::string::npos,
          "drift JSON must include OS_MISMATCH finding");
  Require(json.find(R"("code":"UNKNOWN_ANCHOR")") != std::string::npos,
          "drift JSON must include UNKNOWN_ANCHOR finding");
  Require(json.find(R"(anchor\\missing)") != std::string::npos,
          "drift JSON must escape backslashes in detail");
}

void TestNormalizeProxyEndpointKey() {
  // Credential stripping and lowercasing
  Require(prismd::NormalizeProxyEndpointKey(
              "HTTP://alice:SuperSecret123!@Proxy.Example.COM:8080") ==
              "http://proxy.example.com:8080",
          "should strip credentials and lowercase scheme and host");
  Require(prismd::NormalizeProxyEndpointKey(
              "SOCKS5://user01:p@ss:word@NODE-01.INTERNAL:1080/") ==
              "socks5://node-01.internal:1080",
          "should handle trailing slash and '@' in password via rfind");
  Require(prismd::NormalizeProxyEndpointKey("https://198.51.100.10:8443") ==
              "https://198.51.100.10:8443",
          "should preserve IPv4 host and port");

  // IPv6 normalization
  Require(prismd::NormalizeProxyEndpointKey(
              "HTTPS://admin:secret@[2001:DB8:0:1::ABCD]:3128") ==
              "https://[2001:db8:0:1::abcd]:3128",
          "should bracket and lowercase IPv6 host while stripping credentials");
  Require(prismd::NormalizeProxyEndpointKey("socks5://[::1]:1080") ==
              "socks5://[::1]:1080",
          "should normalize IPv6 loopback endpoint");

  // Invalid URLs must return empty string
  Require(prismd::NormalizeProxyEndpointKey("").empty(),
          "empty URL must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("proxy.example.com:8080").empty(),
          "missing scheme must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("ftp://proxy.example.com:21").empty(),
          "unsupported scheme must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://proxy.example.com").empty(),
          "missing port must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://proxy.example.com:0").empty(),
          "port 0 must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://proxy.example.com:70000").empty(),
          "out-of-range port must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://2001:db8::1:8080").empty(),
          "unbracketed IPv6 must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://[2001:db8::1:8080").empty(),
          "unclosed IPv6 bracket must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://proxy.example.com:8080/path").empty(),
          "URL with path must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://proxy.example.com:8080?x=1").empty(),
          "URL with query must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://useronly@proxy.example.com:8080").empty(),
          "credentials missing colon must normalize to empty string");
  Require(prismd::NormalizeProxyEndpointKey("http://proxy.example.com:8080 ").empty(),
          "URL with trailing space must normalize to empty string");
}

void TestProxyRotationEmptyFleetAndThresholdClamp() {
  const std::map<std::string, std::string> empty_proxies;
  const prismd::ProxyRotationPlan plan =
      prismd::BuildProxyRotationPlan({}, empty_proxies, 2);

  Require(plan.total_profiles == 0, "empty fleet total_profiles should be 0");
  Require(plan.proxied_profiles == 0,
          "empty fleet proxied_profiles should be 0");
  Require(plan.direct_profiles == 0, "empty fleet direct_profiles should be 0");
  Require(plan.unique_endpoints == 0,
          "empty fleet unique_endpoints should be 0");
  Require(plan.max_profiles_per_endpoint == 0,
          "empty fleet max_profiles_per_endpoint should be 0");
  Require(plan.threshold == 2, "threshold should be 2");
  Require(!plan.rotation_recommended,
          "empty fleet should not recommend rotation");
  Require(plan.clusters.empty(), "empty fleet clusters should be empty");

  // Threshold 0 must be clamped to 1
  const prismd::ProxyRotationPlan clamped =
      prismd::BuildProxyRotationPlan({}, empty_proxies, 0);
  Require(clamped.threshold == 1,
          "concentration_threshold=0 must be clamped to 1");

  const std::string json = prismd::ProxyRotationPlanToJson(plan);
  Require(
      json ==
          R"({"total_profiles":0,"proxied_profiles":0,"direct_profiles":0,"unique_endpoints":0,"max_profiles_per_endpoint":0,"threshold":2,"rotation_recommended":false,"clusters":[]})",
      "empty fleet proxy rotation JSON should match canonical output");
}

void TestProxyRotationMixedProxiedDirectAndDeleted() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-003", "Gamma", "a-1"),
      MakeProfile("p-001", "Alpha", "a-2"),
      MakeProfile("p-002", "Beta", "a-3"),
      MakeProfile("p-004", "Direct Missing", "a-4"),
      MakeProfile("p-005", "Direct Invalid", "a-5"),
      MakeProfile("p-del", "Deleted Profile", "a-6", /*deleted=*/true),
  };

  const std::map<std::string, std::string> proxy_urls = {
      {"p-003", "HTTP://alice:secretA@PROXY-A.EXAMPLE:8080"},
      {"p-001", "http://bob:secretB@proxy-a.example:8080/"},
      {"p-002", "socks5://carol:secretC@[2001:DB8::9]:1080"},
      {"p-005", "not-a-valid-proxy-url"},
      {"p-del", "http://deleted:secretD@proxy-a.example:8080"},
  };

  const prismd::ProxyRotationPlan plan =
      prismd::BuildProxyRotationPlan(profiles, proxy_urls, 2);

  Require(plan.total_profiles == 5, "deleted profile must be excluded");
  Require(plan.proxied_profiles == 3, "should count 3 valid proxied profiles");
  Require(plan.direct_profiles == 2,
          "missing and invalid proxy URLs should count as direct profiles");
  Require(plan.unique_endpoints == 2, "should find 2 unique normalized endpoints");
  Require(plan.max_profiles_per_endpoint == 2,
          "max_profiles_per_endpoint should be 2");
  Require(plan.threshold == 2, "threshold should be 2");
  Require(!plan.rotation_recommended,
          "2 profiles at threshold 2 must not recommend rotation");
  Require(plan.clusters.size() == 2, "should produce 2 clusters");

  // Cluster 0 has 2 profiles sorted ascending by profile_id
  Require(plan.clusters[0].endpoint_key == "http://proxy-a.example:8080",
          "largest cluster should be http://proxy-a.example:8080");
  Require(plan.clusters[0].profile_count == 2,
          "largest cluster should have 2 profiles");
  Require(!plan.clusters[0].over_concentrated,
          "2 profiles at threshold 2 should not be over_concentrated");
  Require(plan.clusters[0].profile_ids.size() == 2 &&
              plan.clusters[0].profile_ids[0] == "p-001" &&
              plan.clusters[0].profile_ids[1] == "p-003",
          "cluster profile_ids must be sorted ascending");

  // Cluster 1 has 1 IPv6 profile
  Require(plan.clusters[1].endpoint_key == "socks5://[2001:db8::9]:1080",
          "second cluster should be normalized IPv6 endpoint");
  Require(plan.clusters[1].profile_count == 1,
          "second cluster should have 1 profile");
  Require(!plan.clusters[1].over_concentrated,
          "1 profile at threshold 2 should not be over_concentrated");

  // Convenience overload treats all active profiles as direct
  const prismd::ProxyRotationPlan direct_only =
      prismd::BuildProxyRotationPlan(profiles, 2);
  Require(direct_only.total_profiles == 5,
          "direct-only overload should count 5 active profiles");
  Require(direct_only.proxied_profiles == 0,
          "direct-only overload should have 0 proxied profiles");
  Require(direct_only.direct_profiles == 5,
          "direct-only overload should count all active profiles as direct");
  Require(direct_only.clusters.empty(),
          "direct-only overload should produce no clusters");
}

void TestProxyRotationThresholdBoundaryAndRelaysOverload() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "One", "a-1"),
      MakeProfile("p-2", "Two", "a-2"),
      MakeProfile("p-3", "Three", "a-3"),
  };

  const std::map<std::string, std::string> proxy_urls = {
      {"p-1", "http://u1:pw1@edge.example.net:8000"},
      {"p-2", "http://u2:pw2@edge.example.net:8000"},
      {"p-3", "http://u3:pw3@solo.example.net:8000"},
  };

  // Boundary: threshold = 2 -> cluster of 2 is NOT over-concentrated
  const prismd::ProxyRotationPlan at_threshold =
      prismd::BuildProxyRotationPlan(profiles, proxy_urls, 2);
  Require(at_threshold.threshold == 2, "threshold should be 2");
  Require(!at_threshold.rotation_recommended,
          "max_profiles_per_endpoint == threshold (2 == 2) should NOT recommend rotation");
  Require(at_threshold.clusters.size() == 2, "should have 2 clusters");
  Require(!at_threshold.clusters[0].over_concentrated,
          "cluster of 2 with threshold 2 should have over_concentrated == false");
  Require(!at_threshold.clusters[1].over_concentrated,
          "cluster of 1 with threshold 2 should have over_concentrated == false");

  // Boundary: threshold = 1 -> cluster of 2 IS over-concentrated, cluster of 1 is NOT
  const prismd::ProxyRotationPlan over_threshold =
      prismd::BuildProxyRotationPlan(profiles, proxy_urls, 1);
  Require(over_threshold.threshold == 1, "threshold should be 1");
  Require(over_threshold.rotation_recommended,
          "cluster of 2 with threshold 1 MUST recommend rotation");
  Require(over_threshold.clusters.size() == 2, "should have 2 clusters");
  Require(over_threshold.clusters[0].endpoint_key ==
              "http://edge.example.net:8000",
          "over-concentrated cluster should sort first");
  Require(over_threshold.clusters[0].over_concentrated,
          "cluster of 2 with threshold 1 must be over_concentrated");
  Require(!over_threshold.clusters[1].over_concentrated,
          "cluster of 1 with threshold 1 must not be over_concentrated");

  // Relay overload test (including ignoring incomplete relay records)
  std::vector<prismd::ProxyRelayInfo> relays;
  prismd::ProxyRelayInfo r1;
  r1.profile_id = "p-1";
  r1.upstream_scheme = "SOCKS5";
  r1.upstream_host = "Relay.Example.ORG";
  r1.upstream_port = 1080;
  r1.authenticated = true;
  relays.push_back(r1);

  prismd::ProxyRelayInfo r2;
  r2.profile_id = "p-2";
  r2.upstream_scheme = "socks5";
  r2.upstream_host = "relay.example.org";
  r2.upstream_port = 1080;
  r2.authenticated = true;
  relays.push_back(r2);

  prismd::ProxyRelayInfo incomplete;
  incomplete.profile_id = "p-3";
  incomplete.upstream_scheme = "http";
  incomplete.upstream_host = "broken.example.org";
  incomplete.upstream_port = 0;  // invalid port -> ignored
  relays.push_back(incomplete);

  const prismd::ProxyRotationPlan relay_plan =
      prismd::BuildProxyRotationPlan(profiles, relays, 1);
  Require(relay_plan.proxied_profiles == 2,
          "relay overload should count 2 valid relays");
  Require(relay_plan.direct_profiles == 1,
          "incomplete relay record should fall back to direct");
  Require(relay_plan.rotation_recommended,
          "relay overload should recommend rotation when count > threshold");
  Require(relay_plan.clusters.size() == 1 &&
              relay_plan.clusters[0].endpoint_key ==
                  "socks5://relay.example.org:1080",
          "relay overload should normalize scheme and host");
}

void TestProxyRotationDeterministicSortingAndJsonSecretRedaction() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-06", "Six", "a-6"),
      MakeProfile("p-02", "Two", "a-2"),
      MakeProfile("p-05", "Five", "a-5"),
      MakeProfile("p-01", "One", "a-1"),
      MakeProfile("p-04", "Four", "a-4"),
      MakeProfile("p-03", "Three", "a-3"),
      MakeProfile("p-07", "Seven", "a-7"),
  };

  // Cluster sizes:
  // - socks5://z-heavy.example:1080 -> 3 profiles (p-01, p-02, p-06)
  // - http://a-tie.example:8080     -> 2 profiles (p-03, p-05)
  // - http://b-tie.example:8080     -> 2 profiles (p-04, p-07)
  const std::map<std::string, std::string> proxy_urls = {
      {"p-06", "SOCKS5://secret_user_alpha:TopSecretPass99!@Z-HEAVY.EXAMPLE:1080"},
      {"p-02", "socks5://secret_user_beta:AnotherSecret42@z-heavy.example:1080"},
      {"p-01", "socks5://secret_user_gamma:HiddenToken77@z-heavy.example:1080"},
      {"p-05", "http://cred_b1:LeakCheck111@b-tie.example:8080"},
      {"p-04", "http://cred_b2:LeakCheck222@B-TIE.EXAMPLE:8080"},
      {"p-03", "http://cred_a1:LeakCheck333@a-tie.example:8080"},
      {"p-07", "http://cred_a2:LeakCheck444@a-tie.example:8080"},
  };

  const prismd::ProxyRotationPlan plan =
      prismd::BuildProxyRotationPlan(profiles, proxy_urls, 2);

  Require(plan.total_profiles == 7, "total_profiles should be 7");
  Require(plan.proxied_profiles == 7, "proxied_profiles should be 7");
  Require(plan.direct_profiles == 0, "direct_profiles should be 0");
  Require(plan.unique_endpoints == 3, "unique_endpoints should be 3");
  Require(plan.max_profiles_per_endpoint == 3,
          "max_profiles_per_endpoint should be 3");
  Require(plan.rotation_recommended,
          "cluster with 3 profiles (> threshold 2) must recommend rotation");
  Require(plan.clusters.size() == 3, "should have 3 clusters");

  // Deterministic order: count desc, then endpoint_key asc
  Require(plan.clusters[0].endpoint_key == "socks5://z-heavy.example:1080",
          "cluster[0] must be the 3-profile cluster");
  Require(plan.clusters[0].profile_count == 3, "cluster[0] count must be 3");
  Require(plan.clusters[0].over_concentrated,
          "cluster[0] must be over_concentrated");
  Require(plan.clusters[0].profile_ids.size() == 3 &&
              plan.clusters[0].profile_ids[0] == "p-01" &&
              plan.clusters[0].profile_ids[1] == "p-02" &&
              plan.clusters[0].profile_ids[2] == "p-06",
          "cluster[0] profile_ids must be sorted ascending");

  Require(plan.clusters[1].endpoint_key == "http://a-tie.example:8080",
          "cluster[1] must break 2-profile tie by endpoint_key ascending");
  Require(plan.clusters[1].profile_count == 2, "cluster[1] count must be 2");
  Require(!plan.clusters[1].over_concentrated,
          "cluster[1] at threshold 2 must not be over_concentrated");
  Require(plan.clusters[1].profile_ids.size() == 2 &&
              plan.clusters[1].profile_ids[0] == "p-03" &&
              plan.clusters[1].profile_ids[1] == "p-07",
          "cluster[1] profile_ids must be sorted ascending");

  Require(plan.clusters[2].endpoint_key == "http://b-tie.example:8080",
          "cluster[2] must be b-tie.example");
  Require(plan.clusters[2].profile_count == 2, "cluster[2] count must be 2");
  Require(!plan.clusters[2].over_concentrated,
          "cluster[2] at threshold 2 must not be over_concentrated");
  Require(plan.clusters[2].profile_ids.size() == 2 &&
              plan.clusters[2].profile_ids[0] == "p-04" &&
              plan.clusters[2].profile_ids[1] == "p-05",
          "cluster[2] profile_ids must be sorted ascending");

  // JSON serialization & strict non-leakage of credentials/secrets
  const std::string json = prismd::ProxyRotationPlanToJson(plan);
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "rotation plan JSON must be a JSON object");
  Require(json.find(R"("total_profiles":7,"proxied_profiles":7,"direct_profiles":0,"unique_endpoints":3,"max_profiles_per_endpoint":3,"threshold":2,"rotation_recommended":true)") !=
              std::string::npos,
          "rotation plan JSON must serialize exact summary fields");
  Require(json.find(R"({"endpoint_key":"socks5://z-heavy.example:1080","profile_count":3,"over_concentrated":true,"profile_ids":["p-01","p-02","p-06"]})") !=
              std::string::npos,
          "rotation plan JSON must serialize cluster[0] accurately");
  Require(json.find(R"({"endpoint_key":"http://a-tie.example:8080","profile_count":2,"over_concentrated":false,"profile_ids":["p-03","p-07"]})") !=
              std::string::npos,
          "rotation plan JSON must serialize cluster[1] accurately");
  Require(json.find(R"({"endpoint_key":"http://b-tie.example:8080","profile_count":2,"over_concentrated":false,"profile_ids":["p-04","p-05"]})") !=
              std::string::npos,
          "rotation plan JSON must serialize cluster[2] accurately");

  // Verify NO username, password, or '@' appears anywhere in serialized JSON
  const std::vector<std::string> forbidden_secrets = {
      "@",
      "secret_user_alpha",
      "secret_user_beta",
      "secret_user_gamma",
      "TopSecretPass99!",
      "AnotherSecret42",
      "HiddenToken77",
      "cred_a1",
      "cred_a2",
      "cred_b1",
      "cred_b2",
      "LeakCheck111",
      "LeakCheck222",
      "LeakCheck333",
      "LeakCheck444",
  };
  for (const std::string& secret : forbidden_secrets) {
    Require(json.find(secret) == std::string::npos,
            "ProxyRotationPlanToJson must never leak proxy credentials or '@'");
  }
}

}  // namespace

int main() {
  TestProfileDriftEmptyFleet();
  TestProfileDriftCleanWithKnownAnchors();
  TestProfileDriftUnknownAnchor();
  TestProfileDriftOsMismatch();
  TestProfileDriftDuplicateHardwareSeed();
  TestProfileDriftDeletedExclusion();
  TestProfileDriftReportToJsonEscaping();

  TestNormalizeProxyEndpointKey();
  TestProxyRotationEmptyFleetAndThresholdClamp();
  TestProxyRotationMixedProxiedDirectAndDeleted();
  TestProxyRotationThresholdBoundaryAndRelaysOverload();
  TestProxyRotationDeterministicSortingAndJsonSecretRedaction();

  std::cout << R"({"suite":"prismd_drift_and_rotation","status":"PASS"})"
            << "\n";
  return 0;
}
