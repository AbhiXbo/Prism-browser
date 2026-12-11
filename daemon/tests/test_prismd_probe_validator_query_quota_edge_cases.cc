// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Edge-Case Unit Tests for ProxyProbe, ProxyValidator,
// AuditQuery, and QuotaGuard

#include "../src/audit/audit_ledger.h"
#include "../src/audit/audit_query.h"
#include "../src/profiles/profile_snapshot.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_probe.h"
#include "../src/network/proxy_validator.h"
#include "../src/core/quota_guard.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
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

bool NearlyEqual(double a, double b, double eps = 1e-9) {
  return std::fabs(a - b) <= eps;
}

bool HasRawControlChar(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    if (uc < 0x20U || uc == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::string EscapeJsonString(std::string_view input) {
  std::string out;
  out.reserve(input.size() + 8);
  for (const char ch : input) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    switch (ch) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (uc < 0x20U || uc == 0x7FU) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(uc));
          out += buf;
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  return out;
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

class LoopbackListener {
 public:
  LoopbackListener() {
    fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    PRISM_REQUIRE(fd_ >= 0);

    int opt = 1;
    (void)::setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;

    PRISM_REQUIRE(::bind(fd_, reinterpret_cast<struct sockaddr*>(&addr),
                         sizeof(addr)) == 0);
    PRISM_REQUIRE(::listen(fd_, 8) == 0);

    socklen_t len = sizeof(addr);
    PRISM_REQUIRE(::getsockname(fd_, reinterpret_cast<struct sockaddr*>(&addr),
                                &len) == 0);
    port_ = ::ntohs(addr.sin_port);
    PRISM_REQUIRE(port_ > 0);
  }

  ~LoopbackListener() { Close(); }

  LoopbackListener(const LoopbackListener&) = delete;
  LoopbackListener& operator=(const LoopbackListener&) = delete;

  uint16_t port() const noexcept { return port_; }

  void Close() {
    if (fd_ >= 0) {
      ::close(fd_);
      fd_ = -1;
    }
  }

 private:
  int fd_ = -1;
  uint16_t port_ = 0;
};

void TestProxyProbeEdgeCases() {
  // 1. Empty, over-length, whitespace, and control-character host rejections.
  {
    const auto empty_host = prismd::ProbeTcpEndpoint("", 8080, 200);
    PRISM_REQUIRE(!empty_host.reachable);
    PRISM_REQUIRE(empty_host.latency_ms == 0.0);
    PRISM_REQUIRE(!empty_host.error.empty());
    PRISM_REQUIRE(!HasRawControlChar(empty_host.error));

    const std::string too_long_host(254, 'a');
    const auto long_res = prismd::ProbeTcpEndpoint(too_long_host, 8080, 200);
    PRISM_REQUIRE(!long_res.reachable);
    PRISM_REQUIRE(long_res.latency_ms == 0.0);
    PRISM_REQUIRE(long_res.error.find("253") != std::string::npos);
    PRISM_REQUIRE(!HasRawControlChar(long_res.error));

    const std::vector<std::string> bad_hosts = {
        " ",
        "127.0.0.1 ",
        " 127.0.0.1",
        "127.0.0.1\t",
        "127.0.0.1\n",
        "127.0.0.1\r",
        std::string("127.0.0.1\x01"),
        std::string("127.0.0.1\x1f"),
        std::string("127.0.0.1\x7f"),
        std::string("127.0.0.1\0extra", 15),
    };
    for (const auto& host : bad_hosts) {
      const auto res = prismd::ProbeTcpEndpoint(host, 8080, 200);
      PRISM_REQUIRE(!res.reachable);
      PRISM_REQUIRE(res.latency_ms == 0.0);
      PRISM_REQUIRE(!res.error.empty());
      PRISM_REQUIRE(!HasRawControlChar(res.error));
      const std::string json_err = EscapeJsonString(res.error);
      PRISM_REQUIRE(!HasRawControlChar(json_err));
    }
  }

  // 2. Zero port rejection (out-of-range TCP port).
  {
    const auto zero_port = prismd::ProbeTcpEndpoint("127.0.0.1", 0, 200);
    PRISM_REQUIRE(!zero_port.reachable);
    PRISM_REQUIRE(zero_port.latency_ms == 0.0);
    PRISM_REQUIRE(zero_port.error == "port must be non-zero");
    PRISM_REQUIRE(!HasRawControlChar(zero_port.error));
  }

  // 3. Live loopback TCP listener with timeout clamping (negative, zero, tiny,
  //    normal, and above-maximum timeouts).
  {
    LoopbackListener listener;
    const uint16_t port = listener.port();

    const std::vector<int> timeouts = {-1000, 0, 1, 100, 500, 999999};
    for (int timeout_ms : timeouts) {
      const auto res = prismd::ProbeTcpEndpoint("127.0.0.1", port, timeout_ms);
      PRISM_REQUIRE(res.reachable);
      PRISM_REQUIRE(res.error.empty());
      PRISM_REQUIRE(std::isfinite(res.latency_ms));
      PRISM_REQUIRE(res.latency_ms >= 0.0);
    }

    // Closed port after listener shutdown must report unreachable cleanly.
    listener.Close();
    const auto closed = prismd::ProbeTcpEndpoint("127.0.0.1", port, 150);
    PRISM_REQUIRE(!closed.reachable);
    PRISM_REQUIRE(!closed.error.empty());
    PRISM_REQUIRE(!HasRawControlChar(closed.error));
    PRISM_REQUIRE(std::isfinite(closed.latency_ms));
    PRISM_REQUIRE(closed.latency_ms >= 0.0);
  }

  // 4. Determinism on validation failures and JSON escaping hygiene.
  {
    const auto r1 = prismd::ProbeTcpEndpoint("", 0, -5);
    const auto r2 = prismd::ProbeTcpEndpoint("", 0, -5);
    PRISM_REQUIRE(r1.reachable == r2.reachable);
    PRISM_REQUIRE(r1.latency_ms == r2.latency_ms);
    PRISM_REQUIRE(r1.error == r2.error);

    const auto p1 = prismd::ProbeTcpEndpoint("127.0.0.1", 0, 50);
    const auto p2 = prismd::ProbeTcpEndpoint("127.0.0.1", 0, 50);
    PRISM_REQUIRE(p1.reachable == p2.reachable);
    PRISM_REQUIRE(p1.error == p2.error);
  }
}

void TestProxyValidatorEdgeCases() {
  // 1. Empty, whitespace, and control-character URLs rejected.
  {
    const std::vector<std::string> bad_whitespace_urls = {
        "",
        " ",
        "\t",
        "\r\n",
        " http://127.0.0.1:8080",
        "http://127.0.0.1:8080 ",
        "http://127.0.0.1:8080\n",
        "http://127.0.0.1:8080\r",
        "http://127.0.0.1:8080\t",
        std::string("http://user:pa\x01ss@127.0.0.1:8080"),
        std::string("http://127.0.0.1:8080\x7f"),
        std::string("http://127.0.0.1:8080\0tail", 26),
    };
    for (const auto& url : bad_whitespace_urls) {
      const auto res = prismd::ValidateProxyUrl(url);
      PRISM_REQUIRE(!res.valid);
      PRISM_REQUIRE(res.port == 0);
      PRISM_REQUIRE(!res.error.empty());
      PRISM_REQUIRE(!HasRawControlChar(res.error));
    }
  }

  // 2. Scheme validation and ASCII case-insensitive normalization.
  {
    const std::vector<std::string> bad_schemes = {
        "127.0.0.1:8080",
        "http:127.0.0.1:8080",
        "://127.0.0.1:8080",
        "ftp://127.0.0.1:21",
        "socks4://127.0.0.1:1080",
        "socks5h://127.0.0.1:1080",
        "ws://127.0.0.1:8080",
        "bad\"\\scheme://127.0.0.1:8080",
    };
    for (const auto& url : bad_schemes) {
      const auto res = prismd::ValidateProxyUrl(url);
      PRISM_REQUIRE(!res.valid);
      PRISM_REQUIRE(!res.error.empty());
      PRISM_REQUIRE(!HasRawControlChar(res.error));
      const std::string escaped = EscapeJsonString(res.error);
      PRISM_REQUIRE(!HasRawControlChar(escaped));
    }

    const auto http_upper = prismd::ValidateProxyUrl("HTTP://proxy.local:8080");
    PRISM_REQUIRE(http_upper.valid);
    PRISM_REQUIRE(http_upper.scheme == "http");
    PRISM_REQUIRE(http_upper.host == "proxy.local");
    PRISM_REQUIRE(http_upper.port == 8080);
    PRISM_REQUIRE(!http_upper.has_auth);
    PRISM_REQUIRE(http_upper.error.empty());

    const auto https_mixed = prismd::ValidateProxyUrl("HtTpS://proxy.local:443/");
    PRISM_REQUIRE(https_mixed.valid);
    PRISM_REQUIRE(https_mixed.scheme == "https");
    PRISM_REQUIRE(https_mixed.host == "proxy.local");
    PRISM_REQUIRE(https_mixed.port == 443);
    PRISM_REQUIRE(!https_mixed.has_auth);

    const auto socks_upper = prismd::ValidateProxyUrl("SOCKS5://127.0.0.1:1080");
    PRISM_REQUIRE(socks_upper.valid);
    PRISM_REQUIRE(socks_upper.scheme == "socks5");
    PRISM_REQUIRE(socks_upper.host == "127.0.0.1");
    PRISM_REQUIRE(socks_upper.port == 1080);
  }

  // 3. Out-of-range, malformed, and boundary ports (1..65535).
  {
    const std::vector<std::string> bad_ports = {
        "http://proxy.local",
        "http://proxy.local:",
        "http://proxy.local:0",
        "http://proxy.local:65536",
        "http://proxy.local:99999",
        "http://proxy.local:4294967296",
        "http://proxy.local:99999999999999999999",
        "http://proxy.local:-1",
        "http://proxy.local:+80",
        "http://proxy.local:80a",
        "http://proxy.local:abc",
        "http://[::1]",
        "http://[::1]:",
        "http://[::1]:0",
        "http://[::1]:65536",
    };
    for (const auto& url : bad_ports) {
      const auto res = prismd::ValidateProxyUrl(url);
      PRISM_REQUIRE(!res.valid);
      PRISM_REQUIRE(res.port == 0);
      PRISM_REQUIRE(!res.error.empty());
      PRISM_REQUIRE(!HasRawControlChar(res.error));
    }

    const auto min_port = prismd::ValidateProxyUrl("http://127.0.0.1:1");
    PRISM_REQUIRE(min_port.valid);
    PRISM_REQUIRE(min_port.port == 1);

    const auto max_port = prismd::ValidateProxyUrl("https://127.0.0.1:65535");
    PRISM_REQUIRE(max_port.valid);
    PRISM_REQUIRE(max_port.port == 65535);

    const auto leading_zeros = prismd::ValidateProxyUrl("http://127.0.0.1:00080");
    PRISM_REQUIRE(!leading_zeros.valid);
    PRISM_REQUIRE(!leading_zeros.error.empty());
  }

  // 4. Host length boundaries, IPv6 brackets, paths, queries, fragments, auth.
  {
    const std::string max_host(253, 'h');
    const auto max_host_res =
        prismd::ValidateProxyUrl("http://" + max_host + ":8080");
    PRISM_REQUIRE(max_host_res.valid);
    PRISM_REQUIRE(max_host_res.host == max_host);
    PRISM_REQUIRE(max_host_res.port == 8080);

    const std::string over_host(254, 'h');
    const auto over_host_res =
        prismd::ValidateProxyUrl("http://" + over_host + ":8080");
    PRISM_REQUIRE(!over_host_res.valid);
    PRISM_REQUIRE(over_host_res.error.find("253") != std::string::npos);

    const std::vector<std::string> bad_authority_urls = {
        "http://",
        "http:///",
        "http://:8080",
        "http://[]:8080",
        "http://[::1:8080",
        "http://::1:8080",
        "http://a:b:8080",
        "http://[a[b]]:8080",
        "http://a]b:8080",
        "http://127.0.0.1:8080//",
        "http://127.0.0.1:8080/path",
        "http://127.0.0.1:8080?k=v",
        "http://127.0.0.1:8080#frag",
        "http://@127.0.0.1:8080",
        "http://useronly@127.0.0.1:8080",
        "http://:secret@127.0.0.1:8080",
        "http://user:pass@:8080",
    };
    for (const auto& url : bad_authority_urls) {
      const auto res = prismd::ValidateProxyUrl(url);
      PRISM_REQUIRE(!res.valid);
      PRISM_REQUIRE(!res.error.empty());
      PRISM_REQUIRE(!HasRawControlChar(res.error));
    }

    const auto ipv6_auth =
        prismd::ValidateProxyUrl("socks5://alice:s3cr3t@[2001:db8::1]:1080/");
    PRISM_REQUIRE(ipv6_auth.valid);
    PRISM_REQUIRE(ipv6_auth.scheme == "socks5");
    PRISM_REQUIRE(ipv6_auth.host == "2001:db8::1");
    PRISM_REQUIRE(ipv6_auth.port == 1080);
    PRISM_REQUIRE(ipv6_auth.has_auth);

    const auto empty_pass =
        prismd::ValidateProxyUrl("http://alice:@127.0.0.1:3128");
    PRISM_REQUIRE(empty_pass.valid);
    PRISM_REQUIRE(empty_pass.has_auth);
    PRISM_REQUIRE(empty_pass.host == "127.0.0.1");
    PRISM_REQUIRE(empty_pass.port == 3128);

    const auto special_pass =
        prismd::ValidateProxyUrl("https://alice:p@ss:word@127.0.0.1:8443");
    PRISM_REQUIRE(special_pass.valid);
    PRISM_REQUIRE(special_pass.has_auth);
    PRISM_REQUIRE(special_pass.host == "127.0.0.1");
    PRISM_REQUIRE(special_pass.port == 8443);
  }

  // 5. Determinism verification.
  {
    const std::string sample = "HTTPS://ops:tok3n@[::1]:8443/";
    const auto a = prismd::ValidateProxyUrl(sample);
    const auto b = prismd::ValidateProxyUrl(sample);
    PRISM_REQUIRE(a.valid == b.valid);
    PRISM_REQUIRE(a.scheme == b.scheme);
    PRISM_REQUIRE(a.host == b.host);
    PRISM_REQUIRE(a.port == b.port);
    PRISM_REQUIRE(a.has_auth == b.has_auth);
    PRISM_REQUIRE(a.error == b.error);
  }
}

void TestAuditQueryEdgeCases() {
  ScopedTempDir tmp("prismd_audit_query_edge");
  constexpr std::size_t kMaxLimit = std::numeric_limits<std::size_t>::max();

  // 1. Empty ledger queries across empty prefix, non-empty prefix, zero & huge limits.
  {
    prismd::AuditLedger empty_ledger(tmp.path() / "empty_store");
    PRISM_REQUIRE(empty_ledger.VerifyChain());
    PRISM_REQUIRE(prismd::FilterAuditByEvent(empty_ledger, "", 0).empty());
    PRISM_REQUIRE(prismd::FilterAuditByEvent(empty_ledger, "", 100).empty());
    PRISM_REQUIRE(prismd::FilterAuditByEvent(empty_ledger, "profile.", 0).empty());
    PRISM_REQUIRE(prismd::FilterAuditByEvent(empty_ledger, "profile.", 100).empty());
    PRISM_REQUIRE(
        prismd::FilterAuditByEvent(empty_ledger, "profile.", kMaxLimit).empty());
  }

  // 2. Populated ledger: case-insensitive prefix matching, limit=0, tail ordering,
  //    control-character sanitization, JSON escaping, reload, and determinism.
  const auto ledger_dir = tmp.path() / "populated_store";
  std::vector<prismd::AuditEntry> baseline_profile_matches;
  {
    prismd::AuditLedger ledger(ledger_dir);
    ledger.Append("PROFILE.create", "id=p1");
    ledger.Append("proxy.probe", "host=127.0.0.1");
    ledger.Append("profile.update", "id=p1;name=\"Alpha\"\\v1");
    ledger.Append("quota.check", "within=true");
    ledger.Append("Profile.Delete", "id=p2");
    ledger.Append(std::string("profile.ctrl\t\n\r\x01\x7f"),
                  std::string("raw=\"quote\"\\slash\n\t\x02\x1f\x7f"));
    PRISM_REQUIRE(ledger.VerifyChain());

    // Limit 0 always yields empty vector.
    PRISM_REQUIRE(prismd::FilterAuditByEvent(ledger, "", 0).empty());
    PRISM_REQUIRE(prismd::FilterAuditByEvent(ledger, "profile.", 0).empty());
    PRISM_REQUIRE(prismd::FilterAuditByEvent(ledger, "missing.", 0).empty());

    // Empty prefix mirrors AuditLedger::Tail(limit).
    const auto all_entries = prismd::FilterAuditByEvent(ledger, "", 100);
    PRISM_REQUIRE(all_entries.size() == 6);
    const auto tail_two = prismd::FilterAuditByEvent(ledger, "", 2);
    PRISM_REQUIRE(tail_two.size() == 2);
    PRISM_REQUIRE(tail_two[0].seq == 5);
    PRISM_REQUIRE(tail_two[1].seq == 6);

    // Case-insensitive prefix matching returns chronological order.
    const auto lower_q = prismd::FilterAuditByEvent(ledger, "profile.", 100);
    const auto upper_q = prismd::FilterAuditByEvent(ledger, "PROFILE.", 100);
    const auto mixed_q = prismd::FilterAuditByEvent(ledger, "PrOfIlE.", 100);
    PRISM_REQUIRE(lower_q.size() == 4);
    PRISM_REQUIRE(upper_q.size() == 4);
    PRISM_REQUIRE(mixed_q.size() == 4);
    PRISM_REQUIRE(lower_q[0].seq == 1);
    PRISM_REQUIRE(lower_q[1].seq == 3);
    PRISM_REQUIRE(lower_q[2].seq == 5);
    PRISM_REQUIRE(lower_q[3].seq == 6);
    for (std::size_t i = 0; i < lower_q.size(); ++i) {
      PRISM_REQUIRE(lower_q[i].seq == upper_q[i].seq);
      PRISM_REQUIRE(lower_q[i].hash == upper_q[i].hash);
      PRISM_REQUIRE(lower_q[i].seq == mixed_q[i].seq);
      PRISM_REQUIRE(lower_q[i].hash == mixed_q[i].hash);
    }
    baseline_profile_matches = lower_q;

    // Limit keeps the most recent matching entries in chronological order.
    const auto latest_one = prismd::FilterAuditByEvent(ledger, "profile.", 1);
    PRISM_REQUIRE(latest_one.size() == 1);
    PRISM_REQUIRE(latest_one[0].seq == 6);

    const auto latest_two = prismd::FilterAuditByEvent(ledger, "profile.", 2);
    PRISM_REQUIRE(latest_two.size() == 2);
    PRISM_REQUIRE(latest_two[0].seq == 5);
    PRISM_REQUIRE(latest_two[1].seq == 6);

    const auto max_limit_q =
        prismd::FilterAuditByEvent(ledger, "profile.", kMaxLimit);
    PRISM_REQUIRE(max_limit_q.size() == 4);

    // Substring-not-prefix, longer-than-event prefix, and unmatched prefix.
    PRISM_REQUIRE(prismd::FilterAuditByEvent(ledger, "create", 10).empty());
    PRISM_REQUIRE(
        prismd::FilterAuditByEvent(ledger, "profile.create.extra", 10).empty());
    PRISM_REQUIRE(prismd::FilterAuditByEvent(ledger, "unknown.", 10).empty());

    // Exact single-event match.
    const auto exact_q =
        prismd::FilterAuditByEvent(ledger, "PROFILE.CREATE", 10);
    PRISM_REQUIRE(exact_q.size() == 1);
    PRISM_REQUIRE(exact_q[0].seq == 1);

    // Verify sanitization of control characters and safe JSON escaping.
    for (const auto& entry : all_entries) {
      PRISM_REQUIRE(!HasRawControlChar(entry.timestamp_utc));
      PRISM_REQUIRE(!HasRawControlChar(entry.event));
      PRISM_REQUIRE(!HasRawControlChar(entry.detail));
      PRISM_REQUIRE(!HasRawControlChar(entry.prev_hash));
      PRISM_REQUIRE(!HasRawControlChar(entry.hash));

      const std::string json_row =
          "{\"event\":\"" + EscapeJsonString(entry.event) + "\",\"detail\":\"" +
          EscapeJsonString(entry.detail) + "\"}";
      PRISM_REQUIRE(!HasRawControlChar(json_row));
    }
    PRISM_REQUIRE(lower_q[3].detail.find("\"quote\"") != std::string::npos);
    PRISM_REQUIRE(lower_q[3].detail.find("\\slash") != std::string::npos);
    const std::string escaped_detail = EscapeJsonString(lower_q[3].detail);
    PRISM_REQUIRE(escaped_detail.find("\\\"quote\\\"") != std::string::npos);
    PRISM_REQUIRE(escaped_detail.find("\\\\slash") != std::string::npos);
    PRISM_REQUIRE(!HasRawControlChar(escaped_detail));
  }

  // 3. Reloaded ledger determinism check.
  {
    prismd::AuditLedger reloaded(ledger_dir);
    PRISM_REQUIRE(reloaded.VerifyChain());
    const auto reloaded_matches =
        prismd::FilterAuditByEvent(reloaded, "profile.", 100);
    PRISM_REQUIRE(reloaded_matches.size() == baseline_profile_matches.size());
    for (std::size_t i = 0; i < reloaded_matches.size(); ++i) {
      PRISM_REQUIRE(reloaded_matches[i].seq == baseline_profile_matches[i].seq);
      PRISM_REQUIRE(reloaded_matches[i].event ==
                    baseline_profile_matches[i].event);
      PRISM_REQUIRE(reloaded_matches[i].detail ==
                    baseline_profile_matches[i].detail);
      PRISM_REQUIRE(reloaded_matches[i].hash ==
                    baseline_profile_matches[i].hash);
    }
  }
}

void TestQuotaGuardEdgeCases() {
  constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();

  // 1. Pure math helpers: zero limits, exact boundaries, over-quota, overflow safety.
  {
    PRISM_REQUIRE(NearlyEqual(prismd::ComputeQuotaUtilizationPct(0, 0), 0.0));
    PRISM_REQUIRE(NearlyEqual(prismd::ComputeQuotaUtilizationPct(1, 0), 100.0));
    PRISM_REQUIRE(NearlyEqual(prismd::ComputeQuotaUtilizationPct(50, 0), 100.0));
    PRISM_REQUIRE(NearlyEqual(prismd::ComputeQuotaUtilizationPct(0, 250), 0.0));
    PRISM_REQUIRE(NearlyEqual(prismd::ComputeQuotaUtilizationPct(125, 250), 50.0));
    PRISM_REQUIRE(
        NearlyEqual(prismd::ComputeQuotaUtilizationPct(250, 250), 100.0));
    PRISM_REQUIRE(
        NearlyEqual(prismd::ComputeQuotaUtilizationPct(300, 200), 150.0));
    PRISM_REQUIRE(
        NearlyEqual(prismd::ComputeQuotaUtilizationPct(kMaxSize, kMaxSize), 100.0));

    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(0, 0) == 0);
    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(1, 0) == 0);
    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(0, 10) == 10);
    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(7, 10) == 3);
    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(10, 10) == 0);
    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(15, 10) == 0);
    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(0, kMaxSize) == kMaxSize);
    PRISM_REQUIRE(prismd::ComputeQuotaHeadroom(kMaxSize, kMaxSize) == 0);

    PRISM_REQUIRE(prismd::HasQuotaHeadroom(0, 0, 0));
    PRISM_REQUIRE(!prismd::HasQuotaHeadroom(0, 1, 0));
    PRISM_REQUIRE(!prismd::HasQuotaHeadroom(1, 0, 0));
    PRISM_REQUIRE(prismd::HasQuotaHeadroom(10, 0, 10));
    PRISM_REQUIRE(!prismd::HasQuotaHeadroom(10, 1, 10));
    PRISM_REQUIRE(!prismd::HasQuotaHeadroom(11, 0, 10));
    // Overflow-safe check: count + additional would wrap size_t if added naively.
    PRISM_REQUIRE(!prismd::HasQuotaHeadroom(10, kMaxSize, 100));
    PRISM_REQUIRE(prismd::HasQuotaHeadroom(kMaxSize, 0, kMaxSize));
    PRISM_REQUIRE(!prismd::HasQuotaHeadroom(kMaxSize, 1, kMaxSize));
  }

  // 2. Empty ProfileStore + empty SnapshotStore.
  ScopedTempDir tmp("prismd_quota_guard_edge");
  {
    prismd::ProfileStore profiles(tmp.path() / "empty_profiles");
    prismd::SnapshotStore snapshots(tmp.path() / "empty_snapshots");

    const auto def_status = prismd::CheckFleetQuota(profiles, snapshots);
    PRISM_REQUIRE(def_status.within_quota);
    PRISM_REQUIRE(def_status.profile_count == 0);
    PRISM_REQUIRE(def_status.max_profiles == 250);
    PRISM_REQUIRE(def_status.snapshot_count == 0);
    PRISM_REQUIRE(def_status.max_snapshots == 2500);
    PRISM_REQUIRE(NearlyEqual(def_status.profile_utilization_pct, 0.0));
    PRISM_REQUIRE(NearlyEqual(def_status.snapshot_utilization_pct, 0.0));

    const auto zero_limits = prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
    PRISM_REQUIRE(zero_limits.within_quota);
    PRISM_REQUIRE(zero_limits.profile_count == 0);
    PRISM_REQUIRE(zero_limits.snapshot_count == 0);
    PRISM_REQUIRE(NearlyEqual(zero_limits.profile_utilization_pct, 0.0));
    PRISM_REQUIRE(NearlyEqual(zero_limits.snapshot_utilization_pct, 0.0));
  }

  // 3. Populated stores: under quota, exact limit, profile-only breach,
  //    snapshot-only breach, zero limits, soft-delete recovery, and determinism.
  {
    prismd::ProfileStore profiles(tmp.path() / "pop_profiles");
    prismd::SnapshotStore snapshots(tmp.path() / "pop_snapshots");

    const auto p1 =
        profiles.CreateProfile("Alpha", "windows-11-rtx3060", "chromium");
    const auto p2 =
        profiles.CreateProfile("Beta", "macos-14-m2", "gecko");
    const auto p3 =
        profiles.CreateProfile("Gamma", "linux-ubuntu-mesa", "chromium");
    (void)p3;

    PRISM_REQUIRE(snapshots.CreateSnapshot(p1, "snap-1a").has_value());
    PRISM_REQUIRE(snapshots.CreateSnapshot(p1, "snap-1b").has_value());
    PRISM_REQUIRE(snapshots.CreateSnapshot(p2, "snap-2a").has_value());

    const auto under = prismd::CheckFleetQuota(profiles, snapshots, 4, 6);
    PRISM_REQUIRE(under.within_quota);
    PRISM_REQUIRE(under.profile_count == 3);
    PRISM_REQUIRE(under.max_profiles == 4);
    PRISM_REQUIRE(under.snapshot_count == 3);
    PRISM_REQUIRE(under.max_snapshots == 6);
    PRISM_REQUIRE(NearlyEqual(under.profile_utilization_pct, 75.0));
    PRISM_REQUIRE(NearlyEqual(under.snapshot_utilization_pct, 50.0));

    const auto exact = prismd::CheckFleetQuota(profiles, snapshots, 3, 3);
    PRISM_REQUIRE(exact.within_quota);
    PRISM_REQUIRE(NearlyEqual(exact.profile_utilization_pct, 100.0));
    PRISM_REQUIRE(NearlyEqual(exact.snapshot_utilization_pct, 100.0));

    const auto over_profiles =
        prismd::CheckFleetQuota(profiles, snapshots, 2, 10);
    PRISM_REQUIRE(!over_profiles.within_quota);
    PRISM_REQUIRE(NearlyEqual(over_profiles.profile_utilization_pct, 150.0));
    PRISM_REQUIRE(NearlyEqual(over_profiles.snapshot_utilization_pct, 30.0));

    const auto over_snapshots =
        prismd::CheckFleetQuota(profiles, snapshots, 10, 2);
    PRISM_REQUIRE(!over_snapshots.within_quota);
    PRISM_REQUIRE(NearlyEqual(over_snapshots.profile_utilization_pct, 30.0));
    PRISM_REQUIRE(NearlyEqual(over_snapshots.snapshot_utilization_pct, 150.0));

    const auto zero_pop = prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
    PRISM_REQUIRE(!zero_pop.within_quota);
    PRISM_REQUIRE(NearlyEqual(zero_pop.profile_utilization_pct, 100.0));
    PRISM_REQUIRE(NearlyEqual(zero_pop.snapshot_utilization_pct, 100.0));

    // Determinism on repeated identical calls.
    const auto repeat = prismd::CheckFleetQuota(profiles, snapshots, 4, 6);
    PRISM_REQUIRE(repeat.within_quota == under.within_quota);
    PRISM_REQUIRE(repeat.profile_count == under.profile_count);
    PRISM_REQUIRE(repeat.snapshot_count == under.snapshot_count);
    PRISM_REQUIRE(
        NearlyEqual(repeat.profile_utilization_pct, under.profile_utilization_pct));
    PRISM_REQUIRE(NearlyEqual(repeat.snapshot_utilization_pct,
                              under.snapshot_utilization_pct));

    // Soft-deleting p2 reduces active profile count and active snapshot count.
    PRISM_REQUIRE(profiles.DeleteProfile(p2.id));
    const auto after_delete =
        prismd::CheckFleetQuota(profiles, snapshots, 2, 2);
    PRISM_REQUIRE(after_delete.within_quota);
    PRISM_REQUIRE(after_delete.profile_count == 2);
    PRISM_REQUIRE(after_delete.snapshot_count == 2);
    PRISM_REQUIRE(NearlyEqual(after_delete.profile_utilization_pct, 100.0));
    PRISM_REQUIRE(NearlyEqual(after_delete.snapshot_utilization_pct, 100.0));
  }
}

}  // namespace

int main() {
  TestProxyProbeEdgeCases();
  TestProxyValidatorEdgeCases();
  TestAuditQueryEdgeCases();
  TestQuotaGuardEdgeCases();
  std::cout
      << R"({"suite":"prismd_probe_validator_query_quota_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
