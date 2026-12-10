// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Adversarial Hardening Unit Test Suite (v2) for prismd:
// cookie_parser, profile_search, proxy_probe, and profile_tags.

#include "cookie_parser.h"
#include "profile_search.h"
#include "profile_tags.h"
#include "proxy_probe.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

int g_tests_passed = 0;

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

void RunTest(const char* name, void (*fn)()) {
  fn();
  ++g_tests_passed;
  std::cout << "[PASS] " << name << '\n';
}

class ScopedSocket {
 public:
  explicit ScopedSocket(int fd) noexcept : fd_(fd) {}
  ~ScopedSocket() { Close(); }

  ScopedSocket(const ScopedSocket&) = delete;
  ScopedSocket& operator=(const ScopedSocket&) = delete;

  int get() const noexcept { return fd_; }
  bool valid() const noexcept { return fd_ >= 0; }

  void Close() noexcept {
    if (fd_ >= 0) {
      ::close(fd_);
      fd_ = -1;
    }
  }

 private:
  int fd_ = -1;
};

class ScopedTempDir {
 public:
  explicit ScopedTempDir(std::string_view suffix) {
    static std::atomic<uint64_t> counter{0};
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream name;
    name << "prismd_sub6_v2_hardening_" << suffix << '_'
         << static_cast<long long>(::getpid()) << '_' << now << '_' << seq;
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

bool HasAsciiControlChar(std::string_view s) {
  for (char c : s) {
    const auto uc = static_cast<unsigned char>(c);
    if (uc < 0x20U || uc == 0x7FU || (uc >= 0x80U && uc <= 0x9FU)) {
      return true;
    }
  }
  return false;
}

prismd::ProfileRecord MakeProfile(std::string id,
                                  std::string name,
                                  std::string anchor_id,
                                  std::string engine_flavor,
                                  std::string created_at = "2026-12-09T00:00:00Z") {
  prismd::ProfileRecord r;
  r.id = std::move(id);
  r.name = std::move(name);
  r.anchor_id = std::move(anchor_id);
  r.engine_flavor = std::move(engine_flavor);
  r.created_at = std::move(created_at);
  r.deleted = false;
  return r;
}

// ============================================================================
// 1. cookie_parser adversarial hardening tests
// ============================================================================

void TestCookieParserMalformedNetscapeAndJsonPayloads() {
  // Raw JSON object/array payloads must not parse as Netscape cookies.
  const std::string json_payload =
      "[\n"
      "  {\"domain\":\".example.com\",\"path\":\"/\",\"name\":\"sid\",\"value\":\"abc\"}\n"
      "]\n";
  const auto json_res = prismd::ParseNetscapeCookies(json_payload);
  PRISM_REQUIRE(json_res.cookies.empty());
  PRISM_REQUIRE(json_res.skipped_lines == 3);

  // Wrong column counts: 1, 5, 6, 8, and 9 tab-separated fields + spaces-only.
  const std::string bad_columns =
      "only_one_field\n"
      "a\tb\tc\td\te\n"
      ".example.com\tTRUE\t/\tFALSE\t0\tonly_six_fields\n"
      ".example.com\tTRUE\t/\tFALSE\t0\tname\tval\textra_eighth\n"
      ".example.com\tTRUE\t/\tFALSE\t0\tname\tval\teight\tnine\n"
      ".example.com TRUE / FALSE 0 space_delimited val\n"
      "# Netscape HTTP Cookie File\n"
      "   # Indented comment line\n"
      "\n"
      "   \t  \r\n"
      ".valid.example\tTRUE\t/app\tFALSE\t1893456000\tsession\tok_value\n";
  const auto col_res = prismd::ParseNetscapeCookies(bad_columns);
  PRISM_REQUIRE(col_res.cookies.size() == 1);
  PRISM_REQUIRE(col_res.skipped_lines == 6);
  PRISM_REQUIRE(col_res.cookies[0].domain == ".valid.example");
  PRISM_REQUIRE(col_res.cookies[0].include_subdomains);
  PRISM_REQUIRE(col_res.cookies[0].path == "/app");
  PRISM_REQUIRE(!col_res.cookies[0].secure);
  PRISM_REQUIRE(col_res.cookies[0].expires == 1893456000);
  PRISM_REQUIRE(col_res.cookies[0].name == "session");
  PRISM_REQUIRE(col_res.cookies[0].value == "ok_value");
}

void TestCookieParserOversizedPayloadsAndLargeValues() {
  // Strictly > 16 MiB payload rejected immediately even with valid leading line.
  {
    std::string oversized =
        ".example.com\tTRUE\t/\tTRUE\t1700000000\tk\tv\n";
    oversized.append(prismd::kMaxCookieInputBytes + 1 - oversized.size(), '#');
    PRISM_REQUIRE(oversized.size() == prismd::kMaxCookieInputBytes + 1);
    const auto res = prismd::ParseNetscapeCookies(oversized);
    PRISM_REQUIRE(res.cookies.empty());
    PRISM_REQUIRE(res.skipped_lines == 1);
  }

  // Exact 16 MiB payload boundary is accepted and parsed.
  {
    const std::string line =
        ".exact.example\tFALSE\t/\tTRUE\t1700000000\tboundary\tok\n";
    std::string exact_payload;
    exact_payload.reserve(prismd::kMaxCookieInputBytes);
    exact_payload.push_back('#');
    exact_payload.append(prismd::kMaxCookieInputBytes - line.size() - 2, 'x');
    exact_payload.push_back('\n');
    exact_payload.append(line);
    PRISM_REQUIRE(exact_payload.size() == prismd::kMaxCookieInputBytes);
    const auto res = prismd::ParseNetscapeCookies(exact_payload);
    PRISM_REQUIRE(res.cookies.size() == 1);
    PRISM_REQUIRE(res.skipped_lines == 0);
    PRISM_REQUIRE(res.cookies[0].domain == ".exact.example");
    PRISM_REQUIRE(res.cookies[0].name == "boundary");
  }

  // Large 128 KiB cookie value + empty value cookie.
  {
    const std::string big_val(128U * 1024U, 'Z');
    const std::string input =
        ".big.example\tTRUE\t/\tTRUE\t0\tblob\t" + big_val + "\n"
        ".emptyval.example\tFALSE\t/\tFALSE\t0\tempty_k\t";
    const auto res = prismd::ParseNetscapeCookies(input);
    PRISM_REQUIRE(res.cookies.size() == 2);
    PRISM_REQUIRE(res.skipped_lines == 0);
    PRISM_REQUIRE(res.cookies[0].value.size() == big_val.size());
    PRISM_REQUIRE(res.cookies[0].value == big_val);
    PRISM_REQUIRE(res.cookies[1].name == "empty_k");
    PRISM_REQUIRE(res.cookies[1].value.empty());
  }
}

void TestCookieParserControlCharsAndHttpOnlyPrefixes() {
  // NUL byte anywhere in payload rejects entire input.
  const std::vector<std::string> nul_payloads = {
      std::string("\0.example.com\tTRUE\t/\tFALSE\t0\ta\tb\n", 34),
      std::string(".example.com\tTRUE\t/\tFALSE\t0\ta\tb\0c\n", 35),
      std::string("# comment with \0 nul\n.example.com\tTRUE\t/\tFALSE\t0\ta\tb\n", 54),
      std::string(".example.com\tTRUE\t/\tFALSE\t0\ta\tb\n\0", 34),
  };
  for (const auto& payload : nul_payloads) {
    const auto res = prismd::ParseNetscapeCookies(payload);
    PRISM_REQUIRE(res.cookies.empty());
    PRISM_REQUIRE(res.skipped_lines == 1);
  }

  // #HttpOnly_ prefix (exact case) vs lowercase/indented comment lines + CRLF.
  const std::string input =
      "#HttpOnly_.secure.example\tTRUE\t/auth\tTRUE\t1800000000\tsid\tval1\r\n"
      "#httponly_.ignored.example\tTRUE\t/\tTRUE\t1800000000\tsid\tval2\r\n"
      " #HttpOnly_.indented.example\tTRUE\t/\tTRUE\t1800000000\tsid\tval3\r\n"
      ".ctrl.example\tFALSE\t/\tFALSE\t0\tctrl_name\tval\x01\x1f\x7f" "end";
  const auto res = prismd::ParseNetscapeCookies(input);
  PRISM_REQUIRE(res.skipped_lines == 0);
  PRISM_REQUIRE(res.cookies.size() == 2);
  PRISM_REQUIRE(res.cookies[0].domain == ".secure.example");
  PRISM_REQUIRE(res.cookies[0].path == "/auth");
  PRISM_REQUIRE(res.cookies[0].secure);
  PRISM_REQUIRE(res.cookies[0].value == "val1");
  PRISM_REQUIRE(res.cookies[1].domain == ".ctrl.example");
  PRISM_REQUIRE(res.cookies[1].value == std::string("val\x01\x1f\x7f" "end"));
}

void TestCookieParserDomainPathBoolAndExpiryEdgeCases() {
  // Empty domain, empty path, empty name, invalid booleans, invalid expiries.
  const std::string bad_fields =
      "\tTRUE\t/\tFALSE\t0\tname\tval\n"
      ".example.com\tTRUE\t\tFALSE\t0\tname\tval\n"
      ".example.com\tTRUE\t/\tFALSE\t0\t\tval\n"
      ".example.com\t1\t/\tFALSE\t0\tname\tval\n"
      ".example.com\tTRUE\t/\t0\t0\tname\tval\n"
      ".example.com\tyes\t/\tno\t0\tname\tval\n"
      ".example.com\tTRUE \t/\tFALSE\t0\tname\tval\n"
      ".example.com\tTRUE\t/\tFALSE\t\tname\tval\n"
      ".example.com\tTRUE\t/\tFALSE\t+12345\tname\tval\n"
      ".example.com\tTRUE\t/\tFALSE\t12345abc\tname\tval\n"
      ".example.com\tTRUE\t/\tFALSE\t0x10\tname\tval\n"
      ".example.com\tTRUE\t/\tFALSE\t9223372036854775808\tname\tval\n"
      ".example.com\tTRUE\t/\tFALSE\t-9223372036854775809\tname\tval\n";
  const auto bad_res = prismd::ParseNetscapeCookies(bad_fields);
  PRISM_REQUIRE(bad_res.cookies.empty());
  PRISM_REQUIRE(bad_res.skipped_lines == 13);

  // Valid edge cases: mixed-case bools, INT64_MIN, -1, 0, INT64_MAX, IPv4/IPv6 domains.
  const std::string valid_edges =
      "127.0.0.1\tfAlSe\t/a/b?x=1\ttRuE\t0\tsess\tk=v;a=b\n"
      "[::1]\tTrUe\t/\tFaLsE\t-1\tneg\t\"quoted\"\n"
      ".min.example\tFALSE\t/\tTRUE\t-9223372036854775808\tmin_exp\tv1\n"
      ".max.example\tTRUE\t/\tFALSE\t9223372036854775807\tmax_exp\tv2\n";
  const auto valid_res = prismd::ParseNetscapeCookies(valid_edges);
  PRISM_REQUIRE(valid_res.skipped_lines == 0);
  PRISM_REQUIRE(valid_res.cookies.size() == 4);
  PRISM_REQUIRE(valid_res.cookies[0].domain == "127.0.0.1");
  PRISM_REQUIRE(!valid_res.cookies[0].include_subdomains);
  PRISM_REQUIRE(valid_res.cookies[0].secure);
  PRISM_REQUIRE(valid_res.cookies[0].expires == 0);
  PRISM_REQUIRE(valid_res.cookies[0].value == "k=v;a=b");

  PRISM_REQUIRE(valid_res.cookies[1].domain == "[::1]");
  PRISM_REQUIRE(valid_res.cookies[1].include_subdomains);
  PRISM_REQUIRE(!valid_res.cookies[1].secure);
  PRISM_REQUIRE(valid_res.cookies[1].expires == -1);

  PRISM_REQUIRE(valid_res.cookies[2].expires ==
                std::numeric_limits<int64_t>::min());
  PRISM_REQUIRE(valid_res.cookies[3].expires ==
                std::numeric_limits<int64_t>::max());
}

// ============================================================================
// 2. profile_search adversarial hardening tests
// ============================================================================

void TestProfileSearchEmptyFleetAndControlOnlyQueries() {
  const std::vector<prismd::ProfileRecord> empty_fleet;
  PRISM_REQUIRE(prismd::FilterProfiles(empty_fleet, "", "").empty());
  PRISM_REQUIRE(prismd::FilterProfiles(empty_fleet, "alpha", "").empty());
  PRISM_REQUIRE(prismd::FilterProfiles(empty_fleet, "", "chromium").empty());
  PRISM_REQUIRE(prismd::FilterProfiles(empty_fleet, "alpha", "gecko").empty());

  const std::vector<prismd::ProfileRecord> fleet = {
      MakeProfile("prof-001", "Alpha Ops", "windows-11-rtx3060", "chromium"),
      MakeProfile("prof-002", "Beta Research", "macos-15-m3", "gecko"),
      MakeProfile("prof-003", "Gamma QA", "linux-x64-01", "chromium"),
  };

  // Empty query & empty engine returns full fleet in order.
  const auto all = prismd::FilterProfiles(fleet, "", "");
  PRISM_REQUIRE(all.size() == 3);
  PRISM_REQUIRE(all[0].id == "prof-001");
  PRISM_REQUIRE(all[1].id == "prof-002");
  PRISM_REQUIRE(all[2].id == "prof-003");

  // Control-char-only query & engine sanitize to empty -> return all.
  const std::string ctrl_only("\x00\x01\r\n\t\x1f\x7f", 7);
  const auto ctrl_res = prismd::FilterProfiles(fleet, ctrl_only, ctrl_only);
  PRISM_REQUIRE(ctrl_res.size() == 3);
}

void TestProfileSearchCaseInsensitiveAndOsEngineFiltering() {
  const std::vector<prismd::ProfileRecord> fleet = {
      MakeProfile("p-win-01", "Finance Desk", "windows-11-rtx4070", "chromium",
                  "2026-01-15T10:00:00Z"),
      MakeProfile("p-mac-02", "Design Studio", "macos-15-m3pro", "gecko",
                  "2026-02-20T12:00:00Z"),
      MakeProfile("p-lin-03", "Build Runner", "linux-ubuntu24-x64", "chromium",
                  "2026-03-25T14:00:00Z"),
      MakeProfile("p-mac-04", "QA Lab", "macos-14-m2", "chromium",
                  "2026-04-30T16:00:00Z"),
  };

  // Case-insensitive name match.
  const auto by_name = prismd::FilterProfiles(fleet, "dEsIgN sTuDiO", "");
  PRISM_REQUIRE(by_name.size() == 1);
  PRISM_REQUIRE(by_name[0].id == "p-mac-02");

  // Case-insensitive OS anchor match across fleet.
  const auto by_os = prismd::FilterProfiles(fleet, "MACOS", "");
  PRISM_REQUIRE(by_os.size() == 2);
  PRISM_REQUIRE(by_os[0].id == "p-mac-02");
  PRISM_REQUIRE(by_os[1].id == "p-mac-04");

  // Combined OS anchor query + engine filter.
  const auto mac_gecko = prismd::FilterProfiles(fleet, "macos", "GECKO");
  PRISM_REQUIRE(mac_gecko.size() == 1);
  PRISM_REQUIRE(mac_gecko[0].id == "p-mac-02");

  // Case-insensitive ID match.
  const auto by_id = prismd::FilterProfiles(fleet, "P-LIN-03", "ChRoMiUm");
  PRISM_REQUIRE(by_id.size() == 1);
  PRISM_REQUIRE(by_id[0].id == "p-lin-03");

  // Partial engine_filter must NOT match (exact case-insensitive equality).
  PRISM_REQUIRE(prismd::FilterProfiles(fleet, "", "chrom").empty());
  PRISM_REQUIRE(prismd::FilterProfiles(fleet, "", "geck").empty());

  // Non-searchable field (created_at) must not trigger false match.
  PRISM_REQUIRE(prismd::FilterProfiles(fleet, "2026-01-15", "").empty());
}

void TestProfileSearchSpecialRegexAndJsonChars() {
  const std::vector<prismd::ProfileRecord> fleet = {
      MakeProfile("p-1", "Ops [prod].* (v2)", "win-11", "chromium"),
      MakeProfile("p-2", "JSON {\"role\":\"admin\"}", "mac-15", "gecko"),
      MakeProfile("p-3", "Normal Profile", "linux-x64", "chromium"),
  };

  // Regex metacharacters must be treated literally, never as wildcards.
  const auto regex_literal = prismd::FilterProfiles(fleet, "[prod].*", "");
  PRISM_REQUIRE(regex_literal.size() == 1);
  PRISM_REQUIRE(regex_literal[0].id == "p-1");

  const auto wildcard_only = prismd::FilterProfiles(fleet, ".*", "");
  PRISM_REQUIRE(wildcard_only.size() == 1);
  PRISM_REQUIRE(wildcard_only[0].id == "p-1");

  PRISM_REQUIRE(prismd::FilterProfiles(fleet, "^Ops$", "").empty());
  PRISM_REQUIRE(prismd::FilterProfiles(fleet, "(Ops|Normal)", "").empty());

  // JSON syntax characters match literally without breaking anything.
  const auto json_literal =
      prismd::FilterProfiles(fleet, "{\"role\":\"admin\"}", "");
  PRISM_REQUIRE(json_literal.size() == 1);
  PRISM_REQUIRE(json_literal[0].id == "p-2");

  // SQL/path traversal payloads return empty cleanly.
  PRISM_REQUIRE(prismd::FilterProfiles(fleet, "' OR 1=1 --", "").empty());
  PRISM_REQUIRE(prismd::FilterProfiles(fleet, "../../etc/passwd", "").empty());
}

void TestProfileSearchOversizedAndUtf8TruncationBoundary() {
  // Embedded control chars are stripped before matching.
  const std::string long_prefix(255, 'a');
  const std::vector<prismd::ProfileRecord> fleet = {
      MakeProfile("p-ctrl", "Alpha Control", "win-11", "chromium"),
      MakeProfile("p-utf8", long_prefix + "_tail", "linux-x64", "gecko"),
  };

  const std::string noisy_query =
      std::string("a\0l\rp\nh\ta\x7f", 10);
  const auto ctrl_match = prismd::FilterProfiles(fleet, noisy_query, "");
  PRISM_REQUIRE(ctrl_match.size() == 1);
  PRISM_REQUIRE(ctrl_match[0].id == "p-ctrl");

  // 255 ASCII 'a' + 3-byte UTF-8 Euro sign (E2 82 AC): byte 256 cuts into the
  // multi-byte sequence, so TrimIncompleteTrailingUtf8 drops the partial lead
  // byte and leaves the clean 255-'a' prefix, matching p-utf8.
  const std::string utf8_split_query = long_prefix + "\xE2\x82\xAC";
  PRISM_REQUIRE(utf8_split_query.size() == 258);
  const auto utf8_match = prismd::FilterProfiles(fleet, utf8_split_query, "");
  PRISM_REQUIRE(utf8_match.size() == 1);
  PRISM_REQUIRE(utf8_match[0].id == "p-utf8");

  // 1 MiB adversarial payload stays bounded and returns cleanly without crash.
  const std::string huge_query(1024U * 1024U, 'Q');
  const auto huge_res = prismd::FilterProfiles(fleet, huge_query, "");
  PRISM_REQUIRE(huge_res.empty());
}

// ============================================================================
// 3. proxy_probe adversarial hardening tests
// ============================================================================

void TestProxyProbeInvalidSchemeHostAndPortRejection() {
  // Scheme-prefixed, path/query/userinfo/shell-metacharacter inputs rejected.
  const std::vector<std::string> invalid_hosts = {
      "http://127.0.0.1",
      "https://example.com",
      "socks5://127.0.0.1:1080",
      "socks5h://proxy.internal",
      "127.0.0.1:8080",
      "example.com:443",
      "example.com/path",
      "example.com?q=1",
      "user:pass@127.0.0.1",
      "127.0.0.1;id",
      "$(whoami)",
      "-leading-hyphen.example",
      ".",
      "..",
      "a..b.example",
      "host\\backslash",
      "host\"quote",
      "ex\xC3\xA4mple.com",
      "127.0.0.1\x80",
      "127.0.0.1\x9f",
      "127.0.0.1\xff",
      "[::1",
      "::1]",
      "[]",
      "[::1]extra",
      "pre[::1]",
      "[not-an-ipv6]",
      "[127.0.0.1]",
      "[fe80::1%eth0]",
      ":::",
      "2001:db8:::1",
      "1:2:3:4:5:6:7:8:9",
  };

  for (const auto& host : invalid_hosts) {
    const auto res = prismd::ProbeTcpEndpoint(host, 8080, 200);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(res.latency_ms == 0.0);
    PRISM_REQUIRE(!res.error.empty());
    PRISM_REQUIRE(!HasAsciiControlChar(res.error));
  }

  // Port 0 rejected for IPv4, IPv6, bracketed IPv6, and private targets.
  for (const char* valid_host :
       {"127.0.0.1", "::1", "[::1]", "10.0.0.1", "192.168.1.1", "localhost"}) {
    const auto res = prismd::ProbeTcpEndpoint(valid_host, 0, 200);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(res.latency_ms == 0.0);
    PRISM_REQUIRE(res.error == "port must be non-zero");
  }

  // Exact length boundary: 254 chars rejected before DNS.
  {
    const std::string host_254(254, 'a');
    const auto res = prismd::ProbeTcpEndpoint(host_254, 443, 200);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(res.latency_ms == 0.0);
    PRISM_REQUIRE(res.error ==
                  "host exceeds maximum length of 253 characters");
  }
}

void TestProxyProbeLoopbackAndIpv6ReachabilityAndRefusal() {
  // Bind an ephemeral IPv4 loopback TCP listener.
  ScopedSocket listener(::socket(AF_INET, SOCK_STREAM, 0));
  PRISM_REQUIRE(listener.valid());

  int reuse = 1;
  (void)::setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR, &reuse,
                     sizeof(reuse));

  struct sockaddr_in addr {};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;
  PRISM_REQUIRE(::bind(listener.get(),
                       reinterpret_cast<struct sockaddr*>(&addr),
                       sizeof(addr)) == 0);
  PRISM_REQUIRE(::listen(listener.get(), 8) == 0);

  socklen_t len = sizeof(addr);
  PRISM_REQUIRE(::getsockname(listener.get(),
                              reinterpret_cast<struct sockaddr*>(&addr),
                              &len) == 0);
  const uint16_t port = ::ntohs(addr.sin_port);
  PRISM_REQUIRE(port > 0);

  // Reachable IPv4 loopback probe.
  {
    const auto res = prismd::ProbeTcpEndpoint("127.0.0.1", port, 500);
    PRISM_REQUIRE(res.reachable);
    PRISM_REQUIRE(res.error.empty());
    PRISM_REQUIRE(std::isfinite(res.latency_ms));
    PRISM_REQUIRE(res.latency_ms >= 0.0);
  }

  // Close listener and verify closed loopback port fails cleanly.
  listener.Close();
  {
    const auto res = prismd::ProbeTcpEndpoint("127.0.0.1", port, 500);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(!res.error.empty());
    PRISM_REQUIRE(res.error.size() <= 256);
    PRISM_REQUIRE(!HasAsciiControlChar(res.error));
    PRISM_REQUIRE(std::isfinite(res.latency_ms));
    PRISM_REQUIRE(res.latency_ms >= 0.0);
  }

  // Optional IPv6 loopback check (runs when IPv6 loopback is enabled on host).
  ScopedSocket listener6(::socket(AF_INET6, SOCK_STREAM, 0));
  if (listener6.valid()) {
    struct sockaddr_in6 addr6 {};
    addr6.sin6_family = AF_INET6;
    addr6.sin6_addr = in6addr_loopback;
    addr6.sin6_port = 0;
    if (::bind(listener6.get(),
               reinterpret_cast<struct sockaddr*>(&addr6),
               sizeof(addr6)) == 0 &&
        ::listen(listener6.get(), 8) == 0) {
      socklen_t len6 = sizeof(addr6);
      PRISM_REQUIRE(::getsockname(listener6.get(),
                                  reinterpret_cast<struct sockaddr*>(&addr6),
                                  &len6) == 0);
      const uint16_t port6 = ::ntohs(addr6.sin6_port);
      PRISM_REQUIRE(port6 > 0);

      const auto bare6 = prismd::ProbeTcpEndpoint("::1", port6, 500);
      PRISM_REQUIRE(bare6.reachable);
      PRISM_REQUIRE(bare6.error.empty());

      const auto bracket6 = prismd::ProbeTcpEndpoint("[::1]", port6, 500);
      PRISM_REQUIRE(bracket6.reachable);
      PRISM_REQUIRE(bracket6.error.empty());
    }
  }
}

void TestProxyProbeTimeoutBoundsClamping() {
  // Bind ephemeral listener so extreme timeout values exercise clamping without
  // hanging or overflowing steady_clock duration math.
  ScopedSocket listener(::socket(AF_INET, SOCK_STREAM, 0));
  PRISM_REQUIRE(listener.valid());

  struct sockaddr_in addr {};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;
  PRISM_REQUIRE(::bind(listener.get(),
                       reinterpret_cast<struct sockaddr*>(&addr),
                       sizeof(addr)) == 0);
  PRISM_REQUIRE(::listen(listener.get(), 64) == 0);

  socklen_t len = sizeof(addr);
  PRISM_REQUIRE(::getsockname(listener.get(),
                              reinterpret_cast<struct sockaddr*>(&addr),
                              &len) == 0);
  const uint16_t port = ::ntohs(addr.sin_port);

  const std::vector<int> extreme_timeouts = {
      std::numeric_limits<int>::min(),
      -5000,
      -1,
      0,
      1,
      99,
      100,
      15000,
      60000,
      std::numeric_limits<int>::max(),
  };

  for (int t : extreme_timeouts) {
    const auto res = prismd::ProbeTcpEndpoint("127.0.0.1", port, t);
    PRISM_REQUIRE(res.reachable);
    PRISM_REQUIRE(res.error.empty());
    PRISM_REQUIRE(std::isfinite(res.latency_ms));
    PRISM_REQUIRE(res.latency_ms >= 0.0);
  }

  // Closed port with extreme timeouts must fail quickly (ECONNREFUSED).
  listener.Close();
  const auto start = std::chrono::steady_clock::now();
  const auto closed_max =
      prismd::ProbeTcpEndpoint("127.0.0.1", port, std::numeric_limits<int>::max());
  const auto closed_min =
      prismd::ProbeTcpEndpoint("127.0.0.1", port, std::numeric_limits<int>::min());
  const auto elapsed_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now() - start)
          .count();
  PRISM_REQUIRE(!closed_max.reachable);
  PRISM_REQUIRE(!closed_min.reachable);
  PRISM_REQUIRE(elapsed_ms < 2000);
}

