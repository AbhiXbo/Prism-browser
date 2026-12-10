// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardening Unit Tests for prismd (Proxy Probe & Profile Search)

#include "profile_search.h"
#include "proxy_probe.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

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

void TestProxyProbeHostAndPortHardening() {
  // 1. Empty host rejected cleanly before any socket/DNS operation.
  {
    const auto res = prismd::ProbeTcpEndpoint("", 8080, 500);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(res.latency_ms == 0.0);
    PRISM_REQUIRE(res.error == "host must not be empty");
  }

  // 2. Port 0 rejected cleanly.
  {
    const auto res = prismd::ProbeTcpEndpoint("127.0.0.1", 0, 500);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(res.latency_ms == 0.0);
    PRISM_REQUIRE(res.error == "port must be non-zero");
  }

  // 3. CRLF, whitespace, and control-character host injection payloads rejected.
  const std::vector<std::string> bad_hosts = {
      "127.0.0.1\r\nHost: evil.example",
      "127.0.0.1\r",
      "127.0.0.1\n",
      " 127.0.0.1",
      "127.0.0.1 ",
      "127.0.0.1 8080",
      "127.0.0.1\t",
      "\t127.0.0.1",
      "127.0.0.1\v",
      "127.0.0.1\f",
      "127.0.0.1\x1b",
      "127.0.0.1\x7f",
      std::string("127.0.0.1\0evil", 14),
      "   ",
      "\r\n",
  };

  for (const auto& host : bad_hosts) {
    const auto res = prismd::ProbeTcpEndpoint(host, 8080, 500);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(res.latency_ms == 0.0);
    PRISM_REQUIRE(res.error ==
                  "host must not contain whitespace or control characters");
  }

  // 4. Overlength (>253-char) hosts rejected cleanly.
  {
    const std::string host_254(254, 'a');
    const auto res_254 = prismd::ProbeTcpEndpoint(host_254, 8080, 500);
    PRISM_REQUIRE(!res_254.reachable);
    PRISM_REQUIRE(res_254.latency_ms == 0.0);
    PRISM_REQUIRE(res_254.error ==
                  "host exceeds maximum length of 253 characters");

    const std::string host_4096(4096, 'b');
    const auto res_4096 = prismd::ProbeTcpEndpoint(host_4096, 8080, 500);
    PRISM_REQUIRE(!res_4096.reachable);
    PRISM_REQUIRE(res_4096.latency_ms == 0.0);
    PRISM_REQUIRE(res_4096.error ==
                  "host exceeds maximum length of 253 characters");
  }

  // 5. Combined invalid host + port 0 still fails cleanly without crashing.
  {
    const auto res = prismd::ProbeTcpEndpoint("bad host\r\n", 0, 0);
    PRISM_REQUIRE(!res.reachable);
    PRISM_REQUIRE(res.latency_ms == 0.0);
    PRISM_REQUIRE(!res.error.empty());
  }

  // 6. Sanity check: valid loopback listener still succeeds (even with
  //    clamped timeout_ms <= 0).
  {
    ScopedSocket listener(::socket(AF_INET, SOCK_STREAM, 0));
    PRISM_REQUIRE(listener.valid());

    struct sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;

    PRISM_REQUIRE(
        ::bind(listener.get(), reinterpret_cast<struct sockaddr*>(&addr),
               sizeof(addr)) == 0);
    PRISM_REQUIRE(::listen(listener.get(), 4) == 0);

    struct sockaddr_in bound_addr {};
    socklen_t bound_len = sizeof(bound_addr);
    PRISM_REQUIRE(::getsockname(
                      listener.get(),
                      reinterpret_cast<struct sockaddr*>(&bound_addr),
                      &bound_len) == 0);

    const uint16_t port = ::ntohs(bound_addr.sin_port);
    PRISM_REQUIRE(port != 0);

    const auto ok = prismd::ProbeTcpEndpoint("127.0.0.1", port, -50);
    PRISM_REQUIRE(ok.reachable);
    PRISM_REQUIRE(ok.latency_ms >= 0.0);
    PRISM_REQUIRE(ok.error.empty());
  }
}

