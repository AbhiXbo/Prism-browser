// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Edge-Case Unit Tests for ProxyBulkParser, ProxyRotation,
// LaunchPreflight, and AuditVerifyReport

#include "../src/anchors/anchor_catalog.h"
#include "../src/audit/audit_ledger.h"
#include "../src/audit/audit_verify_report.h"
#include "../src/core/launch_preflight.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_bulk_parser.h"
#include "../src/network/proxy_relay.h"
#include "../src/network/proxy_rotation.h"

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

bool HasRawControlChar(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    if (uc < 0x20U || uc == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool HasCheckCode(const std::vector<prismd::PreflightCheck>& checks,
                  std::string_view code,
                  std::string_view severity) {
  for (const auto& check : checks) {
    if (check.code == code && check.severity == severity) {
      return true;
    }
  }
  return false;
}

class ScopedTempDir {
 public:
  explicit ScopedTempDir(std::string_view prefix) {
    static std::atomic<uint64_t> counter{0};
    const auto now_ns =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream name;
    name << prefix << '_' << static_cast<long long>(::getpid()) << '_' << now_ns
         << '_' << seq;
    path_ = std::filesystem::temp_directory_path() / name.str();
    std::error_code ec;
    std::filesystem::create_directories(path_, ec);
    PRISM_REQUIRE(!ec);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

void TestProxyBulkParserEdgeCases() {
  // 1. Empty, whitespace-only, and comment-only inputs.
  {
    const auto empty_res = prismd::ParseBulkProxyList("");
    PRISM_REQUIRE(empty_res.entries.empty());
    PRISM_REQUIRE(empty_res.skipped_lines == 0);

    const auto ws_comments = prismd::ParseBulkProxyList(
        "   \r\n\t\n# leading comment\r\n   # indented comment\n\n");
    PRISM_REQUIRE(ws_comments.entries.empty());
    PRISM_REQUIRE(ws_comments.skipped_lines == 0);
  }

  // 2. Oversized payload (> kMaxBulkProxyInputBytes) and NUL-byte injection.
  {
    const std::string oversized(prismd::kMaxBulkProxyInputBytes + 1U, 'a');
    const auto over_res = prismd::ParseBulkProxyList(oversized);
    PRISM_REQUIRE(over_res.entries.empty());
    PRISM_REQUIRE(over_res.skipped_lines == 1);

    const std::string nul_payload("http://127.0.0.1:8080\0http://127.0.0.1:8081",
                                  43);
    const auto nul_res = prismd::ParseBulkProxyList(nul_payload);
    PRISM_REQUIRE(nul_res.entries.empty());
    PRISM_REQUIRE(nul_res.skipped_lines == 1);
  }

  // 3. Out-of-range ports, malformed ports, unsupported schemes, and bad hosts.
  {
    const std::vector<std::string> invalid_lines = {
        "http://proxy.local",
        "http://proxy.local:",
        "http://proxy.local:0",
        "http://proxy.local:65536",
        "http://proxy.local:99999",
        "http://proxy.local:4294967296",
        "http://proxy.local:-1",
        "http://proxy.local:+80",
        "http://proxy.local:80a",
        "http://proxy.local:abc",
        "http://[::1]",
        "http://[::1]:",
        "http://[::1]:0",
        "http://[::1]:65536",
        "https://proxy.local:443",
        "ftp://proxy.local:21",
        "socks4://proxy.local:1080",
        "ws://proxy.local:8080",
        "http://proxy.local:8080/path",
        "http://proxy.local:8080//",
        "http://@proxy.local:8080",
        "http://useronly@proxy.local:8080",
        "http://:secret@proxy.local:8080",
        "http://[]:8080",
        "http://[::1:8080",
        "http://a:b:8080",
        "http://" + std::string(prismd::kMaxProxyHostnameBytes + 1U, 'h') +
            ":8080",
        "proxy.local",
        "proxy.local:0",
        "proxy.local:65536",
        "proxy.local:8080:useronly",
        "proxy.local:8080::pass",
        "proxy.local:8080/extra",
        "user:pass@proxy.local:8080",
        "[::1]:0",
        "[::1]:65536",
        "[]:8080",
        "[::1:8080",
        std::string("http://bad\x01host:8080"),
        std::string("http://bad\x7fhost:8080"),
    };

    std::string combined;
    for (const auto& line : invalid_lines) {
      combined += line;
      combined += "\r\n";
    }
    const auto res = prismd::ParseBulkProxyList(combined);
    PRISM_REQUIRE(res.entries.empty());
    PRISM_REQUIRE(res.skipped_lines == invalid_lines.size());
  }

  // 4. Valid boundary ports (1, 65535), max hostname length (253), IPv6,
  //    case-insensitive schemes, auth variants, and determinism.
  {
    const std::string max_host(prismd::kMaxProxyHostnameBytes, 'h');
    const std::string mixed =
        "# mixed bulk list\r\n"
        "  HTTP://alice:s3cr3t@proxy-a.local:1/  \r\n"
        "SoCkS5://ops:p@ss:word@[2001:db8::1]:65535\n"
        "http://empty_pass:@127.0.0.1:3128\n"
        "10.0.0.5:8080\n"
        "10.0.0.6:9050:bob:tok3n:extra\n"
        "[::1]:1080:carol:pw\n"
        "http://" + max_host + ":8080\n"
        "bad-line-no-port\n"
        "socks5://bad-port.local:65536\n";

    const auto r1 = prismd::ParseBulkProxyList(mixed);
    const auto r2 = prismd::ParseBulkProxyList(mixed);

    PRISM_REQUIRE(r1.skipped_lines == 2);
    PRISM_REQUIRE(r1.entries.size() == 7);

    PRISM_REQUIRE(r1.entries[0].scheme == "http");
    PRISM_REQUIRE(r1.entries[0].host == "proxy-a.local");
    PRISM_REQUIRE(r1.entries[0].port == 1);
    PRISM_REQUIRE(r1.entries[0].username == "alice");
    PRISM_REQUIRE(r1.entries[0].password == "s3cr3t");

    PRISM_REQUIRE(r1.entries[1].scheme == "socks5");
    PRISM_REQUIRE(r1.entries[1].host == "2001:db8::1");
    PRISM_REQUIRE(r1.entries[1].port == 65535);
    PRISM_REQUIRE(r1.entries[1].username == "ops");
    PRISM_REQUIRE(r1.entries[1].password == "p@ss:word");

    PRISM_REQUIRE(r1.entries[2].scheme == "http");
    PRISM_REQUIRE(r1.entries[2].host == "127.0.0.1");
    PRISM_REQUIRE(r1.entries[2].port == 3128);
    PRISM_REQUIRE(r1.entries[2].username == "empty_pass");
    PRISM_REQUIRE(r1.entries[2].password.empty());

    PRISM_REQUIRE(r1.entries[3].scheme == "http");
    PRISM_REQUIRE(r1.entries[3].host == "10.0.0.5");
    PRISM_REQUIRE(r1.entries[3].port == 8080);
    PRISM_REQUIRE(r1.entries[3].username.empty());
    PRISM_REQUIRE(r1.entries[3].password.empty());

    PRISM_REQUIRE(r1.entries[4].scheme == "http");
    PRISM_REQUIRE(r1.entries[4].host == "10.0.0.6");
    PRISM_REQUIRE(r1.entries[4].port == 9050);
    PRISM_REQUIRE(r1.entries[4].username == "bob");
    PRISM_REQUIRE(r1.entries[4].password == "tok3n:extra");

    PRISM_REQUIRE(r1.entries[5].scheme == "http");
    PRISM_REQUIRE(r1.entries[5].host == "::1");
    PRISM_REQUIRE(r1.entries[5].port == 1080);
    PRISM_REQUIRE(r1.entries[5].username == "carol");
    PRISM_REQUIRE(r1.entries[5].password == "pw");

    PRISM_REQUIRE(r1.entries[6].scheme == "http");
    PRISM_REQUIRE(r1.entries[6].host == max_host);
    PRISM_REQUIRE(r1.entries[6].port == 8080);

    // Determinism verification.
    PRISM_REQUIRE(r1.skipped_lines == r2.skipped_lines);
    PRISM_REQUIRE(r1.entries.size() == r2.entries.size());
    for (std::size_t i = 0; i < r1.entries.size(); ++i) {
      PRISM_REQUIRE(r1.entries[i].scheme == r2.entries[i].scheme);
      PRISM_REQUIRE(r1.entries[i].host == r2.entries[i].host);
      PRISM_REQUIRE(r1.entries[i].port == r2.entries[i].port);
      PRISM_REQUIRE(r1.entries[i].username == r2.entries[i].username);
      PRISM_REQUIRE(r1.entries[i].password == r2.entries[i].password);
    }
  }
}

void TestProxyRotationEdgeCases() {
  // 1. NormalizeProxyEndpointKey invalid, boundary, and normalization cases.
  {
    const std::string over_url =
        "http://127.0.0.1:8080" +
        std::string(prismd::kMaxProxyRotationUrlLength, 'a');
    const std::vector<std::string> invalid_urls = {
        "",
        " ",
        "http://127.0.0.1:8080 ",
        "http://127.0.0.1:8080\n",
        "http://127.0.0.1:8080\t",
        std::string("http://127.0.0.1:8080\x01"),
        std::string("http://127.0.0.1:8080\x7f"),
        std::string("http://127.0.0.1:8080\0tail", 26),
        over_url,
        "ftp://127.0.0.1:21",
        "http://127.0.0.1:0",
        "http://127.0.0.1:65536",
        "http://127.0.0.1",
        "http://127.0.0.1:8080/path",
    };
    for (const auto& url : invalid_urls) {
      PRISM_REQUIRE(prismd::NormalizeProxyEndpointKey(url).empty());
    }

    PRISM_REQUIRE(prismd::NormalizeProxyEndpointKey(
                      "HTTP://Alice:TopSecret@PROXY.Example.COM:1/") ==
                  "http://proxy.example.com:1");
    PRISM_REQUIRE(prismd::NormalizeProxyEndpointKey(
                      "HTTPS://u:p@[2001:DB8::1]:65535") ==
                  "https://[2001:db8::1]:65535");
    PRISM_REQUIRE(prismd::NormalizeProxyEndpointKey(
                      "SOCKS5://127.0.0.1:1080") ==
                  "socks5://127.0.0.1:1080");
  }

  // 2. Empty pools across all 3 overloads + threshold clamping (0 -> 1).
  {
    const std::vector<prismd::ProfileRecord> empty_profiles;
    const std::map<std::string, std::string> empty_map;
    const std::vector<prismd::ProxyRelayInfo> empty_relays;

    const auto p_map = prismd::BuildProxyRotationPlan(empty_profiles, empty_map, 0);
    PRISM_REQUIRE(p_map.total_profiles == 0);
    PRISM_REQUIRE(p_map.proxied_profiles == 0);
    PRISM_REQUIRE(p_map.direct_profiles == 0);
    PRISM_REQUIRE(p_map.unique_endpoints == 0);
    PRISM_REQUIRE(p_map.max_profiles_per_endpoint == 0);
    PRISM_REQUIRE(p_map.threshold == 1);
    PRISM_REQUIRE(!p_map.rotation_recommended);
    PRISM_REQUIRE(p_map.clusters.empty());

    const auto p_relay =
        prismd::BuildProxyRotationPlan(empty_profiles, empty_relays, 0);
    PRISM_REQUIRE(p_relay.threshold == 1);
    PRISM_REQUIRE(p_relay.total_profiles == 0);
    PRISM_REQUIRE(!p_relay.rotation_recommended);

    const auto p_direct = prismd::BuildProxyRotationPlan(empty_profiles, 3);
    PRISM_REQUIRE(p_direct.threshold == 3);
    PRISM_REQUIRE(p_direct.total_profiles == 0);

    const std::string empty_json = prismd::ProxyRotationPlanToJson(p_map);
    PRISM_REQUIRE(!HasRawControlChar(empty_json));
    PRISM_REQUIRE(empty_json.find("\"clusters\":[]") != std::string::npos);
    PRISM_REQUIRE(empty_json.find("\"rotation_recommended\":false") !=
                  std::string::npos);
  }

  // 3. Populated ProfileStore + invalid/deleted records + concentration sorting.
  ScopedTempDir tmp("prismd_proxy_rotation_edge");
  {
    prismd::ProfileStore store(tmp.path() / "profiles");
    const auto p1 = store.CreateProfile("Alpha", "windows-11-rtx3060", "chromium");
    const auto p2 = store.CreateProfile("Beta", "macos-14-m2", "gecko");
    const auto p3 = store.CreateProfile("Gamma", "linux-ubuntu-mesa", "chromium");
    const auto p4 = store.CreateProfile("Delta", "windows-11-rtx3060", "chromium");
    const auto p5 = store.CreateProfile("DeletedOne", "macos-14-m2", "gecko");
    PRISM_REQUIRE(store.DeleteProfile(p5.id));

    std::vector<prismd::ProfileRecord> profiles = store.ListProfiles();
    // Inject synthetic edge-case records: deleted, empty id, control-char id, oversized id.
    prismd::ProfileRecord deleted_rec;
    deleted_rec.id = "prof-deleted-extra";
    deleted_rec.deleted = true;
    profiles.push_back(deleted_rec);

    prismd::ProfileRecord empty_id_rec;
    empty_id_rec.id = "";
    profiles.push_back(empty_id_rec);

    prismd::ProfileRecord ctrl_id_rec;
    ctrl_id_rec.id = "prof\nbad";
    profiles.push_back(ctrl_id_rec);

    prismd::ProfileRecord over_id_rec;
    over_id_rec.id =
        std::string(prismd::kMaxProxyRotationIdentifierLength + 1U, 'x');
    profiles.push_back(over_id_rec);

    // Map overload: p1, p2, p3 share one normalized endpoint (with different creds);
    // p4 has an invalid URL (out-of-range port) and must count as direct.
    std::map<std::string, std::string> proxy_map;
    proxy_map[p1.id] = "HTTP://userA:passA@10.10.0.1:8080/";
    proxy_map[p2.id] = "http://userB:passB@10.10.0.1:8080";
    proxy_map[p3.id] = "http://10.10.0.1:8080";
    proxy_map[p4.id] = "http://10.10.0.2:65536";

    const auto plan_map = prismd::BuildProxyRotationPlan(profiles, proxy_map, 2);
    PRISM_REQUIRE(plan_map.total_profiles == 4);
    PRISM_REQUIRE(plan_map.proxied_profiles == 3);
    PRISM_REQUIRE(plan_map.direct_profiles == 1);
    PRISM_REQUIRE(plan_map.unique_endpoints == 1);
    PRISM_REQUIRE(plan_map.max_profiles_per_endpoint == 3);
    PRISM_REQUIRE(plan_map.threshold == 2);
    PRISM_REQUIRE(plan_map.rotation_recommended);
    PRISM_REQUIRE(plan_map.clusters.size() == 1);
    PRISM_REQUIRE(plan_map.clusters[0].endpoint_key == "http://10.10.0.1:8080");
    PRISM_REQUIRE(plan_map.clusters[0].profile_count == 3);
    PRISM_REQUIRE(plan_map.clusters[0].over_concentrated);

    const std::string json_a = prismd::ProxyRotationPlanToJson(plan_map);
    const std::string json_b = prismd::ProxyRotationPlanToJson(
        prismd::BuildProxyRotationPlan(profiles, proxy_map, 2));
    PRISM_REQUIRE(json_a == json_b);
    PRISM_REQUIRE(!HasRawControlChar(json_a));
    PRISM_REQUIRE(json_a.find("passA") == std::string::npos);
    PRISM_REQUIRE(json_a.find("passB") == std::string::npos);

    // Relay overload: valid relays + invalid relays (port=0, bad scheme, bad host).
    std::vector<prismd::ProxyRelayInfo> relays;
    relays.push_back(prismd::ProxyRelayInfo{
        p1.id, "127.0.0.1", 18001, "SOCKS5", "2001:DB8::2", 1080, true});
    relays.push_back(prismd::ProxyRelayInfo{
        p2.id, "127.0.0.1", 18002, "socks5", "2001:db8::2", 1080, false});
    relays.push_back(prismd::ProxyRelayInfo{
        p3.id, "127.0.0.1", 18003, "http", "10.0.0.9", 3128, false});
    relays.push_back(prismd::ProxyRelayInfo{
        p4.id, "127.0.0.1", 18004, "http", "10.0.0.9", 0, false});
    relays.push_back(prismd::ProxyRelayInfo{
        "", "127.0.0.1", 18005, "http", "10.0.0.9", 3128, false});
    relays.push_back(prismd::ProxyRelayInfo{
        p4.id, "127.0.0.1", 18006, "ftp", "10.0.0.9", 21, false});

    const auto plan_relay = prismd::BuildProxyRotationPlan(profiles, relays, 2);
    PRISM_REQUIRE(plan_relay.total_profiles == 4);
    PRISM_REQUIRE(plan_relay.proxied_profiles == 3);
    PRISM_REQUIRE(plan_relay.direct_profiles == 1);
    PRISM_REQUIRE(plan_relay.unique_endpoints == 2);
    PRISM_REQUIRE(plan_relay.max_profiles_per_endpoint == 2);
    PRISM_REQUIRE(!plan_relay.rotation_recommended);
    PRISM_REQUIRE(plan_relay.clusters.size() == 2);
    PRISM_REQUIRE(plan_relay.clusters[0].endpoint_key ==
                  "socks5://[2001:db8::2]:1080");
    PRISM_REQUIRE(plan_relay.clusters[0].profile_count == 2);
    PRISM_REQUIRE(!plan_relay.clusters[0].over_concentrated);
    PRISM_REQUIRE(plan_relay.clusters[1].endpoint_key == "http://10.0.0.9:3128");
    PRISM_REQUIRE(plan_relay.clusters[1].profile_count == 1);

    // 2-arg convenience overload treats all active profiles as direct.
    const auto plan_direct = prismd::BuildProxyRotationPlan(profiles, 2);
    PRISM_REQUIRE(plan_direct.total_profiles == 4);
    PRISM_REQUIRE(plan_direct.proxied_profiles == 0);
    PRISM_REQUIRE(plan_direct.direct_profiles == 4);
    PRISM_REQUIRE(plan_direct.clusters.empty());
  }

  // 4. JSON escaping & credential redaction on adversarial ProxyRotationPlan.
  {
    prismd::ProxyRotationPlan adv;
    adv.total_profiles = 1;
    adv.proxied_profiles = 1;
    adv.unique_endpoints = 1;
    adv.max_profiles_per_endpoint = 1;
    adv.threshold = 1;
    prismd::ProxyCluster c;
    c.endpoint_key = "http://secretUser:s3cr3tPass@proxy.local:8080";
    c.profile_count = 1;
    c.profile_ids.push_back(
        std::string("id-\"quote\"\\slash\b\f\n\r\t\x01\x1f\x7f") +
        std::string("\0tail", 5) + " https://alice:mySecret@10.0.0.1:443");
    adv.clusters.push_back(std::move(c));

    const std::string json = prismd::ProxyRotationPlanToJson(adv);
    PRISM_REQUIRE(!HasRawControlChar(json));
    PRISM_REQUIRE(json.find("secretUser") == std::string::npos);
    PRISM_REQUIRE(json.find("s3cr3tPass") == std::string::npos);
    PRISM_REQUIRE(json.find("mySecret") == std::string::npos);
    PRISM_REQUIRE(json.find("http://proxy.local:8080") != std::string::npos);
    PRISM_REQUIRE(json.find("https://10.0.0.1:443") != std::string::npos);
    PRISM_REQUIRE(json.find("\\\"quote\\\"") != std::string::npos);
    PRISM_REQUIRE(json.find("\\\\slash") != std::string::npos);
    PRISM_REQUIRE(json.find("\\u0000") != std::string::npos);
    PRISM_REQUIRE(json.find("\\u007f") != std::string::npos);
  }
}

void TestLaunchPreflightEdgeCases() {
  // 1. Empty anchor catalog and empty relay list with valid profile.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-empty-stores";
    profile.name = "EmptyStores";
    profile.anchor_id = "windows-11-rtx3060";
    profile.engine_flavor = "chromium";

    const auto report = prismd::RunLaunchPreflight(profile, {}, {}, false);
    PRISM_REQUIRE(!report.ready);
    PRISM_REQUIRE(!report.anchor_found);
    PRISM_REQUIRE(!report.relay_active);
    PRISM_REQUIRE(!report.engine_registered);
    PRISM_REQUIRE(report.blockers.size() == 1);
    PRISM_REQUIRE(
        HasCheckCode(report.blockers, "ANCHOR_NOT_FOUND", "blocker"));
    PRISM_REQUIRE(report.warnings.size() == 2);
    PRISM_REQUIRE(
        HasCheckCode(report.warnings, "NO_ACTIVE_PROXY_RELAY", "warning"));
    PRISM_REQUIRE(HasCheckCode(report.warnings, "ENGINE_BINARY_UNREGISTERED",
                               "warning"));
  }

  // 2. Populated anchors + active relay + registered engine -> ready with 0 issues.
  {
    const std::vector<prismd::AnchorSummary> anchors = {
        {"windows-11-rtx3060", "windows", "NVIDIA RTX 3060", "America/New_York"},
        {"macos-14-m2", "macos", "Apple M2", "America/Los_Angeles"},
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        {"prof-ready", "127.0.0.1", 18080, "socks5", "10.0.0.1", 1080, true},
    };

    prismd::ProfileRecord profile;
    profile.id = "prof-ready";
    profile.name = "ReadyGecko";
    profile.anchor_id = "macos-14-m2";
    profile.engine_flavor = "gecko";

    const auto r1 = prismd::RunLaunchPreflight(profile, anchors, relays, true);
    const auto r2 = prismd::RunLaunchPreflight(profile, anchors, relays, true);
    PRISM_REQUIRE(r1.ready);
    PRISM_REQUIRE(r1.anchor_found);
    PRISM_REQUIRE(r1.relay_active);
    PRISM_REQUIRE(r1.engine_registered);
    PRISM_REQUIRE(r1.blockers.empty());
    PRISM_REQUIRE(r1.warnings.empty());

    const std::string j1 = prismd::LaunchPreflightToJson(r1);
    const std::string j2 = prismd::LaunchPreflightToJson(r2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(!HasRawControlChar(j1));
    PRISM_REQUIRE(j1.find("\"ready\":true") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"blockers\":[]") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"warnings\":[]") != std::string::npos);
  }

  // 3. Empty fields, deleted profile, unsupported flavor, and control/NUL chars.
  {
    // Empty profile_id must never match a relay with empty profile_id.
    prismd::ProfileRecord empty_prof;
    empty_prof.id = "";
    empty_prof.name = "";
    empty_prof.anchor_id = "";
    empty_prof.engine_flavor = "";
    const std::vector<prismd::ProxyRelayInfo> bad_relays = {
        {"", "127.0.0.1", 18081, "http", "10.0.0.2", 8080, false},
    };
    const auto empty_rep =
        prismd::RunLaunchPreflight(empty_prof, {}, bad_relays, false);
    PRISM_REQUIRE(!empty_rep.ready);
    PRISM_REQUIRE(!empty_rep.anchor_found);
    PRISM_REQUIRE(!empty_rep.relay_active);
    PRISM_REQUIRE(
        HasCheckCode(empty_rep.blockers, "ANCHOR_NOT_FOUND", "blocker"));
    PRISM_REQUIRE(
        HasCheckCode(empty_rep.blockers, "INVALID_ENGINE_FLAVOR", "blocker"));
    PRISM_REQUIRE(
        HasCheckCode(empty_rep.warnings, "NO_ACTIVE_PROXY_RELAY", "warning"));

    // Control characters + NUL + quotes + backslashes + deleted flag.
    prismd::ProfileRecord adv;
    adv.id = std::string("prof\x01\"id\\") + std::string("\0end", 4);
    adv.name = "Name\"With\\Slash\b\f\n\r\t\x1f\x7f";
    adv.anchor_id = "anchor\nid\x7f";
    adv.engine_flavor = "CHROMIUM\r\n";
    adv.deleted = true;

    const std::vector<prismd::AnchorSummary> anchors = {
        {adv.anchor_id, "linux", "Mesa", "UTC"},
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        {adv.id, "127.0.0.1", 18082, "http", "10.0.0.3", 8080, false},
    };

    const auto adv_rep =
        prismd::RunLaunchPreflight(adv, anchors, relays, false);
    PRISM_REQUIRE(!adv_rep.ready);
    PRISM_REQUIRE(!adv_rep.anchor_found);
    PRISM_REQUIRE(!adv_rep.relay_active);
    PRISM_REQUIRE(
        HasCheckCode(adv_rep.blockers, "INVALID_PROFILE_ID", "blocker"));
    PRISM_REQUIRE(
        HasCheckCode(adv_rep.blockers, "PROFILE_DELETED", "blocker"));
    PRISM_REQUIRE(
        HasCheckCode(adv_rep.blockers, "ANCHOR_NOT_FOUND", "blocker"));
    PRISM_REQUIRE(
        HasCheckCode(adv_rep.blockers, "INVALID_ENGINE_FLAVOR", "blocker"));

    const std::string adv_json_1 = prismd::LaunchPreflightToJson(adv_rep);
    const std::string adv_json_2 = prismd::LaunchPreflightToJson(adv_rep);
    PRISM_REQUIRE(adv_json_1 == adv_json_2);
    PRISM_REQUIRE(!HasRawControlChar(adv_json_1));
    PRISM_REQUIRE(adv_json_1.find("\\\"With\\\\Slash") != std::string::npos);
    PRISM_REQUIRE(adv_json_1.find("\\u0000") != std::string::npos);
    PRISM_REQUIRE(adv_json_1.find("\\u0001") != std::string::npos);
    PRISM_REQUIRE(adv_json_1.find("\\u007f") != std::string::npos);
  }
}

void TestAuditVerifyReportEdgeCases() {
  ScopedTempDir tmp("prismd_audit_verify_edge");

  // 1. Empty AuditLedger.
  {
    prismd::AuditLedger empty_ledger(tmp.path() / "empty_ledger");
    const auto rep = prismd::BuildAuditVerifyReport(empty_ledger);
    PRISM_REQUIRE(rep.chain_valid);
    PRISM_REQUIRE(rep.total_entries == 0);
    PRISM_REQUIRE(rep.first_timestamp.empty());
    PRISM_REQUIRE(rep.last_timestamp.empty());
    PRISM_REQUIRE(rep.head_hash.empty());
    PRISM_REQUIRE(rep.distinct_event_types == 0);
    PRISM_REQUIRE(rep.event_type_counts.empty());

    const std::string json1 = prismd::AuditVerifyReportToJson(rep);
    const std::string json2 = prismd::AuditVerifyReportToJson(rep);
    PRISM_REQUIRE(json1 == json2);
    PRISM_REQUIRE(!HasRawControlChar(json1));
    PRISM_REQUIRE(json1.find("\"chain_valid\":true") != std::string::npos);
    PRISM_REQUIRE(json1.find("\"total_entries\":0") != std::string::npos);
    PRISM_REQUIRE(json1.find("\"event_type_counts\":{}") != std::string::npos);
  }

  // 2. Populated AuditLedger: repeated events, empty event -> "unknown",
  //    quotes/backslashes/control chars, reload, and determinism.
  const auto ledger_dir = tmp.path() / "populated_ledger";
  std::string baseline_json;
  {
    prismd::AuditLedger ledger(ledger_dir);
    const auto e1 = ledger.Append("profile.create", "id=p1");
    (void)ledger.Append("profile.create", "id=p2");
    (void)ledger.Append("proxy.rotate", "endpoint=http://10.0.0.1:8080");
    (void)ledger.Append("", "empty event name 1");
    (void)ledger.Append("", "empty event name 2");
    const auto e6 = ledger.Append(
        std::string("evt\"quoted\\slash\t\n\x02\x7f"), "detail=ok");

    const auto rep1 = prismd::BuildAuditVerifyReport(ledger);
    const auto rep2 = prismd::BuildAuditVerifyReport(ledger);

    PRISM_REQUIRE(rep1.chain_valid);
    PRISM_REQUIRE(rep1.total_entries == 6);
    PRISM_REQUIRE(rep1.first_timestamp == e1.timestamp_utc);
    PRISM_REQUIRE(rep1.last_timestamp == e6.timestamp_utc);
    PRISM_REQUIRE(rep1.head_hash == e6.hash);
    PRISM_REQUIRE(rep1.distinct_event_types == 4);
    PRISM_REQUIRE(rep1.event_type_counts.at("profile.create") == 2);
    PRISM_REQUIRE(rep1.event_type_counts.at("proxy.rotate") == 1);
    PRISM_REQUIRE(rep1.event_type_counts.at("unknown") == 2);
    PRISM_REQUIRE(rep1.event_type_counts.at(e6.event) == 1);
    PRISM_REQUIRE(!HasRawControlChar(e6.event));

    const std::string j1 = prismd::AuditVerifyReportToJson(rep1);
    const std::string j2 = prismd::AuditVerifyReportToJson(rep2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(!HasRawControlChar(j1));
    PRISM_REQUIRE(j1.find("\"evt\\\"quoted\\\\slash") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"unknown\":2") != std::string::npos);
    baseline_json = j1;
  }

  // 3. Reloaded ledger determinism check.
  {
    prismd::AuditLedger reloaded(ledger_dir);
    const auto rep = prismd::BuildAuditVerifyReport(reloaded);
    PRISM_REQUIRE(rep.chain_valid);
    PRISM_REQUIRE(prismd::AuditVerifyReportToJson(rep) == baseline_json);
  }

  // 4. Tampered ledger on disk -> chain_valid == false.
  {
    bool tampered = false;
    for (const auto& entry : std::filesystem::directory_iterator(ledger_dir)) {
      if (entry.is_regular_file()) {
        std::ifstream in(entry.path());
        std::ostringstream buf;
        buf << in.rdbuf();
        std::string content = buf.str();
        const std::size_t pos = content.find("id=p1");
        if (pos != std::string::npos) {
          content.replace(pos, 5, "id=XX");
          std::ofstream out(entry.path(), std::ios::trunc);
          out << content;
          tampered = true;
          break;
        }
      }
    }
    PRISM_REQUIRE(tampered);

    prismd::AuditLedger tampered_ledger(ledger_dir);
    const auto rep = prismd::BuildAuditVerifyReport(tampered_ledger);
    PRISM_REQUIRE(!rep.chain_valid);
    const std::string json = prismd::AuditVerifyReportToJson(rep);
    PRISM_REQUIRE(!HasRawControlChar(json));
    PRISM_REQUIRE(json.find("\"chain_valid\":false") != std::string::npos);
  }

  // 5. Direct AuditVerifyReportToJson escaping of control chars (< 0x20),
  //    quotes, and backslashes.
  {
    prismd::AuditVerifyReport manual;
    manual.chain_valid = false;
    manual.total_entries = 1;
    manual.first_timestamp = "2026-01-01T00:00:00Z\n";
    manual.last_timestamp = "2026-01-01T00:00:01Z\r\t";
    manual.head_hash = std::string("hash\b\f\x01\x1f") + std::string("\0end", 4);
    manual.distinct_event_types = 1;
    manual.event_type_counts["key\"\\ctrl\x03"] = 1;

    const std::string json = prismd::AuditVerifyReportToJson(manual);
    PRISM_REQUIRE(!HasRawControlChar(json));
    PRISM_REQUIRE(json.find("\\n") != std::string::npos);
    PRISM_REQUIRE(json.find("\\r\\t") != std::string::npos);
    PRISM_REQUIRE(json.find("\\b\\f\\u0001\\u001f\\u0000") !=
                  std::string::npos);
    PRISM_REQUIRE(json.find("\"key\\\"\\\\ctrl\\u0003\":1") !=
                  std::string::npos);
  }
}

}  // namespace

int main() {
  TestProxyBulkParserEdgeCases();
  TestProxyRotationEdgeCases();
  TestLaunchPreflightEdgeCases();
  TestAuditVerifyReportEdgeCases();
  std::cout
      << R"({"suite":"prismd_bulk_rotation_preflight_verify_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