// ============================================================================
// 4. profile_tags adversarial hardening tests
// ============================================================================

void TestProfileTagsValidationNormalizationAndSanitization() {
  // Exact 64-byte tag boundary + whitespace trimming.
  const std::string tag_64(prismd::ProfileMetaStore::kMaxTagBytes, 'a');
  const std::string tag_65(prismd::ProfileMetaStore::kMaxTagBytes + 1, 'a');

  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag("prod"));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag(tag_64));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag("   " + tag_64 + "   "));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag(tag_65));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag(""));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("     "));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("a,b"));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("bad\ttag"));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("bad\ntag"));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("bad\rtag"));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("bad\x01tag"));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("bad\x1ftag"));
  PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag("bad\x7ftag"));
  PRISM_REQUIRE(
      !prismd::ProfileMetaStore::IsValidTag(std::string("bad\0tag", 7)));

  ScopedTempDir dir("tags_norm");
  prismd::ProfileMetaStore store(dir.path());

  // CSV sanitization trims spaces, drops empty/oversized/control-char tokens,
  // and keeps valid tokens cleanly normalized.
  const std::string raw_csv =
      "  alpha , ,   ," + tag_65 + ",bad\x01tag,bad\ntag,  " + tag_64 +
      "  ,beta  ,";
  const auto saved = store.SetMeta("prof-norm-01", "Ops", raw_csv, "clean");
  PRISM_REQUIRE(saved.profile_id == "prof-norm-01");
  PRISM_REQUIRE(saved.tags_csv == "alpha," + tag_64 + ",beta");

  // Updating the same profile_id overwrites (deduplicates) the record cleanly.
  const auto updated =
      store.SetMeta("prof-norm-01", "Ops-v2", "  gamma , delta  ", "updated");
  PRISM_REQUIRE(updated.group_name == "Ops-v2");
  PRISM_REQUIRE(updated.tags_csv == "gamma,delta");

  const auto fetched = store.GetMeta("prof-norm-01");
  PRISM_REQUIRE(fetched.has_value());
  PRISM_REQUIRE(fetched->group_name == "Ops-v2");
  PRISM_REQUIRE(fetched->tags_csv == "gamma,delta");
  PRISM_REQUIRE(fetched->notes == "updated");
}

