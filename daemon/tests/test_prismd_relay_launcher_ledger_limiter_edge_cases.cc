// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Edge-Case Unit Tests for ProxyRelayManager,
// ProcessLauncher, AuditLedger, and LoopbackRateLimiter

#include <sys/stat.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "process_launcher.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "rate_limiter.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_edge_cases_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

struct ScopedEnvVar {
  std::string name;
  std::optional<std::string> previous;

  ScopedEnvVar(std::string var_name, std::optional<std::string> new_value)
      : name(std::move(var_name)) {
    if (const char* cur = std::getenv(name.c_str()); cur != nullptr) {
      previous = std::string(cur);
    }
    if (new_value.has_value()) {
      ::setenv(name.c_str(), new_value->c_str(), 1);
    } else {
      ::unsetenv(name.c_str());
    }
  }

  ~ScopedEnvVar() {
    if (previous.has_value()) {
      ::setenv(name.c_str(), previous->c_str(), 1);
    } else {
      ::unsetenv(name.c_str());
    }
  }
};

// ---------------------------------------------------------------------------
// 1. ProxyRelayManager edge cases
// ---------------------------------------------------------------------------

void TestProxyRelayHostValidationBoundaries() {
  // Valid boundary hosts: 1 char, exact 253 chars, IPv4, IPv6, hostname.
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("a"),
          "IsSafeUpstreamHost should accept 1-char host");
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost(std::string(253, 'h')),
          "IsSafeUpstreamHost should accept 253-char host");
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("127.0.0.1"),
          "IsSafeUpstreamHost should accept IPv4");
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("::1"),
          "IsSafeUpstreamHost should accept IPv6");
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("relay-01.example.net"),
          "IsSafeUpstreamHost should accept hostname with hyphens");

  // Invalid hosts: empty, overlength, whitespace, control characters, NUL, DEL.
  const std::vector<std::string> invalid_hosts = {
      "",
      std::string(254, 'h'),
      " ",
      " 127.0.0.1",
      "127.0.0.1 ",
      "proxy host.local",
      "proxy\thost.local",
      "proxy\v.local",
      "proxy\f.local",
      "proxy.local\r\nX-Injected: 1",
      "proxy.local\r",
      "proxy.local\n",
      std::string("127.0.0.1\0suffix", 16),
      "proxy\x01.local",
      "proxy\x1f.local",
      "proxy\x7f.local",
  };
  for (const auto& host : invalid_hosts) {
    Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost(host),
            "IsSafeUpstreamHost should reject invalid/control/overlength host");
  }
}

