// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// V2 Adversarial Hardening Unit Tests for ProxyRelayManager, ProcessLauncher,
// AuditLedger, and LoopbackRateLimiter

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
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

#include "audit_ledger.h"
#include "crypto_vault.h"
#include "process_launcher.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "rate_limiter.h"

namespace {

int g_tests_passed = 0;

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

struct TempDirGuard {
  std::filesystem::path path;

  explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {}
  ~TempDirGuard() {
    std::error_code ec;
    if (!path.empty()) {
      std::filesystem::remove_all(path, ec);
    }
  }

  TempDirGuard(const TempDirGuard&) = delete;
  TempDirGuard& operator=(const TempDirGuard&) = delete;
};

std::filesystem::path MakeTempDir(const std::string& prefix) {
  static uint64_t counter = 0;
  ++counter;
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      (prefix + "_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
       std::to_string(static_cast<long long>(now)) + "_" +
       std::to_string(counter));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

std::string ReadWholeFile(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  REQUIRE(in.is_open());
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

void WriteWholeFile(const std::filesystem::path& path, const std::string& data) {
  std::ofstream out(path, std::ios::out | std::ios::binary | std::ios::trunc);
  REQUIRE(out.is_open());
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  REQUIRE(out.good());
}

bool HasNoRawControlBytes(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return false;
    }
  }
  return true;
}

std::string SendRawToLoopbackPort(uint16_t port, const std::string& payload) {
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  REQUIRE(fd >= 0);

  timeval tv{};
  tv.tv_sec = 3;
  tv.tv_usec = 0;
  ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  REQUIRE(::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) == 1);
  REQUIRE(::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);

  std::size_t sent = 0;
  while (sent < payload.size()) {
    const ssize_t w =
        ::send(fd, payload.data() + sent, payload.size() - sent, MSG_NOSIGNAL);
    if (w <= 0) {
      break;
    }
    sent += static_cast<std::size_t>(w);
  }

  std::string response;
  char buf[1024];
  while (true) {
    const ssize_t r = ::recv(fd, buf, sizeof(buf), 0);
    if (r <= 0) {
      break;
    }
    response.append(buf, static_cast<std::size_t>(r));
    if (response.find("\r\n\r\n") != std::string::npos) {
      break;
    }
  }

  ::close(fd);
  return response;
}

// ---------------------------------------------------------------------------
// 1. ProxyRelayManager: CRLF / NUL / Control-Char Injection Across All Fields
// ---------------------------------------------------------------------------
void TestProxyRelayCrlfAndNulInjection() {
  // Deep IsSafeUpstreamHost adversarial matrix
  REQUIRE(prismd::ProxyRelayManager::IsSafeUpstreamHost(std::string(253, 'a')));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost(std::string(254, 'a')));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost(
      std::string("proxy.example\0.com", 18)));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy.com?q=1"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy.com#frag"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\\evil"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\"quote"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy'quote"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy<tag>"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy;cmd"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy,other"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\t.com"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\r.com"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\n.com"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost(
      std::string("proxy") + static_cast<char>(0x80) + ".com"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost(
      std::string("proxy") + static_cast<char>(0xff) + ".com"));

  prismd::ProxyRelayManager mgr;

  auto base_cfg = []() {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = "prof-v2";
    cfg.upstream_scheme = "http";
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = 8080;
    cfg.username = "user";
    cfg.password = "pass";
    return cfg;
  };

  // Embedded NUL injection in every string field
  {
    auto cfg = base_cfg();
    cfg.profile_id = std::string("prof\0id", 7);
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = base_cfg();
    cfg.upstream_scheme = std::string("http\0", 5);
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = base_cfg();
    cfg.upstream_host = std::string("127.0.0.1\0evil", 14);
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = base_cfg();
    cfg.username = std::string("alice\0admin", 11);
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = base_cfg();
    cfg.password = std::string("secret\0tail", 11);
    REQUIRE(!mgr.StartRelay(cfg).has_value());
  }

  // CRLF / lone CR / lone LF / TAB / BEL / DEL injection in credentials & IDs
  const std::vector<std::string> bad_injections = {
      "val\r\nX-Injected: 1",
      "val\r",
      "val\n",
      "val\t",
      std::string("val") + static_cast<char>(0x07),
      std::string("val") + static_cast<char>(0x1f),
      std::string("val") + static_cast<char>(0x7f),
  };

  for (const auto& payload : bad_injections) {
    auto cfg = base_cfg();
    cfg.profile_id = payload;
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = base_cfg();
    cfg.username = payload;
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = base_cfg();
    cfg.password = payload;
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = base_cfg();
    cfg.upstream_scheme = "socks5";
    cfg.username = payload;
    REQUIRE(!mgr.StartRelay(cfg).has_value());
  }

  // Start a valid relay and verify GetRelay / StopRelay reject NUL / CRLF / overlength IDs
  const auto started = mgr.StartRelay(base_cfg());
  REQUIRE(started.has_value());
  REQUIRE(!mgr.GetRelay(std::string("prof-v2\0", 8)).has_value());
  REQUIRE(!mgr.GetRelay("prof-v2\r\n").has_value());
  REQUIRE(!mgr.GetRelay(std::string(257, 'x')).has_value());
  REQUIRE(!mgr.StopRelay(std::string("prof-v2\0", 8)));
  REQUIRE(!mgr.StopRelay("prof-v2\r\n"));
  REQUIRE(!mgr.StopRelay(std::string(257, 'x')));
  REQUIRE(mgr.GetRelay("prof-v2").has_value());

  mgr.StopAll();
  REQUIRE(mgr.ListRelays().empty());
  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 2. ProxyRelayManager: Scheme Smuggling, Port Bounds & Credential Limits