void TestProfileTagsInvalidAndTraversalProfileIdRejection() {
  const std::vector<std::string> bad_ids = {
      "",
      " ",
      "   ",
      ".",
      "..",
      "../escape",
      "..\\escape",
      "prof..01",
      "dir/prof",
      "dir\\prof",
      "/etc/passwd",
      "prof\t01",
      "prof\n01",
      "prof\r01",
      "prof\x01" "01",
      "prof\x1f" "01",
      "prof\x7f" "01",
      std::string("prof\0" "01", 7),
  };

  ScopedTempDir dir("bad_ids");
  prismd::ProfileMetaStore store(dir.path());

  for (const auto& id : bad_ids) {
    PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidProfileId(id));
    const auto res = store.SetMeta(id, "grp", "tag1", "note");
    PRISM_REQUIRE(res.profile_id.empty());
    PRISM_REQUIRE(!store.GetMeta(id).has_value());
  }

  // No database file should have been written when all profile IDs were invalid.
  PRISM_REQUIRE(!std::filesystem::exists(dir.path() / "profile_meta.db"));
}

void TestProfileTagsPersistenceEscapeAndCorruptLineRecovery() {
  ScopedTempDir dir("persist_escape");
  const std::string tricky_group =
      std::string("Group\\A\tB\nC\rD\0E", 15);
  const std::string tricky_notes =
      std::string("Line1\\path\tcol2\nLine2\r\0Tail", 27);

  {
    prismd::ProfileMetaStore store(dir.path());
    const auto saved =
        store.SetMeta("prof-esc-01", tricky_group, "  t1 , t2 ", tricky_notes);
    PRISM_REQUIRE(saved.group_name == "Group\\A\tB\nC\rDE");
    PRISM_REQUIRE(saved.tags_csv == "t1,t2");
    PRISM_REQUIRE(saved.notes == "Line1\\path\tcol2\nLine2\rTail");
  }

  // Verify no stray atomic .tmp file remains.
  PRISM_REQUIRE(std::filesystem::exists(dir.path() / "profile_meta.db"));
  PRISM_REQUIRE(!std::filesystem::exists(dir.path() / "profile_meta.db.tmp"));

  // Append malformed, traversal, and control-tainted lines to profile_meta.db.
  {
    std::ofstream out(dir.path() / "profile_meta.db", std::ios::app);
    PRISM_REQUIRE(out.is_open());
    out << "\n"
        << "malformed_line_without_tabs\n"
        << "only\ttwo_tabs\tmissing_third\n"
        << "../evil\tgrp\ttag\tnote\n"
        << "prof-crlf-02\tTeamB\t  ok1 , bad\\ntag , ok2  \tNoteB\r\n";
  }

  // Reload in a fresh store and verify recovery + exact unescaping.
  prismd::ProfileMetaStore reloaded(dir.path());
  const auto m1 = reloaded.GetMeta("prof-esc-01");
  PRISM_REQUIRE(m1.has_value());
  PRISM_REQUIRE(m1->group_name == "Group\\A\tB\nC\rDE");
  PRISM_REQUIRE(m1->tags_csv == "t1,t2");
  PRISM_REQUIRE(m1->notes == "Line1\\path\tcol2\nLine2\rTail");

  PRISM_REQUIRE(!reloaded.GetMeta("../evil").has_value());

  const auto m2 = reloaded.GetMeta("prof-crlf-02");
  PRISM_REQUIRE(m2.has_value());
  PRISM_REQUIRE(m2->group_name == "TeamB");
  PRISM_REQUIRE(m2->tags_csv == "ok1,ok2");
  PRISM_REQUIRE(m2->notes == "NoteB");
}

