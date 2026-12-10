// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (Profile Search & TCP Proxy Probe)

#include "profile_search.h"
#include "proxy_probe.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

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

void TestFilterProfiles() {
  const std::vector<prismd::ProfileRecord> profiles = {
      {"prof-001", "Alpha Research", "anchor-us-east", "chromium",
       "2026-01-01T00:00:00Z", false},
      {"prof-002", "Beta Commerce", "anchor-eu-west", "gecko",
       "2026-01-02T00:00:00Z", false},
      {"prof-003", "Gamma QA Ops", "anchor-alpha-9", "Chromium",
       "2026-01-03T00:00:00Z", false},
      {"prof-004", "Delta Support", "anchor-ap-south", "gecko",
       "2026-01-04T00:00:00Z", false},
  };

  // Empty filters return all profiles in original order.
  {
    const auto all = prismd::FilterProfiles(profiles, "", "");
    PRISM_REQUIRE(all.size() == 4);
    PRISM_REQUIRE(all[0].id == "prof-001");
    PRISM_REQUIRE(all[3].id == "prof-004");
  }

  // Case-insensitive name substring search.
  {
    const auto beta = prismd::FilterProfiles(profiles, "BETA", "");
    PRISM_REQUIRE(beta.size() == 1);
    PRISM_REQUIRE(beta[0].id == "prof-002");

    const auto commerce = prismd::FilterProfiles(profiles, "cOmMeRcE", "");
    PRISM_REQUIRE(commerce.size() == 1);
    PRISM_REQUIRE(commerce[0].id == "prof-002");
  }

  // Case-insensitive match across both name and anchor_id.
  {
    const auto alpha = prismd::FilterProfiles(profiles, "ALPHA", "");
    PRISM_REQUIRE(alpha.size() == 2);
    PRISM_REQUIRE(alpha[0].id == "prof-001");
    PRISM_REQUIRE(alpha[1].id == "prof-003");
  }

  // Case-insensitive match on profile id.
  {
    const auto by_id = prismd::FilterProfiles(profiles, "PROF-004", "");
    PRISM_REQUIRE(by_id.size() == 1);
    PRISM_REQUIRE(by_id[0].id == "prof-004");
  }

  // Case-insensitive engine filtering.
  {
    const auto chromium = prismd::FilterProfiles(profiles, "", "CHROMIUM");
    PRISM_REQUIRE(chromium.size() == 2);
    PRISM_REQUIRE(chromium[0].id == "prof-001");
    PRISM_REQUIRE(chromium[1].id == "prof-003");

    const auto gecko = prismd::FilterProfiles(profiles, "", "GeCkO");
    PRISM_REQUIRE(gecko.size() == 2);
    PRISM_REQUIRE(gecko[0].id == "prof-002");
    PRISM_REQUIRE(gecko[1].id == "prof-004");
  }

  // Combined query + engine filtering.
  {
    const auto ops_chromium =
        prismd::FilterProfiles(profiles, "ops", "chromium");
    PRISM_REQUIRE(ops_chromium.size() == 1);
    PRISM_REQUIRE(ops_chromium[0].id == "prof-003");

    const auto alpha_gecko = prismd::FilterProfiles(profiles, "alpha", "gecko");
    PRISM_REQUIRE(alpha_gecko.empty());
  }

  // Non-matching query, non-matching engine, and empty input.
  {
    PRISM_REQUIRE(prismd::FilterProfiles(profiles, "nonexistent", "").empty());
    PRISM_REQUIRE(prismd::FilterProfiles(profiles, "", "webkit").empty());
    PRISM_REQUIRE(prismd::FilterProfiles({}, "alpha", "chromium").empty());
  }
}

void TestProbeTcpEndpoint() {
  ScopedSocket listener(::socket(AF_INET, SOCK_STREAM, 0));
  PRISM_REQUIRE(listener.valid());

  struct sockaddr_in addr {};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;  // Request an ephemeral port.

  PRISM_REQUIRE(::bind(listener.get(), reinterpret_cast<struct sockaddr*>(&addr),
                       sizeof(addr)) == 0);
  PRISM_REQUIRE(::listen(listener.get(), 4) == 0);

  struct sockaddr_in bound_addr {};
  socklen_t bound_len = sizeof(bound_addr);
  PRISM_REQUIRE(::getsockname(listener.get(),
                              reinterpret_cast<struct sockaddr*>(&bound_addr),
                              &bound_len) == 0);

  const uint16_t ephemeral_port = ::ntohs(bound_addr.sin_port);
  PRISM_REQUIRE(ephemeral_port != 0);

  // Probe live listening socket on 127.0.0.1.
  {
    const auto live_res =
        prismd::ProbeTcpEndpoint("127.0.0.1", ephemeral_port, 2000);
    PRISM_REQUIRE(live_res.reachable);
    PRISM_REQUIRE(live_res.latency_ms >= 0.0);
    PRISM_REQUIRE(live_res.error.empty());
  }

  // Close the listening socket and verify probing the closed port fails.
  listener.Close();
  {
    const auto closed_res =
        prismd::ProbeTcpEndpoint("127.0.0.1", ephemeral_port, 1000);
    PRISM_REQUIRE(!closed_res.reachable);
    PRISM_REQUIRE(!closed_res.error.empty());
  }

  // Verify invalid argument handling.
  {
    const auto empty_host = prismd::ProbeTcpEndpoint("", ephemeral_port, 500);
    PRISM_REQUIRE(!empty_host.reachable);
    PRISM_REQUIRE(!empty_host.error.empty());

    const auto zero_port = prismd::ProbeTcpEndpoint("127.0.0.1", 0, 500);
    PRISM_REQUIRE(!zero_port.reachable);
    PRISM_REQUIRE(!zero_port.error.empty());
  }
}

}  // namespace

int main() {
  TestFilterProfiles();
  TestProbeTcpEndpoint();
  std::cout << "{\"suite\":\"prismd_search_and_probe\",\"status\":\"PASS\"}\n";
  return 0;
}