void TestProxyRelayConfigAndLifecycleEdgeCases() {
  prismd::ProxyRelayManager manager;

  // Querying or stopping unknown/empty profile IDs must fail cleanly.
  Require(!manager.GetRelay("").has_value(),
          "GetRelay should return nullopt for empty profile_id");
  Require(!manager.GetRelay("missing_profile").has_value(),
          "GetRelay should return nullopt for unknown profile_id");
  Require(!manager.StopRelay(""),
          "StopRelay should return false for empty profile_id");
  Require(!manager.StopRelay("missing_profile"),
          "StopRelay should return false for unknown profile_id");

  // Invalid configs: empty profile_id, port 0, invalid/uppercase schemes, bad hosts.
  const std::vector<prismd::ProxyRelayConfig> invalid_configs = {
      {"", "http", "127.0.0.1", 8080, "", ""},
      {"p1", "http", "127.0.0.1", 0, "", ""},
      {"p2", "", "127.0.0.1", 8080, "", ""},
      {"p3", "https", "127.0.0.1", 8080, "", ""},
      {"p4", "socks4", "127.0.0.1", 1080, "", ""},
      {"p5", "HTTP", "127.0.0.1", 8080, "", ""},
      {"p6", "SOCKS5", "127.0.0.1", 1080, "", ""},
      {"p7", "http", "", 8080, "", ""},
      {"p8", "http", "bad\r\nhost", 8080, "", ""},
      {"p9", "socks5", std::string(254, 'x'), 1080, "user", "pass"},
  };
  for (const auto& cfg : invalid_configs) {
    Require(!manager.StartRelay(cfg).has_value(),
            "StartRelay should reject invalid configuration");
  }
  Require(manager.ListRelays().empty(),
          "ListRelays should remain empty after rejected StartRelay calls");

  // Start unauthenticated HTTP relay on min valid port (1) with password only.
  prismd::ProxyRelayConfig http_cfg;
  http_cfg.profile_id = "prof_http";
  http_cfg.upstream_scheme = "http";
  http_cfg.upstream_host = "127.0.0.1";
  http_cfg.upstream_port = 1;
  http_cfg.username = "";
  http_cfg.password = "ignored_without_username";
  const auto http_info = manager.StartRelay(http_cfg);
  Require(http_info.has_value(), "StartRelay should accept min port 1");
  Require(http_info->local_host == "127.0.0.1",
          "Relay local_host must be loopback 127.0.0.1");
  Require(http_info->local_port > 0, "Relay must bind ephemeral non-zero port");
  Require(!http_info->authenticated,
          "Relay with empty username must report authenticated=false");

  // Start authenticated SOCKS5 relay on max valid port (65535).
  prismd::ProxyRelayConfig socks_cfg;
  socks_cfg.profile_id = "prof_socks";
  socks_cfg.upstream_scheme = "socks5";
  socks_cfg.upstream_host = "127.0.0.1";
  socks_cfg.upstream_port = 65535;
  socks_cfg.username = "alice";
  socks_cfg.password = "secret";
  const auto socks_info = manager.StartRelay(socks_cfg);
  Require(socks_info.has_value(), "StartRelay should accept max port 65535");
  Require(socks_info->authenticated,
          "Relay with non-empty username must report authenticated=true");
  Require(socks_info->upstream_scheme == "socks5",
          "Relay info should reflect socks5 scheme");
  Require(manager.ListRelays().size() == 2,
          "ListRelays should report both active relays");

  // Replacing an active relay for the same profile_id updates config cleanly.
  prismd::ProxyRelayConfig replacement = http_cfg;
  replacement.upstream_scheme = "socks5";
  replacement.upstream_port = 1080;
  replacement.username = "bob";
  replacement.password = "pw";
  const auto replaced = manager.StartRelay(replacement);
  Require(replaced.has_value(), "Replacing active relay should succeed");
  Require(manager.ListRelays().size() == 2,
          "Replacing relay must not duplicate profile entry");
  const auto fetched = manager.GetRelay("prof_http");
  Require(fetched.has_value() && fetched->upstream_scheme == "socks5" &&
              fetched->upstream_port == 1080 && fetched->authenticated,
          "GetRelay should reflect replaced relay configuration");

  // Double-stop returns true once, then false.
  Require(manager.StopRelay("prof_http"),
          "First StopRelay on active profile should return true");
  Require(!manager.StopRelay("prof_http"),
          "Second StopRelay on already stopped profile should return false");
  Require(manager.ListRelays().size() == 1,
          "One relay should remain after stopping prof_http");

  // StopAll clears remaining relays and is idempotent.
  manager.StopAll();
  Require(manager.ListRelays().empty(),
          "ListRelays should be empty after StopAll");
  manager.StopAll();
  Require(manager.ListRelays().empty(),
          "Repeated StopAll should remain safe and empty");
}

// ---------------------------------------------------------------------------
// 2. ProcessLauncher edge cases
// ---------------------------------------------------------------------------