void TestProfileTagsBulkQueriesAndConcurrentStress() {
  ScopedTempDir dir("bulk_concurrent");
  {
    prismd::ProfileMetaStore store(dir.path());

    // Bulk write 80 profiles and query all of them back.
    for (int i = 0; i < 80; ++i) {
      const std::string id = "bulk-prof-" + std::to_string(i);
      const std::string grp = (i % 2 == 0) ? "EU-Fleet" : "US-Fleet";
      const std::string tags =
          "  tier-" + std::to_string(i % 4) + " , active ,  ";
      const std::string notes = "record #" + std::to_string(i);
      const auto meta = store.SetMeta(id, grp, tags, notes);
      PRISM_REQUIRE(meta.profile_id == id);
      PRISM_REQUIRE(meta.tags_csv ==
                    "tier-" + std::to_string(i % 4) + ",active");
    }

    // Bulk query verification including missing IDs.
    for (int i = 0; i < 80; ++i) {
      const auto got = store.GetMeta("bulk-prof-" + std::to_string(i));
      PRISM_REQUIRE(got.has_value());
      PRISM_REQUIRE(got->notes == "record #" + std::to_string(i));
    }
    PRISM_REQUIRE(!store.GetMeta("bulk-prof-999").has_value());

    // Concurrent multi-threaded SetMeta / GetMeta stress test.
    std::vector<std::thread> workers;
    workers.reserve(4);
    for (int t = 0; t < 4; ++t) {
      workers.emplace_back([&store, t]() {
        for (int k = 0; k < 20; ++k) {
          const std::string id =
              "mt-t" + std::to_string(t) + "-k" + std::to_string(k);
          store.SetMeta(id, "MT-Group", "thread-" + std::to_string(t) + ",ok",
                        "mt-note");
          const auto got = store.GetMeta(id);
          PRISM_REQUIRE(got.has_value());
          PRISM_REQUIRE(got->group_name == "MT-Group");
        }
      });
    }
    for (auto& w : workers) {
      w.join();
    }
  }

  // Reload from disk and verify all 80 bulk + 80 concurrent entries survived.
  prismd::ProfileMetaStore reloaded(dir.path());
  for (int i = 0; i < 80; ++i) {
    PRISM_REQUIRE(reloaded.GetMeta("bulk-prof-" + std::to_string(i)).has_value());
  }
  for (int t = 0; t < 4; ++t) {
    for (int k = 0; k < 20; ++k) {
      const std::string id =
          "mt-t" + std::to_string(t) + "-k" + std::to_string(k);
      const auto got = reloaded.GetMeta(id);
      PRISM_REQUIRE(got.has_value());
      PRISM_REQUIRE(got->tags_csv == "thread-" + std::to_string(t) + ",ok");
    }
  }
}

}  // namespace