// ---------------------------------------------------------------------------
void TestProxyRelayBoundaryLimitsAndSchemes() {
  prismd::ProxyRelayManager mgr;

  auto make_cfg = [](const std::string& id, const std::string& scheme,
                     uint16_t port) {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = id;
    cfg.upstream_scheme = scheme;
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = port;
    cfg.username = "u";
    cfg.password = "p";
    return cfg;
  };

  // Scheme case / smuggling rejection
  for (const char* bad_scheme : {"HTTP", "SOCKS5", "https", "socks4", "http ",
                                 " socks5", "http\r\n", ""}) {
    REQUIRE(!mgr.StartRelay(make_cfg("s-bad", bad_scheme, 1080)).has_value());
  }

  // Port 0 rejected; port 1 and port 65535 accepted
  REQUIRE(!mgr.StartRelay(make_cfg("p-zero", "http", 0)).has_value());
  const auto p_min = mgr.StartRelay(make_cfg("p-min", "http", 1));
  REQUIRE(p_min.has_value() && p_min->upstream_port == 1);
  const auto p_max = mgr.StartRelay(make_cfg("p-max", "socks5", 65535));
  REQUIRE(p_max.has_value() && p_max->upstream_port == 65535);

  // Exact profile_id length boundary: 256 valid, 257 rejected
  const std::string id_256(256, 'p');
  const std::string id_257(257, 'p');
  REQUIRE(mgr.StartRelay(make_cfg(id_256, "http", 8080)).has_value());
  REQUIRE(!mgr.StartRelay(make_cfg(id_257, "http", 8080)).has_value());

  // HTTP credential boundaries: 512 valid, 513 rejected; password may contain ':'
  {
    auto cfg = make_cfg("http-cred-ok", "http", 8080);
    cfg.username = std::string(512, 'u');
    cfg.password = std::string(510, 'p') + ":x";
    REQUIRE(mgr.StartRelay(cfg).has_value());

    cfg = make_cfg("http-user-over", "http", 8080);
    cfg.username = std::string(513, 'u');
    REQUIRE(!mgr.StartRelay(cfg).has_value());

    cfg = make_cfg("http-pass-over", "http", 8080);
    cfg.password = std::string(513, 'p');
    REQUIRE(!mgr.StartRelay(cfg).has_value());
  }

  // SOCKS5 credential boundaries: 255 valid (colon allowed in username), 256 rejected
  {
    auto cfg = make_cfg("socks-cred-ok", "socks5", 1080);
    cfg.username = std::string(253, 'u') + ":a";
    cfg.password = std::string(255, 'p');
    REQUIRE(mgr.StartRelay(cfg).has_value());

    cfg = make_cfg("socks-user-over", "socks5", 1080);
    cfg.username = std::string(256, 'u');
    REQUIRE(!mgr.StartRelay(cfg).has_value());
  }

  mgr.StopAll();
  REQUIRE(mgr.ListRelays().empty());
  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 3. ProxyRelayManager: Live Wire-Protocol Adversarial CONNECT Requests
// ---------------------------------------------------------------------------
void TestProxyRelayLiveConnectWireAdversarial() {
  prismd::ProxyRelayManager mgr;

  prismd::ProxyRelayConfig cfg;
  cfg.profile_id = "wire-test";
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 1;  // Unreachable; malformed requests must fail before upstream
  const auto info = mgr.StartRelay(cfg);
  REQUIRE(info.has_value());
  const uint16_t port = info->local_port;
  REQUIRE(port > 0);

  // Port 0 in CONNECT authority -> 400 Bad Request
  {
    const std::string resp = SendRawToLoopbackPort(
        port, "CONNECT example.com:0 HTTP/1.1\r\nHost: example.com:0\r\n\r\n");
    REQUIRE(resp.find("HTTP/1.1 400") == 0);
  }

  // Port > 65535 (65536 and 99999) in CONNECT authority -> 400 Bad Request
  {
    const std::string resp1 = SendRawToLoopbackPort(
        port,
        "CONNECT example.com:65536 HTTP/1.1\r\nHost: example.com:65536\r\n\r\n");
    REQUIRE(resp1.find("HTTP/1.1 400") == 0);

    const std::string resp2 = SendRawToLoopbackPort(
        port,
        "CONNECT example.com:99999 HTTP/1.1\r\nHost: example.com:99999\r\n\r\n");
    REQUIRE(resp2.find("HTTP/1.1 400") == 0);
  }

  // Leading-zero port (0443) and non-numeric port -> 400 Bad Request
  {
    const std::string resp1 = SendRawToLoopbackPort(
        port, "CONNECT example.com:0443 HTTP/1.1\r\n\r\n");
    REQUIRE(resp1.find("HTTP/1.1 400") == 0);

    const std::string resp2 = SendRawToLoopbackPort(
        port, "CONNECT example.com:44a HTTP/1.1\r\n\r\n");
    REQUIRE(resp2.find("HTTP/1.1 400") == 0);
  }

  // Non-CONNECT method -> 405 Method Not Allowed
  {
    const std::string resp = SendRawToLoopbackPort(
        port, "GET http://example.com/ HTTP/1.1\r\nHost: example.com\r\n\r\n");
    REQUIRE(resp.find("HTTP/1.1 405") == 0);
  }

  // Invalid HTTP version & extra space smuggling -> 400 Bad Request
  {
    const std::string resp1 = SendRawToLoopbackPort(
        port, "CONNECT example.com:443 HTTP/2.0\r\n\r\n");
    REQUIRE(resp1.find("HTTP/1.1 400") == 0);

    const std::string resp2 = SendRawToLoopbackPort(
        port, "CONNECT a.com:443 b.com:443 HTTP/1.1\r\n\r\n");
    REQUIRE(resp2.find("HTTP/1.1 400") == 0);

    const std::string resp3 = SendRawToLoopbackPort(
        port, "CONNECT ::1:443 HTTP/1.1\r\n\r\n");
    REQUIRE(resp3.find("HTTP/1.1 400") == 0);
  }

  // Oversized headers (> 8192 bytes) -> 431 Request Header Fields Too Large
  {
    std::string huge = "CONNECT example.com:443 HTTP/1.1\r\nX-Pad: ";
    huge.append(9000, 'A');
    huge.append("\r\n\r\n");
    const std::string resp = SendRawToLoopbackPort(port, huge);
    REQUIRE(resp.find("HTTP/1.1 431") == 0);
  }

  // Embedded NUL byte in CONNECT request -> rejected (connection closed, no 200)
  {
    std::string nul_req = "CONNECT exam";
    nul_req.push_back('\0');
    nul_req += "ple.com:443 HTTP/1.1\r\n\r\n";
    const std::string resp = SendRawToLoopbackPort(port, nul_req);
    REQUIRE(resp.find("200") == std::string::npos);
  }

  REQUIRE(mgr.StopRelay("wire-test"));
  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 4. ProcessLauncher: Empty, Malformed, Overlength, and Control-Char Args
// ---------------------------------------------------------------------------
void TestProcessLauncherMalformedAndOverlengthArgs() {
  TempDirGuard tmp(MakeTempDir("prismd_v2_launcher_args"));
  prismd::ProfileStore store(tmp.path);
  prismd::ProcessLauncher launcher(tmp.path);

  const prismd::ProfileRecord base =
      store.CreateProfile("BaseProfile", "win11-rtx4070", "chromium");
  REQUIRE(!base.id.empty());

  // Bad data_dir variants: whitespace-only, NUL/CRLF, overlength (>4096)
  {
    prismd::ProcessLauncher ws_dir(std::filesystem::path("   \t"));
    REQUIRE(!ws_dir.LaunchProfile(base, store, "/bin/true", 0, "").ok);

    prismd::ProcessLauncher crlf_dir(std::filesystem::path("/tmp/bad\r\ndir"));
    REQUIRE(!crlf_dir.LaunchProfile(base, store, "/bin/true", 0, "").ok);

    prismd::ProcessLauncher huge_dir(std::filesystem::path("/" + std::string(4200, 'd')));
    REQUIRE(!huge_dir.LaunchProfile(base, store, "/bin/true", 0, "").ok);
  }

  // Bad profile.id variants: empty, ".", "..", "a..b", backslash, NUL, >128 bytes
  {
    const std::vector<std::string> bad_ids = {
        "",
        "   ",
        ".",
        "..",
        "prof..escape",
        "dir\\sub",
        std::string("prof\0nul", 8),
        "prof\r\ninject",
        std::string(129, 'i'),
    };
    for (const auto& id : bad_ids) {
      prismd::ProfileRecord bad = base;
      bad.id = id;
      REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);
    }
  }

  // Bad binary_path variants: whitespace-only, NUL, CRLF, backslash traversal, >4096 bytes
  {
    const std::vector<std::string> bad_bins = {
        "   \t",
        std::string("/bin/true\0extra", 15),
        "/bin/true\r\n",
        "C:\\foo\\..\\bar",
        "/" + std::string(4100, 'b'),
    };
    for (const auto& bin : bad_bins) {
      REQUIRE(!launcher.LaunchProfile(base, store, bin, 0, "").ok);
    }
  }

  // Bad metadata fields: control chars, NUL, and >1024 bytes
  {
    prismd::ProfileRecord bad = base;
    bad.name = std::string("bad\0name", 8);
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad = base;
    bad.name = std::string(1025, 'n');
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad = base;
    bad.anchor_id = "anchor\r\ninject";
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad = base;
    bad.anchor_id = std::string(1025, 'a');
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad = base;
    bad.engine_flavor = "";
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad = base;
    bad.engine_flavor = std::string(1025, 'e');
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    REQUIRE(!launcher.LaunchProfile(base, store, "", 0, std::string("cap\0x", 5)).ok);
    REQUIRE(!launcher.LaunchProfile(base, store, "", 0, std::string(1025, 'c')).ok);
  }

  // StopProfile rejects empty, NUL, CRLF, and overlength profile IDs
  REQUIRE(!launcher.StopProfile(""));
  REQUIRE(!launcher.StopProfile(std::string("id\0x", 4)));
  REQUIRE(!launcher.StopProfile("id\r\n"));
  REQUIRE(!launcher.StopProfile(std::string(129, 'x')));
  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 5. ProcessLauncher: Integrity Tamper, Symlink Subpaths, Reaping & StopAll
// ---------------------------------------------------------------------------
void TestProcessLauncherIntegrityReapAndStopAll() {
  TempDirGuard tmp(MakeTempDir("prismd_v2_launcher_lifecycle"));
  prismd::ProfileStore store(tmp.path);
  prismd::ProcessLauncher launcher(tmp.path);
  ::unsetenv("PRISM_ALLOW_TEST_BINARY");

  // Create a verified long-lived helper script using exec so SIGTERM is instant
  const std::filesystem::path long_bin = tmp.path / "prism_long_engine.sh";
  WriteWholeFile(long_bin, "#!/bin/sh\nexec sleep 30\n");
  REQUIRE(::chmod(long_bin.c_str(), 0700) == 0);
  REQUIRE(store.RegisterEngine("chromium", "136.0.0-prism", long_bin.string(), 40));

  // Symlink at nested prism_profile.json must be refused
  {
    const prismd::ProfileRecord sym_cfg_prof =
        store.CreateProfile("SymCfg", "win11-rtx4070", "chromium");
    const std::filesystem::path prof_dir = tmp.path / "profiles" / sym_cfg_prof.id;
    REQUIRE(std::filesystem::create_directories(prof_dir));
    const std::filesystem::path decoy = tmp.path / "decoy.json";
    WriteWholeFile(decoy, "{}");
    std::filesystem::create_symlink(decoy, prof_dir / "prism_profile.json");
    const auto res = launcher.LaunchProfile(sym_cfg_prof, store, "", 0, "cap-sym");
    REQUIRE(!res.ok);
    REQUIRE(res.error.find("symlink") != std::string::npos);
  }

  // Launch two distinct profiles with JSON-sensitive names & verify 0600 permissions + StopAll
  const prismd::ProfileRecord p1 =
      store.CreateProfile("Alpha \"Quote\"\\Slash {1}", "win11-rtx4070", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Beta 'Single'", "win11-rtx4070", "chromium");

  const auto r1 = launcher.LaunchProfile(p1, store, "", 0, "cap-\"1\"\\x");
  REQUIRE(r1.ok);
  REQUIRE(r1.info.proxy_port == 0);

  struct stat cfg_st {};
  REQUIRE(::stat(r1.info.profile_config_path.c_str(), &cfg_st) == 0);
  REQUIRE((cfg_st.st_mode & 0777) == 0600);

  const std::string cfg1 = ReadWholeFile(r1.info.profile_config_path);
  REQUIRE(!cfg1.empty() && cfg1.back() == '\n');
  REQUIRE(HasNoRawControlBytes(cfg1.substr(0, cfg1.size() - 1)));
  REQUIRE(cfg1.find(R"("name":"Alpha \"Quote\"\\Slash {1}")") != std::string::npos);
  REQUIRE(cfg1.find(R"("capture_id":"cap-\"1\"\\x")") != std::string::npos);
  REQUIRE(cfg1.find(R"("local_proxy_port":0)") != std::string::npos);

  const auto r2 = launcher.LaunchProfile(p2, store, "", 19090, "cap-2");
  REQUIRE(r2.ok);
  REQUIRE(launcher.ListRunning().size() == 2);

  launcher.StopAll();
  REQUIRE(launcher.ListRunning().empty());

  // Tampering with the registered engine binary breaks SHA-256 verification and blocks launch
  WriteWholeFile(long_bin, "#!/bin/sh\n# tampered\nexec sleep 30\n");
  REQUIRE(!store.VerifyEngineIntegrity("chromium", "136.0.0-prism"));
  const auto tampered_res = launcher.LaunchProfile(p1, store, "", 0, "");
  REQUIRE(!tampered_res.ok);

  // Register a short-lived gecko engine that exits immediately; verify automatic reaping
  const std::filesystem::path short_bin = tmp.path / "prism_short_engine.sh";
  WriteWholeFile(short_bin, "#!/bin/sh\nexit 0\n");
  REQUIRE(::chmod(short_bin.c_str(), 0700) == 0);
  REQUIRE(store.RegisterEngine("gecko", "138.0.0-prism", short_bin.string(), 36));

  const prismd::ProfileRecord p_short =
      store.CreateProfile("ShortLived", "macos-m3", "gecko");
  const auto rs = launcher.LaunchProfile(p_short, store, "", 0, "");
  REQUIRE(rs.ok);

  bool reaped = false;
  for (int i = 0; i < 40; ++i) {
    if (launcher.ListRunning().empty()) {
      reaped = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
  }
  REQUIRE(reaped);

  // Re-launching after reap must succeed
  const auto rs2 = launcher.LaunchProfile(p_short, store, "", 0, "");
  REQUIRE(rs2.ok);
  launcher.StopAll();
  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 6. AuditLedger: Deep Tamper & Chain Verification Failure Modes
// ---------------------------------------------------------------------------
void TestAuditLedgerTamperAndChainVerificationModes() {
  const std::string ts = "2026-12-09T10:00:00Z";
  auto compute_hash = [](uint64_t seq, const std::string& t,
                         const std::string& ev, const std::string& det,
                         const std::string& prev) {
    return prismd::Sha256Hex(prev + "|" + std::to_string(seq) + "|" + t + "|" +
                             ev + "|" + det);
  };

  // 1. Sequence gap (seq 1 -> seq 3 even with valid self-hash) must fail
  {
    TempDirGuard tmp(MakeTempDir("prismd_v2_ledger_seq_gap"));
    const std::string h1 = compute_hash(1, ts, "boot", "ok", "GENESIS");
    const std::string h3 = compute_hash(3, ts, "jump", "gap", h1);
    WriteWholeFile(tmp.path / "audit_ledger.log",
                   "1\t" + ts + "\tboot\tok\tGENESIS\t" + h1 + "\n" +
                       "3\t" + ts + "\tjump\tgap\t" + h1 + "\t" + h3 + "\n");
    prismd::AuditLedger ledger(tmp.path);
    REQUIRE(!ledger.VerifyChain());
    REQUIRE(ledger.Append("after", "gap").seq == 0);
    // Forensically parsed entries remain inspectable via Tail()
    REQUIRE(ledger.Tail(10).size() == 2);
  }

  // 2. Leading-zero sequence number ("01") must fail parsing
  {
    TempDirGuard tmp(MakeTempDir("prismd_v2_ledger_lead_zero"));
    const std::string h1 = compute_hash(1, ts, "boot", "ok", "GENESIS");
    WriteWholeFile(tmp.path / "audit_ledger.log",
                   "01\t" + ts + "\tboot\tok\tGENESIS\t" + h1 + "\n");
    prismd::AuditLedger ledger(tmp.path);
    REQUIRE(!ledger.VerifyChain());
    REQUIRE(ledger.Append("x", "y").seq == 0);
  }

  // 3. Uppercase hex digest must be rejected
  {
    TempDirGuard tmp(MakeTempDir("prismd_v2_ledger_upper_hex"));
    std::string h1 = compute_hash(1, ts, "boot", "ok", "GENESIS");
    for (char& c : h1) {
      if (c >= 'a' && c <= 'f') {
        c = static_cast<char>(c - 'a' + 'A');
      }
    }
    WriteWholeFile(tmp.path / "audit_ledger.log",
                   "1\t" + ts + "\tboot\tok\tGENESIS\t" + h1 + "\n");
    prismd::AuditLedger ledger(tmp.path);
    REQUIRE(!ledger.VerifyChain());
    REQUIRE(ledger.Append("x", "y").seq == 0);
  }

  // 4. Extra tab column (7 fields) and missing tab column (5 fields) rejected
  {
    TempDirGuard tmp(MakeTempDir("prismd_v2_ledger_bad_cols"));
    const std::string h1 = compute_hash(1, ts, "boot", "ok", "GENESIS");
    WriteWholeFile(tmp.path / "audit_ledger.log",
                   "1\t" + ts + "\tboot\tok\tGENESIS\t" + h1 + "\textra\n");
    prismd::AuditLedger ledger7(tmp.path);
    REQUIRE(!ledger7.VerifyChain());
    REQUIRE(ledger7.Append("x", "y").seq == 0);

    WriteWholeFile(tmp.path / "audit_ledger.log",
                   "1\t" + ts + "\tboot\tGENESIS\t" + h1 + "\n");
    prismd::AuditLedger ledger5(tmp.path);
    REQUIRE(!ledger5.VerifyChain());
    REQUIRE(ledger5.Append("x", "y").seq == 0);
  }

  // 5. Blank line injection rejected
  {
    TempDirGuard tmp(MakeTempDir("prismd_v2_ledger_blank_line"));
    const std::string h1 = compute_hash(1, ts, "boot", "ok", "GENESIS");
    WriteWholeFile(tmp.path / "audit_ledger.log",
                   "1\t" + ts + "\tboot\tok\tGENESIS\t" + h1 + "\n\n");
    prismd::AuditLedger ledger(tmp.path);
    REQUIRE(!ledger.VerifyChain());
    REQUIRE(ledger.Append("x", "y").seq == 0);
  }

  // 6. Live VerifyChain detects external deletion or directory substitution
  {
    TempDirGuard tmp(MakeTempDir("prismd_v2_ledger_deleted"));
    prismd::AuditLedger ledger(tmp.path);
    REQUIRE(ledger.Append("e1", "d1").seq == 1);
    REQUIRE(ledger.VerifyChain());
    std::filesystem::remove(tmp.path / "audit_ledger.log");
    REQUIRE(!ledger.VerifyChain());
    REQUIRE(std::filesystem::create_directory(tmp.path / "audit_ledger.log"));
    REQUIRE(!ledger.VerifyChain());
  }

  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 7. AuditLedger: Control-Char / JSON-Hostile Escaping & Field Length Bounds
// ---------------------------------------------------------------------------
void TestAuditLedgerControlCharsJsonPunctuationAndBounds() {
  TempDirGuard tmp(MakeTempDir("prismd_v2_ledger_json_ctrl"));
  prismd::AuditLedger ledger(tmp.path);

  // Combine JSON-sensitive characters with embedded NUL, tab, CR, LF, ESC, DEL
  std::string hostile_event = R"({"ev":"a\b")";
  hostile_event.push_back('\0');
  hostile_event += "\t\r\n\x1b\x7f}";

  std::string hostile_detail = R"([{"k":"v\"\\"},)";
  for (unsigned int b = 0x00U; b <= 0x1fU; ++b) {
    hostile_detail.push_back(static_cast<char>(b));
  }
  hostile_detail.push_back(static_cast<char>(0x7f));
  hostile_detail += "]";

  const prismd::AuditEntry e1 = ledger.Append(hostile_event, hostile_detail);
  REQUIRE(e1.seq == 1);
  REQUIRE(HasNoRawControlBytes(e1.event));
  REQUIRE(HasNoRawControlBytes(e1.detail));
  // Printable JSON punctuation preserved verbatim
  REQUIRE(e1.event.find(R"({"ev":"a\b")") == 0);
  REQUIRE(e1.detail.find(R"([{"k":"v\"\\"},)") == 0);

  // Overlength field (> 64 KiB) is safely bounded without breaking serialization
  const std::string huge_detail(80000, 'Z');
  const prismd::AuditEntry e2 = ledger.Append("bulk.dump", huge_detail);
  REQUIRE(e2.seq == 2);
  REQUIRE(e2.detail.size() <= 65536);
  REQUIRE(ledger.VerifyChain());

  // Verify on-disk framing: strictly 2 lines, each with exactly 5 tabs (6 fields)
  const std::string raw = ReadWholeFile(tmp.path / "audit_ledger.log");
  std::size_t line_count = 0;
  std::size_t pos = 0;
  while (pos < raw.size()) {
    const std::size_t nl = raw.find('\n', pos);
    REQUIRE(nl != std::string::npos);
    const std::string_view line(raw.data() + pos, nl - pos);
    std::size_t tabs = 0;
    for (char c : line) {
      if (c == '\t') {
        ++tabs;
      } else {
        const unsigned char uc = static_cast<unsigned char>(c);
        REQUIRE(uc >= 0x20U && uc != 0x7FU);
      }
    }
    REQUIRE(tabs == 5);
    ++line_count;
    pos = nl + 1;
  }
  REQUIRE(line_count == 2);

  // Reload from disk matches in-memory entries byte-for-byte
  prismd::AuditLedger reloaded(tmp.path);
  REQUIRE(reloaded.VerifyChain());
  const auto entries = reloaded.Tail(10);
  REQUIRE(entries.size() == 2);
  REQUIRE(entries[0].event == e1.event && entries[0].detail == e1.detail);
  REQUIRE(entries[1].detail.size() == e2.detail.size());
  REQUIRE(entries[1].hash == e2.hash);
  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 8. LoopbackRateLimiter: Extreme Clamping, Overflow Safety & Clock Regression
// ---------------------------------------------------------------------------
void TestRateLimiterClampingAndTimestampEdges() {
  // Extreme lower and upper clamping
  {
    prismd::LoopbackRateLimiter min_lim(0, std::numeric_limits<int64_t>::min());
    REQUIRE(min_lim.max_per_window() == 1);
    REQUIRE(min_lim.window_ms() == 1);

    prismd::LoopbackRateLimiter max_lim(std::numeric_limits<std::size_t>::max(),
                                        std::numeric_limits<int64_t>::max());
    REQUIRE(max_lim.max_per_window() ==
            prismd::LoopbackRateLimiter::kMaxRequestsPerWindow);
    REQUIRE(max_lim.window_ms() == prismd::LoopbackRateLimiter::kMaxWindowMs);

    prismd::LoopbackRateLimiter exact_min(1, 1);
    REQUIRE(exact_min.Allow("k", 100));
    REQUIRE(!exact_min.Allow("k", 100));
    REQUIRE(exact_min.Allow("k", 101));
  }

  // Clock regression on a partially filled bucket must not cause early expiry
  {
    prismd::LoopbackRateLimiter lim(2, 1000);
    REQUIRE(lim.Allow("clk", 5000));
    // Regressed timestamp 4000 is allowed (2nd slot) and recorded >= 5000
    REQUIRE(lim.Allow("clk", 4000));
    REQUIRE(!lim.Allow("clk", 5500));
    // At 5999, neither slot should have expired
    REQUIRE(!lim.Allow("clk", 5999));
    // At 6000, both slots expire
    REQUIRE(lim.Allow("clk", 6000));
    REQUIRE(lim.Allow("clk", 6000));
    REQUIRE(!lim.Allow("clk", 6000));
  }

  // Near-INT64_MAX timestamps must not trigger signed overflow
  {
    prismd::LoopbackRateLimiter lim(2, 1000);
    const int64_t t_base = std::numeric_limits<int64_t>::max() - 5000;
    REQUIRE(lim.Allow("hi", t_base));
    REQUIRE(lim.Allow("hi", t_base + 500));
    REQUIRE(!lim.Allow("hi", t_base + 999));
    REQUIRE(lim.Allow("hi", t_base + 1000));
  }

  // Default steady-clock path (now_ms == 0) enforces burst limit
  {
    prismd::LoopbackRateLimiter lim(3, 60000);
    REQUIRE(lim.Allow("steady-key"));
    REQUIRE(lim.Allow("steady-key"));
    REQUIRE(lim.Allow("steady-key"));
    REQUIRE(!lim.Allow("steady-key"));
  }

  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 9. LoopbackRateLimiter: Multi-Key Isolation, NUL Keys & 256/257 Boundaries
// ---------------------------------------------------------------------------
void TestRateLimiterMultiKeyIsolationAndBoundaries() {
  prismd::LoopbackRateLimiter lim(2, 1000);

  // 64 interleaved keys: exhausting one never impacts any other
  for (int i = 0; i < 64; ++i) {
    const std::string k = "tenant-" + std::to_string(i);
    REQUIRE(lim.Allow(k, 10000 + i));
    REQUIRE(lim.Allow(k, 10000 + i));
    REQUIRE(!lim.Allow(k, 10000 + i));
  }
  REQUIRE(lim.TrackedClientCount() == 64);

  // Expiring tenant-0 at t=11000 only frees tenant-0, leaving tenant-63 blocked
  REQUIRE(lim.Allow("tenant-0", 11000));
  REQUIRE(!lim.Allow("tenant-63", 11000));

  lim.Reset();
  REQUIRE(lim.TrackedClientCount() == 0);

  // Embedded NUL bytes in distinct visible keys stay isolated
  const std::string nul_a("user\0alpha", 10);
  const std::string nul_b("user\0beta", 9);
  REQUIRE(lim.Allow(nul_a, 20000));
  REQUIRE(lim.Allow(nul_a, 20000));
  REQUIRE(!lim.Allow(nul_a, 20000));
  REQUIRE(lim.Allow(nul_b, 20000));
  REQUIRE(lim.Allow(nul_b, 20000));
  REQUIRE(!lim.Allow(nul_b, 20000));

  // Exact 257-byte keys differing only at the final byte stay isolated
  const std::string k257_a = std::string(256, 'x') + "1";
  const std::string k257_b = std::string(256, 'x') + "2";
  REQUIRE(lim.Allow(k257_a, 20000));
  REQUIRE(lim.Allow(k257_a, 20000));
  REQUIRE(!lim.Allow(k257_a, 20000));
  REQUIRE(lim.Allow(k257_b, 20000));
  REQUIRE(lim.Allow(k257_b, 20000));
  REQUIRE(!lim.Allow(k257_b, 20000));

  // All-NUL / all-control keys map to fallback bucket without affecting visible keys
  REQUIRE(lim.Allow(std::string(4, '\0'), 20000));
  REQUIRE(lim.Allow("\x01\x1f\x7f", 20000));
  REQUIRE(!lim.Allow("   \r\n\t", 20000));
  REQUIRE(lim.Allow("visible-ok", 20000));
  ++g_tests_passed;
}

// ---------------------------------------------------------------------------
// 10. LoopbackRateLimiter: Concurrent Multi-Thread Exact Quota Enforcement
// ---------------------------------------------------------------------------
void TestRateLimiterConcurrentThreadSafety() {
  // Shared key contention: exact 50 allows out of 8 * 20 = 160 concurrent calls
  {
    prismd::LoopbackRateLimiter lim(50, 60000);
    std::atomic<int> allowed_count{0};
    std::vector<std::thread> workers;
    workers.reserve(8);
    for (int t = 0; t < 8; ++t) {
      workers.emplace_back([&]() {
        for (int i = 0; i < 20; ++i) {
          if (lim.Allow("shared-hot-key", 100000)) {
            allowed_count.fetch_add(1, std::memory_order_relaxed);
          }
        }
      });
    }
    for (auto& w : workers) {
      w.join();
    }
    REQUIRE(allowed_count.load() == 50);
    REQUIRE(lim.TrackedClientCount() == 1);
  }

  // Per-thread isolated keys: each of 8 threads gets exactly 10 allows
  {
    prismd::LoopbackRateLimiter lim(10, 60000);
    std::vector<int> per_thread_allowed(8, 0);
    std::vector<std::thread> workers;
    workers.reserve(8);
    for (int t = 0; t < 8; ++t) {
      workers.emplace_back([&, t]() {
        const std::string key = "worker-" + std::to_string(t);
        int local_ok = 0;
        for (int i = 0; i < 25; ++i) {
          if (lim.Allow(key, 200000)) {
            ++local_ok;
          }
        }
        per_thread_allowed[static_cast<std::size_t>(t)] = local_ok;
      });
    }
    for (auto& w : workers) {
      w.join();
    }
    for (int count : per_thread_allowed) {
      REQUIRE(count == 10);
    }
    REQUIRE(lim.TrackedClientCount() == 8);
  }

  ++g_tests_passed;
}

}  // namespace

int main() {
  TestProxyRelayCrlfAndNulInjection();
  TestProxyRelayBoundaryLimitsAndSchemes();
  TestProxyRelayLiveConnectWireAdversarial();
  TestProcessLauncherMalformedAndOverlengthArgs();
  TestProcessLauncherIntegrityReapAndStopAll();
  TestAuditLedgerTamperAndChainVerificationModes();
  TestAuditLedgerControlCharsJsonPunctuationAndBounds();
  TestRateLimiterClampingAndTimestampEdges();
  TestRateLimiterMultiKeyIsolationAndBoundaries();
  TestRateLimiterConcurrentThreadSafety();

  std::cout << R"({"suite":"prismd_relay_launcher_ledger_limiter_v2_hardening","tests_passed":)"
            << g_tests_passed << R"(,"status":"PASS"})"
            << "\n";
  return 0;
}