void TestProfileSearchHardening() {
  static_assert(prismd::kMaxProfileSearchQueryBytes == 256);

  const std::string long_prefix(256, 'x');
  const std::string utf8_prefix_3(254, 'u');
  const std::string utf8_prefix_4(253, 'v');

  const std::vector<prismd::ProfileRecord> profiles = {
      {"prof-001", "Alpha Research", "anchor-us-east", "chromium",
       "2026-01-01T00:00:00Z", false},
      {"prof-002", "Beta Commerce", "anchor-eu-west", "gecko",
       "2026-01-02T00:00:00Z", false},
      {"prof-long", long_prefix + "_SUFFIX", "anchor-long", "chromium",
       "2026-01-03T00:00:00Z", false},
      {"prof-utf8-3", utf8_prefix_3, "anchor-utf8-3", "gecko",
       "2026-01-04T00:00:00Z", false},
      {"prof-utf8-4", utf8_prefix_4, "anchor-utf8-4", "chromium",
       "2026-01-05T00:00:00Z", false},
  };

  // 1. Control-character-only queries sanitize to empty and return all profiles.
  {
    std::string ctrl_only = "\r\n\t\v\f\x01\x1b\x1f\x7f";
    ctrl_only.push_back('\0');
    const auto all = prismd::FilterProfiles(profiles, ctrl_only, ctrl_only);
    PRISM_REQUIRE(all.size() == profiles.size());
  }

  // 2. Embedded control characters (including NUL, CR, LF, TAB, ESC, DEL) are
  //    stripped cleanly from both search_query and engine_filter.
  {
    std::string dirty_query = "\x01" "Al\r\nph\ta\x1b \x7fResearch";
    dirty_query.insert(3, 1, '\0');
    const std::string dirty_engine =
        std::string("\r\nCh") + std::string(1, '\0') + "ro\tmium\x7f";

    const auto matched =
        prismd::FilterProfiles(profiles, dirty_query, dirty_engine);
    PRISM_REQUIRE(matched.size() == 1);
    PRISM_REQUIRE(matched[0].id == "prof-001");
  }

  // 3. Adversarial >256-byte query is truncated cleanly to 256 bytes:
  //    trailing suffix beyond byte 256 does not prevent matching prof-long.
  {
    const std::string overlong_matching = long_prefix + "_DIFFERENT_TAIL_9999";
    PRISM_REQUIRE(overlong_matching.size() >
                  prismd::kMaxProfileSearchQueryBytes);

    const auto matched = prismd::FilterProfiles(profiles, overlong_matching, "");
    PRISM_REQUIRE(matched.size() == 1);
    PRISM_REQUIRE(matched[0].id == "prof-long");
  }

  // 4. Adversarial >256-byte query with target token placed past byte 256 does
  //    not match prof-001.
  {
    const std::string overlong_miss = std::string(260, 'z') + "Alpha";
    const auto res = prismd::FilterProfiles(profiles, overlong_miss, "");
    PRISM_REQUIRE(res.empty());
  }

  // 5. Huge adversarial payload (1 MiB) is bounded in O(1) scan bytes and
  //    completes cleanly without matching.
  {
    const std::string huge_query(1024 * 1024, 'q');
    const auto res = prismd::FilterProfiles(profiles, huge_query, "");
    PRISM_REQUIRE(res.empty());

    // Control-char flood exceeding 2 * kMaxProfileSearchQueryBytes (512 bytes)
    // followed by a real token stops at the scan limit and sanitizes to empty.
    const std::string ctrl_flood =
        std::string(prismd::kMaxProfileSearchQueryBytes * 2 + 64, '\x07') +
        "Alpha";
    const auto flood_res = prismd::FilterProfiles(profiles, ctrl_flood, "");
    PRISM_REQUIRE(flood_res.size() == profiles.size());
  }

  // 6. Overlong >256-byte engine_filter is sanitized and truncated cleanly.
  {
    const std::string overlong_engine = "chromium" + std::string(300, 'x');
    const auto res = prismd::FilterProfiles(profiles, "", overlong_engine);
    PRISM_REQUIRE(res.empty());
  }

  // 7. Truncation across multi-byte UTF-8 boundaries trims incomplete trailing
  //    code points cleanly (3-byte and 4-byte UTF-8 sequences).
  {
    // 254 'u' + 3-byte Euro sign (U+20AC: E2 82 AC) = 257 bytes -> trims to 254.
    const std::string split_3byte = utf8_prefix_3 + "\xE2\x82\xAC";
    PRISM_REQUIRE(split_3byte.size() == 257);
    const auto res3 = prismd::FilterProfiles(profiles, split_3byte, "");
    PRISM_REQUIRE(res3.size() == 1);
    PRISM_REQUIRE(res3[0].id == "prof-utf8-3");

    // 253 'v' + 4-byte lock emoji (U+1F512: F0 9F 94 92) = 257 bytes -> trims to 253.
    const std::string split_4byte = utf8_prefix_4 + "\xF0\x9F\x94\x92";
    PRISM_REQUIRE(split_4byte.size() == 257);
    const auto res4 = prismd::FilterProfiles(profiles, split_4byte, "");
    PRISM_REQUIRE(res4.size() == 1);
    PRISM_REQUIRE(res4[0].id == "prof-utf8-4");
  }
}

}  // namespace

int main() {
  TestProxyProbeHostAndPortHardening();
  TestProfileSearchHardening();
  std::cout << "{\"suite\":\"prismd_probe_and_search_hardening\",\"status\":\"PASS\"}\n";
  return 0;
}