int main() {
  RunTest("CookieParserMalformedNetscapeAndJsonPayloads",
          TestCookieParserMalformedNetscapeAndJsonPayloads);
  RunTest("CookieParserOversizedPayloadsAndLargeValues",
          TestCookieParserOversizedPayloadsAndLargeValues);
  RunTest("CookieParserControlCharsAndHttpOnlyPrefixes",
          TestCookieParserControlCharsAndHttpOnlyPrefixes);
  RunTest("CookieParserDomainPathBoolAndExpiryEdgeCases",
          TestCookieParserDomainPathBoolAndExpiryEdgeCases);

  RunTest("ProfileSearchEmptyFleetAndControlOnlyQueries",
          TestProfileSearchEmptyFleetAndControlOnlyQueries);
  RunTest("ProfileSearchCaseInsensitiveAndOsEngineFiltering",
          TestProfileSearchCaseInsensitiveAndOsEngineFiltering);
  RunTest("ProfileSearchSpecialRegexAndJsonChars",
          TestProfileSearchSpecialRegexAndJsonChars);
  RunTest("ProfileSearchOversizedAndUtf8TruncationBoundary",
          TestProfileSearchOversizedAndUtf8TruncationBoundary);

  RunTest("ProxyProbeInvalidSchemeHostAndPortRejection",
          TestProxyProbeInvalidSchemeHostAndPortRejection);
  RunTest("ProxyProbeLoopbackAndIpv6ReachabilityAndRefusal",
          TestProxyProbeLoopbackAndIpv6ReachabilityAndRefusal);
  RunTest("ProxyProbeTimeoutBoundsClamping",
          TestProxyProbeTimeoutBoundsClamping);

  RunTest("ProfileTagsValidationNormalizationAndSanitization",
          TestProfileTagsValidationNormalizationAndSanitization);
  RunTest("ProfileTagsInvalidAndTraversalProfileIdRejection",
          TestProfileTagsInvalidAndTraversalProfileIdRejection);
  RunTest("ProfileTagsPersistenceEscapeAndCorruptLineRecovery",
          TestProfileTagsPersistenceEscapeAndCorruptLineRecovery);
  RunTest("ProfileTagsBulkQueriesAndConcurrentStress",
          TestProfileTagsBulkQueriesAndConcurrentStress);

  std::cout << "ALL " << g_tests_passed
            << " HARDENING V2 TEST CASES PASSED\n";
  return 0;
}
