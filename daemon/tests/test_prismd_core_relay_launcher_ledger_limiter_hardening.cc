// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Core ProxyRelayManager, ProcessLauncher,
// AuditLedger, and LoopbackRateLimiter

#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "audit_ledger.h"
#include "crypto_vault.h"
#include "process_launcher.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "rate_limiter.h"

namespace {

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

bool IsLowerHex64(std::string_view s) {
  if (s.size() != 64) {
    return false;
  }
  for (const char ch : s) {
    const bool digit = (ch >= '0' && ch <= '9');
    const bool hex = (ch >= 'a' && ch <= 'f');
    if (!digit && !hex) {
      return false;
    }
  }
  return true;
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

std::string ReadWholeFile(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  REQUIRE(in.is_open());
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

void TestRateLimiterClampingBurstRefillAndEviction() {
  // Constructor clamping boundaries
  {
    prismd::LoopbackRateLimiter low(0, 0);
    REQUIRE(low.max_per_window() == 1);
    REQUIRE(low.window_ms() == 1);

    prismd::LoopbackRateLimiter neg(0, -500);
    REQUIRE(neg.max_per_window() == 1);
    REQUIRE(neg.window_ms() == 1);

    prismd::LoopbackRateLimiter high(
        prismd::LoopbackRateLimiter::kMaxRequestsPerWindow + 500,
        prismd::LoopbackRateLimiter::kMaxWindowMs + 500);
    REQUIRE(high.max_per_window() ==
            prismd::LoopbackRateLimiter::kMaxRequestsPerWindow);
    REQUIRE(high.window_ms() == prismd::LoopbackRateLimiter::kMaxWindowMs);
  }

  // Burst, denial, clock regression resistance, and sliding-window refill
  {
    prismd::LoopbackRateLimiter lim(3, 1000);
    REQUIRE(lim.TrackedClientCount() == 0);

    REQUIRE(lim.Allow("client-a", 10000));
    REQUIRE(lim.Allow("client-a", 10200));
    REQUIRE(lim.Allow("client-a", 10400));
    REQUIRE(!lim.Allow("client-a", 10500));

    // Clock regression must not prematurely expire recorded timestamps
    REQUIRE(!lim.Allow("client-a", 9000));

    // Still full just before first entry expires at 11000
    REQUIRE(!lim.Allow("client-a", 10999));

    // Isolated client B still has full burst
    REQUIRE(lim.Allow("client-b", 10999));
    REQUIRE(lim.TrackedClientCount() == 2);

    // At t = 11000, the 10000 timestamp expires -> 1 slot opens
    REQUIRE(lim.Allow("client-a", 11000));
    REQUIRE(!lim.Allow("client-a", 11100));

    // At t = 11200, the 10200 timestamp expires -> 1 more slot opens
    REQUIRE(lim.Allow("client-a", 11200));

    // Reset clears all tracked clients and restores full burst
    lim.Reset();
    REQUIRE(lim.TrackedClientCount() == 0);
    REQUIRE(lim.Allow("client-a", 11200));
    REQUIRE(lim.Allow("client-a", 11200));
    REQUIRE(lim.Allow("client-a", 11200));
    REQUIRE(!lim.Allow("client-a", 11200));
  }

  // Fallback bucket key normalization & oversized key collision resistance
  {
    prismd::LoopbackRateLimiter lim(2, 1000);
    REQUIRE(lim.Allow("", 5000));
    REQUIRE(lim.Allow("   \t\r\n\x01\x7f", 5000));
    // Both mapped to kFallbackBucketKey, so a 3rd blank/control key is denied
    REQUIRE(!lim.Allow("\x02", 5000));
    REQUIRE(lim.TrackedClientCount() == 1);

    // Two oversized keys (> 256 bytes) with identical 256-byte prefix but
    // distinct suffix must hash to separate bounded buckets.
    const std::string common_prefix(300, 'k');
    const std::string key_one = common_prefix + "_alpha";
    const std::string key_two = common_prefix + "_beta";
    REQUIRE(lim.Allow(key_one, 5000));
    REQUIRE(lim.Allow(key_one, 5000));
    REQUIRE(!lim.Allow(key_one, 5000));
    REQUIRE(lim.Allow(key_two, 5000));
    REQUIRE(lim.Allow(key_two, 5000));
    REQUIRE(!lim.Allow(key_two, 5000));
    REQUIRE(lim.TrackedClientCount() == 3);
  }

  // Max tracked clients eviction bound
  {
    prismd::LoopbackRateLimiter lim(2, 60000);
    const std::size_t total_clients =
        prismd::LoopbackRateLimiter::kMaxTrackedClients + 24;
    for (std::size_t i = 0; i < total_clients; ++i) {
      REQUIRE(lim.Allow("c-" + std::to_string(i), 20000 + static_cast<int64_t>(i)));
    }
    REQUIRE(lim.TrackedClientCount() <=
            prismd::LoopbackRateLimiter::kMaxTrackedClients);
  }
}

void TestAuditLedgerSanitizationChainAndFailClosed() {
  // 1. Empty ledger, normal chain, control-byte sanitization, tail bounds
  {
    TempDirGuard tmp(MakeTempDir("prismd_core_ledger_normal"));
    prismd::AuditLedger ledger(tmp.path);
    REQUIRE(ledger.VerifyChain());
    REQUIRE(ledger.Tail(10).empty());

    std::string raw_controls = "prefix";
    for (unsigned int b = 0x00U; b <= 0x1fU; ++b) {
      raw_controls.push_back(static_cast<char>(b));
    }
    raw_controls.push_back(static_cast<char>(0x7f));
    raw_controls.append("suffix");

    const prismd::AuditEntry e1 = ledger.Append("evt\t\n\r\b\f\x01\x7f", raw_controls);
    const prismd::AuditEntry e2 = ledger.Append("profile.launch", "p-1");
    const prismd::AuditEntry e3 = ledger.Append("proxy.start", "socks5");

    REQUIRE(e1.seq == 1 && e2.seq == 2 && e3.seq == 3);
    REQUIRE(e1.prev_hash == "GENESIS");
    REQUIRE(e2.prev_hash == e1.hash);
    REQUIRE(e3.prev_hash == e2.hash);
    REQUIRE(IsLowerHex64(e1.hash) && IsLowerHex64(e2.hash) && IsLowerHex64(e3.hash));

    // Zero raw control bytes survive SanitizeField (all replaced with spaces)
    REQUIRE(HasNoRawControlBytes(e1.event));
    REQUIRE(HasNoRawControlBytes(e1.detail));
    REQUIRE(e1.event == "evt       ");
    REQUIRE(e1.detail == "prefix" + std::string(33, ' ') + "suffix");
    REQUIRE(ledger.VerifyChain());

    // Tail boundaries
    REQUIRE(ledger.Tail(0).empty());
    const auto last2 = ledger.Tail(2);
    REQUIRE(last2.size() == 2 && last2[0].seq == 2 && last2[1].seq == 3);
    const auto all = ledger.Tail(prismd::AuditLedger::kMaxTailEntries + 500);
    REQUIRE(all.size() == 3 && all[0].seq == 1 && all[2].seq == 3);

    // Reload from disk preserves chain integrity and sanitized fields
    prismd::AuditLedger reloaded(tmp.path);
    REQUIRE(reloaded.VerifyChain());
    const auto r_all = reloaded.Tail(10);
    REQUIRE(r_all.size() == 3);
    REQUIRE(r_all[0].event == e1.event && r_all[0].detail == e1.detail);
    REQUIRE(r_all[2].hash == e3.hash);

    // Tamper on disk -> VerifyChain fails and reloaded ledger blocks new appends
    const std::filesystem::path log_path = tmp.path / "audit_ledger.log";
    std::string content = ReadWholeFile(log_path);
    const std::size_t pos = content.find("profile.launch");
    REQUIRE(pos != std::string::npos);
    content.replace(pos, 14, "profile.TAMPER");
    {
      std::ofstream out(log_path, std::ios::out | std::ios::binary | std::ios::trunc);
      REQUIRE(out.is_open());
      out << content;
    }
    REQUIRE(!ledger.VerifyChain());
    prismd::AuditLedger tampered_reloaded(tmp.path);
    REQUIRE(!tampered_reloaded.VerifyChain());
    const prismd::AuditEntry blocked = tampered_reloaded.Append("after.tamper", "x");
    REQUIRE(blocked.seq == 0);
  }

  // 2. Truncated line (missing trailing newline) and symlink fail closed
  {
    TempDirGuard tmp(MakeTempDir("prismd_core_ledger_corrupt"));
    {
      std::ofstream out(tmp.path / "audit_ledger.log",
                        std::ios::out | std::ios::binary | std::ios::trunc);
      REQUIRE(out.is_open());
      out << "1\t2026-12-09T00:00:00Z\tboot\tok\tGENESIS\t"
          << prismd::Sha256Hex("partial");  // no '\n'
    }
    prismd::AuditLedger truncated(tmp.path);
    REQUIRE(!truncated.VerifyChain());
    REQUIRE(truncated.Append("x", "y").seq == 0);
  }

  {
    TempDirGuard tmp(MakeTempDir("prismd_core_ledger_symlink"));
    const std::filesystem::path target = tmp.path / "real.log";
    {
      std::ofstream out(target, std::ios::out | std::ios::binary);
      REQUIRE(out.is_open());
    }
    std::filesystem::create_symlink(target, tmp.path / "audit_ledger.log");
    prismd::AuditLedger sym_ledger(tmp.path);
    REQUIRE(!sym_ledger.VerifyChain());
    REQUIRE(sym_ledger.Append("x", "y").seq == 0);
  }

  // 3. Empty data_dir fails closed
  {
    prismd::AuditLedger empty_dir_ledger(std::filesystem::path{});
    REQUIRE(!empty_dir_ledger.VerifyChain());
    REQUIRE(empty_dir_ledger.Append("x", "y").seq == 0);
  }
}

void TestProxyRelayValidationAndLifecycle() {
  // IsSafeUpstreamHost checks
  REQUIRE(prismd::ProxyRelayManager::IsSafeUpstreamHost("127.0.0.1"));
  REQUIRE(prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy-01.example.net"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost(""));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost(std::string(254, 'a')));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy.example.net/path"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("user@proxy.example.net"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy host"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\r\n.example.net"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\x7f.example.net"));
  REQUIRE(!prismd::ProxyRelayManager::IsSafeUpstreamHost("[::1]"));

  prismd::ProxyRelayManager mgr;
  REQUIRE(mgr.ListRelays().empty());
  REQUIRE(!mgr.GetRelay("missing").has_value());
  REQUIRE(!mgr.StopRelay("missing"));

  auto make_valid_cfg = [](const std::string& profile_id,
                           const std::string& scheme) {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = profile_id;
    cfg.upstream_scheme = scheme;
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = 1080;
    cfg.username = "alice";
    cfg.password = "s3cr3t";
    return cfg;
  };

  // Invalid configurations rejected
  {
    auto bad = make_valid_cfg("", "http");
    REQUIRE(!mgr.StartRelay(bad).has_value());

    bad = make_valid_cfg("   ", "http");
    REQUIRE(!mgr.StartRelay(bad).has_value());

    bad = make_valid_cfg("prof\n1", "http");
    REQUIRE(!mgr.StartRelay(bad).has_value());

    bad = make_valid_cfg("prof-1", "ftp");
    REQUIRE(!mgr.StartRelay(bad).has_value());

    bad = make_valid_cfg("prof-1", "http");
    bad.upstream_port = 0;
    REQUIRE(!mgr.StartRelay(bad).has_value());

    // HTTP username must not contain ':'
    bad = make_valid_cfg("prof-1", "http");
    bad.username = "alice:bob";
    REQUIRE(!mgr.StartRelay(bad).has_value());

    // SOCKS5 credentials capped at 255 bytes
    bad = make_valid_cfg("prof-1", "socks5");
    bad.password = std::string(256, 'p');
    REQUIRE(!mgr.StartRelay(bad).has_value());

    // Control char in password rejected
    bad = make_valid_cfg("prof-1", "socks5");
    bad.password = "pass\r\nword";
    REQUIRE(!mgr.StartRelay(bad).has_value());
  }

  // Valid HTTP authenticated and SOCKS5 unauthenticated relays start & bind
  const auto http_info = mgr.StartRelay(make_valid_cfg("prof-http", "http"));
  REQUIRE(http_info.has_value());
  REQUIRE(http_info->local_host == "127.0.0.1");
  REQUIRE(http_info->local_port > 0);
  REQUIRE(http_info->upstream_scheme == "http");
  REQUIRE(http_info->authenticated);

  auto socks_cfg = make_valid_cfg("prof-socks", "socks5");
  socks_cfg.username.clear();
  socks_cfg.password.clear();
  const auto socks_info = mgr.StartRelay(socks_cfg);
  REQUIRE(socks_info.has_value());
  REQUIRE(socks_info->local_port > 0);
  REQUIRE(socks_info->local_port != http_info->local_port);
  REQUIRE(!socks_info->authenticated);

  REQUIRE(mgr.ListRelays().size() == 2);
  const auto fetched = mgr.GetRelay("prof-http");
  REQUIRE(fetched.has_value() && fetched->local_port == http_info->local_port);

  // Restarting an existing profile replaces it cleanly
  const auto restarted = mgr.StartRelay(make_valid_cfg("prof-http", "socks5"));
  REQUIRE(restarted.has_value());
  REQUIRE(restarted->upstream_scheme == "socks5");
  REQUIRE(mgr.ListRelays().size() == 2);

  REQUIRE(mgr.StopRelay("prof-http"));
  REQUIRE(!mgr.StopRelay("prof-http"));
  REQUIRE(mgr.ListRelays().size() == 1);

  mgr.StopAll();
  REQUIRE(mgr.ListRelays().empty());
}

void TestProcessLauncherHardeningAndLifecycle() {
  TempDirGuard tmp(MakeTempDir("prismd_core_launcher"));
  prismd::ProfileStore store(tmp.path);
  prismd::ProcessLauncher launcher(tmp.path);

  const prismd::ProfileRecord valid_profile =
      store.CreateProfile("Launcher \"Test\"\\1", "win11-rtx4070", "chromium");
  REQUIRE(!valid_profile.id.empty());

  // 1. Empty / traversal / control-char data_dir rejected
  {
    prismd::ProcessLauncher bad_launcher(std::filesystem::path{});
    const auto res = bad_launcher.LaunchProfile(valid_profile, store, "/bin/true", 0, "");
    REQUIRE(!res.ok);
  }
  {
    prismd::ProcessLauncher bad_launcher(tmp.path / ".." / "escape");
    const auto res = bad_launcher.LaunchProfile(valid_profile, store, "/bin/true", 0, "");
    REQUIRE(!res.ok);
  }

  // 2. Profile ID traversal / control chars / whitespace rejected
  {
    prismd::ProfileRecord bad = valid_profile;
    bad.id = "../escape";
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad.id = "sub/dir";
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad.id = "id\x07";
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad = valid_profile;
    bad.engine_flavor = "   ";
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "").ok);

    bad = valid_profile;
    REQUIRE(!launcher.LaunchProfile(bad, store, "/usr/bin/../bin/true", 0, "").ok);
    REQUIRE(!launcher.LaunchProfile(bad, store, "", 0, "cap\nid").ok);
  }

  // 3. Zero-stock-chrome-faking: unregistered engine is strictly refused
  ::unsetenv("PRISM_ALLOW_TEST_BINARY");
  {
    const auto res = launcher.LaunchProfile(valid_profile, store, "/bin/sleep", 0, "");
    REQUIRE(!res.ok);
    REQUIRE(res.error.find("Stock Chrome/Firefox faking is strictly refused") !=
            std::string::npos);
  }

  // 4. Register a real executable helper script via ProfileStore (SHA-256 verified)
  const std::filesystem::path fake_engine = tmp.path / "prism_test_engine.sh";
  {
    std::ofstream out(fake_engine, std::ios::out | std::ios::binary | std::ios::trunc);
    REQUIRE(out.is_open());
    out << "#!/bin/sh\nsleep 30\n";
  }
  REQUIRE(::chmod(fake_engine.c_str(), 0700) == 0);
  REQUIRE(store.RegisterEngine("chromium", "135.0.0-prism", fake_engine.string(), 35));
  REQUIRE(store.VerifyEngineIntegrity("chromium", "135.0.0-prism"));

  // 5. Symlink in profile directory hierarchy is refused
  {
    const prismd::ProfileRecord sym_prof =
        store.CreateProfile("SymlinkProfile", "win11-rtx4070", "chromium");
    const std::filesystem::path real_target = tmp.path / "symlink_target";
    REQUIRE(std::filesystem::create_directories(real_target));
    std::filesystem::create_symlink(real_target, tmp.path / "profiles" / sym_prof.id);
    const auto sym_res = launcher.LaunchProfile(sym_prof, store, "", 18080, "cap-1");
    REQUIRE(!sym_res.ok);
    REQUIRE(sym_res.error.find("symlink") != std::string::npos);
  }

  // 6. Verified engine launches cleanly, writes escaped prism_profile.json,
  //    refuses duplicate launch, and stops cleanly
  const auto launched =
      launcher.LaunchProfile(valid_profile, store, "", 18081, "cap-win-01");
  REQUIRE(launched.ok);
  REQUIRE(launched.info.pid > 0);
  REQUIRE(launched.info.profile_id == valid_profile.id);
  REQUIRE(launched.info.proxy_port == 18081);

  const std::string cfg_json = ReadWholeFile(launched.info.profile_config_path);
  REQUIRE(HasNoRawControlBytes(cfg_json.substr(0, cfg_json.size() - 1)));
  REQUIRE(cfg_json.find(R"("name":"Launcher \"Test\"\\1")") != std::string::npos);
  REQUIRE(cfg_json.find(R"("local_proxy_port":18081)") != std::string::npos);
  REQUIRE(cfg_json.find(R"("js_injection":false)") != std::string::npos);

  const auto running = launcher.ListRunning();
  REQUIRE(running.size() == 1 && running[0].profile_id == valid_profile.id);

  // Duplicate launch refused while running
  const auto dup = launcher.LaunchProfile(valid_profile, store, "", 18081, "cap-win-01");
  REQUIRE(!dup.ok);
  REQUIRE(dup.error.find("already running") != std::string::npos);

  REQUIRE(launcher.StopProfile(valid_profile.id));
  REQUIRE(!launcher.StopProfile(valid_profile.id));
  REQUIRE(launcher.ListRunning().empty());
}

}  // namespace

int main() {
  TestRateLimiterClampingBurstRefillAndEviction();
  TestAuditLedgerSanitizationChainAndFailClosed();
  TestProxyRelayValidationAndLifecycle();
  TestProcessLauncherHardeningAndLifecycle();
  std::cout
      << R"({"suite":"prismd_core_relay_launcher_ledger_limiter_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