void TestProcessLauncherValidationAndGuards() {
  ScopedTempDir temp_dir("launcher");
  prismd::ProfileStore store(temp_dir.path / "store");
  prismd::ProcessLauncher launcher(temp_dir.path / "launcher");

  // StopProfile / StopAll / ListRunning on empty launcher.
  Require(launcher.ListRunning().empty(),
          "Fresh ProcessLauncher should have no running processes");
  Require(!launcher.StopProfile(""),
          "StopProfile should return false for empty profile_id");
  Require(!launcher.StopProfile("nonexistent"),
          "StopProfile should return false for unknown profile_id");
  launcher.StopAll();

  // Invalid profile_id: empty, dots, traversal, slashes, control characters.
  const std::vector<std::string> bad_ids = {
      "",
      ".",
      "..",
      "../escape",
      "a/b",
      "a\\b",
      "prof..nested",
      "prof\nid",
      "prof\rid",
      "prof\tid",
      "prof\x01id",
      "prof\x7fid",
      std::string("prof\0id", 7),
  };
  for (const auto& id : bad_ids) {
    prismd::ProfileRecord rec;
    rec.id = id;
    rec.name = "EdgeTest";
    rec.anchor_id = "anchor-1";
    rec.engine_flavor = "chromium";
    const auto res = launcher.LaunchProfile(rec, store, "/bin/true", 0, "cap");
    Require(!res.ok && res.info.pid == -1,
            "LaunchProfile must reject invalid/traversal/control profile_id");
    Require(res.error.find("Invalid profile_id") != std::string::npos,
            "Error should mention Invalid profile_id");
  }

  // Control characters in binary_path, name, anchor_id, engine_flavor, capture_id.
  {
    prismd::ProfileRecord base;
    base.id = "prof_valid_01";
    base.name = "ValidName";
    base.anchor_id = "anchor-1";
    base.engine_flavor = "chromium";

    const auto r_bin = launcher.LaunchProfile(
        base, store, std::string("/bin/true\0extra", 15), 0, "cap");
    Require(!r_bin.ok && r_bin.error.find("control") != std::string::npos,
            "LaunchProfile must reject NUL in binary_path");

    prismd::ProfileRecord bad_flavor = base;
    bad_flavor.engine_flavor = "chrom\x1bium";
    const auto r_flavor =
        launcher.LaunchProfile(bad_flavor, store, "/bin/true", 0, "cap");
    Require(!r_flavor.ok && r_flavor.error.find("control") != std::string::npos,
            "LaunchProfile must reject control char in engine_flavor");

    prismd::ProfileRecord bad_anchor = base;
    bad_anchor.anchor_id = "anchor\t1";
    const auto r_anchor =
        launcher.LaunchProfile(bad_anchor, store, "/bin/true", 0, "cap");
    Require(!r_anchor.ok && r_anchor.error.find("control") != std::string::npos,
            "LaunchProfile must reject control char in anchor_id");

    prismd::ProfileRecord bad_name = base;
    bad_name.name = "Name\x7f";
    const auto r_name =
        launcher.LaunchProfile(bad_name, store, "/bin/true", 0, "cap");
    Require(!r_name.ok && r_name.error.find("control") != std::string::npos,
            "LaunchProfile must reject DEL in profile.name");

    const auto r_cap =
        launcher.LaunchProfile(base, store, "/bin/true", 0, "cap\x01id");
    Require(!r_cap.ok && r_cap.error.find("control") != std::string::npos,
            "LaunchProfile must reject control char in capture_id");
  }

  // Unverified engine must be refused when PRISM_ALLOW_TEST_BINARY is unset.
  {
    ScopedEnvVar env_unset("PRISM_ALLOW_TEST_BINARY", std::nullopt);
    prismd::ProfileRecord rec;
    rec.id = "prof_unverified";
    rec.name = "Unverified";
    rec.anchor_id = "anchor-1";
    rec.engine_flavor = "chromium";
    const auto res = launcher.LaunchProfile(rec, store, "/bin/true", 8080, "c");
    Require(!res.ok && res.info.pid == -1,
            "LaunchProfile must refuse unverified engine when test mode is off");
    Require(res.error.find("verified custom Prism engine") != std::string::npos,
            "Error should explain verified engine requirement");
  }

  // In test mode, empty / nonexistent / directory / non-executable binary paths fail.
  {
    ScopedEnvVar env_allow("PRISM_ALLOW_TEST_BINARY", std::string("1"));
    prismd::ProfileRecord rec;
    rec.id = "prof_bad_bin_checks";
    rec.name = "BadBinChecks";
    rec.anchor_id = "anchor-1";
    rec.engine_flavor = "chromium";

    const auto r_empty = launcher.LaunchProfile(rec, store, "", 0, "c");
    Require(!r_empty.ok && r_empty.info.pid == -1,
            "LaunchProfile must reject empty binary_path");

    const auto r_missing = launcher.LaunchProfile(
        rec, store, (temp_dir.path / "does_not_exist").string(), 0, "c");
    Require(!r_missing.ok && r_missing.info.pid == -1,
            "LaunchProfile must reject missing binary_path");

    const auto r_dir =
        launcher.LaunchProfile(rec, store, temp_dir.path.string(), 0, "c");
    Require(!r_dir.ok && r_dir.info.pid == -1,
            "LaunchProfile must reject directory as binary_path");

    const auto non_exec_file = temp_dir.path / "non_exec_file";
    {
      std::ofstream f(non_exec_file, std::ios::binary);
      f << "#!/bin/sh\nexit 0\n";
    }
    ::chmod(non_exec_file.c_str(), 0600);
    const auto r_non_exec =
        launcher.LaunchProfile(rec, store, non_exec_file.string(), 0, "c");
    Require(!r_non_exec.ok && r_non_exec.info.pid == -1,
            "LaunchProfile must reject non-executable file");
  }

  Require(launcher.ListRunning().empty(),
          "No processes should be running after rejected launch attempts");
}

// ---------------------------------------------------------------------------
// 3. AuditLedger edge cases
// ---------------------------------------------------------------------------

void TestAuditLedgerSanitizationTruncationAndTail() {
  ScopedTempDir temp_dir("ledger_ok");
  const auto ledger_dir = temp_dir.path / "ledger";

  {
    prismd::AuditLedger ledger(ledger_dir);
    Require(ledger.VerifyChain(),
            "Fresh empty AuditLedger must verify cleanly");
    Require(ledger.Tail().empty(), "Fresh AuditLedger Tail() must be empty");
    Require(ledger.Tail(0).empty(), "Fresh AuditLedger Tail(0) must be empty");

    // Empty event and detail.
    const auto e1 = ledger.Append("", "");
    Require(e1.seq == 1 && e1.prev_hash == "GENESIS" && e1.hash.size() == 64,
            "First entry with empty event/detail must chain from GENESIS");
    Require(e1.event.empty() && e1.detail.empty(),
            "Empty event/detail should remain empty");

    // Control characters (\t, \r, \n, \0) must be sanitized to spaces.
    const std::string raw_event("evt\twith\rcr\nlf\0nul", 18);
    const std::string raw_detail("det\t1\r\n2\0end", 12);
    const auto e2 = ledger.Append(raw_event, raw_detail);
    Require(e2.seq == 2 && e2.prev_hash == e1.hash && e2.hash.size() == 64,
            "Second entry must chain from first entry hash");
    Require(e2.event.find('\t') == std::string::npos &&
                e2.event.find('\r') == std::string::npos &&
                e2.event.find('\n') == std::string::npos &&
                e2.event.find('\0') == std::string::npos,
            "Sanitized event must not contain tab/CR/LF/NUL");
    Require(e2.detail.find('\t') == std::string::npos &&
                e2.detail.find('\r') == std::string::npos &&
                e2.detail.find('\n') == std::string::npos &&
                e2.detail.find('\0') == std::string::npos,
            "Sanitized detail must not contain tab/CR/LF/NUL");

    // Oversized detail (> 64 KiB) must be bounded to 64 KiB and still verify.
    const std::string huge_detail(70000, 'Z');
    const auto e3 = ledger.Append("large_payload", huge_detail);
    Require(e3.seq == 3 && e3.prev_hash == e2.hash,
            "Third entry must chain cleanly");
    Require(e3.detail.size() == 64 * 1024,
            "Detail exceeding 64 KiB must be truncated to 65536 bytes");

    Require(ledger.VerifyChain(),
            "Ledger chain must verify after empty, sanitized, and huge entries");

    // Tail boundary checks.
    Require(ledger.Tail(0).empty(), "Tail(0) must return empty vector");
    const auto t1 = ledger.Tail(1);
    Require(t1.size() == 1 && t1[0].seq == 3,
            "Tail(1) must return only the latest entry");
    const auto t2 = ledger.Tail(2);
    Require(t2.size() == 2 && t2[0].seq == 2 && t2[1].seq == 3,
            "Tail(2) must return the last 2 entries in order");
    const auto t_all = ledger.Tail(100);
    Require(t_all.size() == 3 && t_all[0].seq == 1 && t_all[2].seq == 3,
            "Tail(100) must return all 3 entries");
  }

  // Reloading from disk must preserve entries and pass VerifyChain().
  {
    prismd::AuditLedger reloaded(ledger_dir);
    Require(reloaded.VerifyChain(),
            "Reloaded AuditLedger must pass VerifyChain()");
    const auto entries = reloaded.Tail(10);
    Require(entries.size() == 3 && entries[0].seq == 1 &&
                entries[2].seq == 3 && entries[2].detail.size() == 64 * 1024,
            "Reloaded AuditLedger must preserve all entries accurately");
  }
}

void TestAuditLedgerTamperAndCorruptionDetection() {
  // Case A: Disk modification after valid appends breaks VerifyChain().
  {
    ScopedTempDir temp_dir("ledger_tamper");
    const auto ledger_dir = temp_dir.path / "ledger";
    prismd::AuditLedger ledger(ledger_dir);
    const auto e1 = ledger.Append("login", "ok");
    const auto e2 = ledger.Append("launch", "prof_1");
    Require(e1.seq == 1 && e2.seq == 2 && ledger.VerifyChain(),
            "Valid two-entry ledger should verify");

    const auto log_path = ledger_dir / "audit_ledger.log";
    std::string content;
    {
      std::ifstream in(log_path, std::ios::binary);
      content.assign(std::istreambuf_iterator<char>(in),
                     std::istreambuf_iterator<char>());
    }
    const auto pos = content.find("prof_1");
    Require(pos != std::string::npos, "Expected detail substring in log file");
    content.replace(pos, 6, "prof_9");
    {
      std::ofstream out(log_path, std::ios::binary | std::ios::trunc);
      out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    Require(!ledger.VerifyChain(),
            "Existing AuditLedger must fail VerifyChain() after disk tamper");
    prismd::AuditLedger reloaded(ledger_dir);
    Require(!reloaded.VerifyChain(),
            "Reloaded AuditLedger must fail VerifyChain() on tampered hash");
  }

  // Case B: Truncated trailing line (missing newline) marks ledger corrupted.
  {
    ScopedTempDir temp_dir("ledger_trunc");
    const auto ledger_dir = temp_dir.path / "ledger";
    {
      prismd::AuditLedger ledger(ledger_dir);
      Require(ledger.Append("evt", "det").seq == 1, "Initial append must work");
    }
    const auto log_path = ledger_dir / "audit_ledger.log";
    std::string content;
    {
      std::ifstream in(log_path, std::ios::binary);
      content.assign(std::istreambuf_iterator<char>(in),
                     std::istreambuf_iterator<char>());
    }
    Require(!content.empty() && content.back() == '\n',
            "Persisted ledger file should end with newline");
    content.pop_back();  // Remove terminating newline to simulate truncation.
    {
      std::ofstream out(log_path, std::ios::binary | std::ios::trunc);
      out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    prismd::AuditLedger corrupted(ledger_dir);
    Require(!corrupted.VerifyChain(),
            "Truncated trailing line without newline must fail VerifyChain()");
    const auto refused = corrupted.Append("after_corrupt", "x");
    Require(refused.seq == 0 && refused.hash.empty(),
            "Corrupted AuditLedger must refuse subsequent Append calls");
  }

  // Case C: Malformed line (bad field count / seq 0) fails load and append.
  {
    ScopedTempDir temp_dir("ledger_malformed");
    const auto ledger_dir = temp_dir.path / "ledger";
    std::filesystem::create_directories(ledger_dir);
    {
      std::ofstream out(ledger_dir / "audit_ledger.log",
                        std::ios::binary | std::ios::trunc);
      out << "0\t2026-12-09T00:00:00Z\tevt\tdet\tGENESIS\t"
          << std::string(64, 'a') << "\n";
    }
    prismd::AuditLedger bad(ledger_dir);
    Require(!bad.VerifyChain(),
            "Malformed seq=0 entry must fail VerifyChain()");
    Require(bad.Append("next", "val").seq == 0,
            "Malformed ledger must refuse Append()");
  }

  // Case D: Deleting log file under a non-empty ledger breaks VerifyChain().
  {
    ScopedTempDir temp_dir("ledger_deleted");
    const auto ledger_dir = temp_dir.path / "ledger";
    prismd::AuditLedger ledger(ledger_dir);
    Require(ledger.Append("evt", "det").seq == 1, "Append must succeed");
    std::filesystem::remove(ledger_dir / "audit_ledger.log");
    Require(!ledger.VerifyChain(),
            "Deleting backing log file must cause VerifyChain() to fail");
  }
}

// ---------------------------------------------------------------------------
// 4. LoopbackRateLimiter edge cases
// ---------------------------------------------------------------------------

void TestRateLimiterClampingAndBurstExhaustion() {
  // Zero and negative constructor limits clamp to 1.
  {
    prismd::LoopbackRateLimiter zero_lim(0, 0);
    Require(zero_lim.max_per_window() == 1,
            "max_per_window=0 must clamp to 1");
    Require(zero_lim.window_ms() == 1, "window_ms=0 must clamp to 1");
    Require(zero_lim.Allow("k", 1000), "First request at t=1000 allowed");
    Require(!zero_lim.Allow("k", 1000), "Second request in 1ms window denied");
    Require(zero_lim.Allow("k", 1001),
            "Request at exact window boundary t=1001 allowed");

    prismd::LoopbackRateLimiter neg_lim(0, -500);
    Require(neg_lim.max_per_window() == 1 && neg_lim.window_ms() == 1,
            "Negative window_ms and zero max_per_window must clamp to 1");
  }

  // Burst exhaustion, exact sliding-window expiration, and staggered refills.
  {
    prismd::LoopbackRateLimiter lim(3, 1000);
    Require(lim.Allow("client_a", 1000), "1/3 at t=1000 allowed");
    Require(lim.Allow("client_a", 1200), "2/3 at t=1200 allowed");
    Require(lim.Allow("client_a", 1500), "3/3 at t=1500 allowed");
    Require(!lim.Allow("client_a", 1999),
            "4th request at t=1999 (999ms after first) must be denied");

    // Non-monotonic backwards timestamp must not falsely expire entries.
    Require(!lim.Allow("client_a", 900),
            "Backwards timestamp must not falsely expire existing entries");

    // Independent client keys (including empty and control-char keys) are isolated.
    Require(lim.Allow("", 1999), "Empty bucket_key should be isolated");
    Require(lim.Allow("ctrl\nkey\t1", 1999),
            "Control-char bucket_key should be isolated");
    Require(lim.TrackedClientCount() == 3,
            "TrackedClientCount should reflect 3 distinct keys");

    // At t=2000, only the t=1000 entry expires (slot opens for 1 request).
    Require(lim.Allow("client_a", 2000),
            "1 slot should open at exact t=2000 boundary");
    Require(!lim.Allow("client_a", 2000),
            "Second request at t=2000 must be denied until t=2200");

    // At t=2200, the t=1200 entry expires.
    Require(lim.Allow("client_a", 2200),
            "Next slot should open at exact t=2200 boundary");
    Require(!lim.Allow("client_a", 2200),
            "Burst should be exhausted again at t=2200");

    // Reset clears all tracked clients and restores burst capacity immediately.
    lim.Reset();
    Require(lim.TrackedClientCount() == 0,
            "Reset() must clear TrackedClientCount to 0");
    Require(lim.Allow("client_a", 2200),
            "Request after Reset() must be allowed immediately");
  }
}

void TestRateLimiterCapacityBoundAndEviction() {
  prismd::LoopbackRateLimiter lim(2, 1000);
  constexpr std::size_t kCap = prismd::LoopbackRateLimiter::kMaxTrackedClients;

  // Fill up to kMaxTrackedClients at t=1000..1001.
  for (std::size_t i = 0; i < kCap; ++i) {
    const int64_t ts = (i == 0) ? 1000 : 1001;
    Require(lim.Allow("client_" + std::to_string(i), ts),
            "Initial client insertion within capacity must be allowed");
  }
  Require(lim.TrackedClientCount() == kCap,
          "TrackedClientCount must equal kMaxTrackedClients");

  // Adding a new client while none are expired must evict the stalest bucket
  // and keep TrackedClientCount bounded at kMaxTrackedClients.
  Require(lim.Allow("overflow_active", 1002),
          "Overflow client insertion must succeed via stale eviction");
  Require(lim.TrackedClientCount() == kCap,
          "TrackedClientCount must remain capped at kMaxTrackedClients");

  // Once window expires (t=5000), adding a new client prunes all expired buckets.
  Require(lim.Allow("after_expiry", 5000),
          "Client insertion after window expiry must succeed");
  Require(lim.TrackedClientCount() == 1,
          "Expired buckets must be pruned when capacity is reached");
}

}  // namespace

int main() {
  TestProxyRelayHostValidationBoundaries();
  TestProxyRelayConfigAndLifecycleEdgeCases();
  TestProcessLauncherValidationAndGuards();
  TestAuditLedgerSanitizationTruncationAndTail();
  TestAuditLedgerTamperAndCorruptionDetection();
  TestRateLimiterClampingAndBurstExhaustion();
  TestRateLimiterCapacityBoundAndEviction();

  std::cout
      << R"({"suite":"prismd_relay_launcher_ledger_limiter_edge_cases","status":"PASS"})"
      << "\n";
  return 0;
}
