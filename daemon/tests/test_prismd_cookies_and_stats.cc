// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (Netscape Cookie Parser & Daemon Stats)

#include "../src/audit/audit_ledger.h"
#include "../src/profiles/cookie_parser.h"
#include "../src/core/daemon_stats.h"
#include "../src/anchors/device_capture.h"
#include "../src/core/process_launcher.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_relay.h"

#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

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

class ScopedExecStub {
 public:
  ScopedExecStub(const std::filesystem::path& preferred_dir,
                 std::string_view filename) {
    if (TryCreate(preferred_dir / filename)) {
      return;
    }
    // Fallback when temp_directory_path() is mounted noexec.
    std::ostringstream fallback_name;
    fallback_name << ".tmp_" << static_cast<long long>(::getpid()) << '_'
                  << filename;
    PRISM_REQUIRE(TryCreate(std::filesystem::current_path() / fallback_name.str()));
  }

  ~ScopedExecStub() {
    if (!path_.empty()) {
      std::error_code ec;
      std::filesystem::remove(path_, ec);
    }
  }

  ScopedExecStub(const ScopedExecStub&) = delete;
  ScopedExecStub& operator=(const ScopedExecStub&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  bool TryCreate(const std::filesystem::path& candidate) {
    {
      std::ofstream out(candidate,
                        std::ios::out | std::ios::binary | std::ios::trunc);
      if (!out.is_open()) {
        return false;
      }
      out << "#!/bin/sh\nexec sleep 30\n";
      out.flush();
      if (!out.good()) {
        return false;
      }
    }
    if (::chmod(candidate.c_str(), 0755) != 0 ||
        ::access(candidate.c_str(), X_OK) != 0) {
      std::error_code ec;
      std::filesystem::remove(candidate, ec);
      return false;
    }
    path_ = candidate;
    return true;
  }

  std::filesystem::path path_;
};

void TestParseNetscapeCookies() {
  // 1. Empty input produces zero cookies and zero skipped lines.
  {
    const auto empty = prismd::ParseNetscapeCookies("");
    PRISM_REQUIRE(empty.cookies.empty());
    PRISM_REQUIRE(empty.skipped_lines == 0);
  }

  // 2. Mixed valid (#HttpOnly_, standard 7-column, CRLF), comment/blank, and malformed rows.
  const std::string sample =
      "# Netscape HTTP Cookie File\n"
      "# https://curl.se/docs/http-cookies.html\r\n"
      "   # indented comment line\n"
      "\n"
      "   \t  \r\n"
      "#HttpOnly_.example.com\tTRUE\t/\tTRUE\t1767225600\tsession_id\tabc123xyz\n"
      "app.prism.local\tFALSE\t/dashboard\tFALSE\t0\ttheme\tdark\r\n"
      ".sub.prism.test\ttrue\t/api\tfalse\t1893456000\tempty_val\t\n"
      // Malformed lines below (6 total):
      "too_few_columns\tTRUE\t/\tFALSE\t12345\n"
      "too.many.cols\tTRUE\t/\tFALSE\t12345\tname\tval\textra\n"
      "bad.bool1.com\tMAYBE\t/\tTRUE\t12345\tk\tv\n"
      "bad.bool2.com\tTRUE\t/\t1\t12345\tk\tv\n"
      "bad.exp.com\tTRUE\t/\tFALSE\tnot_a_number\tk\tv\n"
      "empty.name.com\tTRUE\t/\tFALSE\t12345\t\tv\n";

  const auto parsed = prismd::ParseNetscapeCookies(sample);
  PRISM_REQUIRE(parsed.cookies.size() == 3);
  PRISM_REQUIRE(parsed.skipped_lines == 6);

  // Verify #HttpOnly_ row.
  const auto& c0 = parsed.cookies[0];
  PRISM_REQUIRE(c0.domain == ".example.com");
  PRISM_REQUIRE(c0.include_subdomains == true);
  PRISM_REQUIRE(c0.path == "/");
  PRISM_REQUIRE(c0.secure == true);
  PRISM_REQUIRE(c0.expires == 1767225600);
  PRISM_REQUIRE(c0.name == "session_id");
  PRISM_REQUIRE(c0.value == "abc123xyz");

  // Verify standard 7-column row with CRLF.
  const auto& c1 = parsed.cookies[1];
  PRISM_REQUIRE(c1.domain == "app.prism.local");
  PRISM_REQUIRE(c1.include_subdomains == false);
  PRISM_REQUIRE(c1.path == "/dashboard");
  PRISM_REQUIRE(c1.secure == false);
  PRISM_REQUIRE(c1.expires == 0);
  PRISM_REQUIRE(c1.name == "theme");
  PRISM_REQUIRE(c1.value == "dark");

  // Verify lowercase boolean tokens and empty value.
  const auto& c2 = parsed.cookies[2];
  PRISM_REQUIRE(c2.domain == ".sub.prism.test");
  PRISM_REQUIRE(c2.include_subdomains == true);
  PRISM_REQUIRE(c2.path == "/api");
  PRISM_REQUIRE(c2.secure == false);
  PRISM_REQUIRE(c2.expires == 1893456000);
  PRISM_REQUIRE(c2.name == "empty_val");
  PRISM_REQUIRE(c2.value.empty());
}

void TestComputeDaemonStats() {
  ScopedTempDir tmp("prismd_stats_test");

  prismd::ProfileStore store(tmp.path());
  prismd::ProxyRelayManager relays;
  prismd::ProcessLauncher launcher(tmp.path());
  prismd::DeviceCaptureStore captures(tmp.path());
  prismd::AuditLedger ledger(tmp.path());

  // 1. Initial empty state.
  {
    const auto initial =
        prismd::ComputeDaemonStats(store, relays, launcher, captures, ledger);
    PRISM_REQUIRE(initial.profiles_total == 0);
    PRISM_REQUIRE(initial.chromium_profiles == 0);
    PRISM_REQUIRE(initial.gecko_profiles == 0);
    PRISM_REQUIRE(initial.registered_engines == 0);
    PRISM_REQUIRE(initial.active_relays == 0);
    PRISM_REQUIRE(initial.running_processes == 0);
    PRISM_REQUIRE(initial.stored_captures == 0);
    PRISM_REQUIRE(initial.audit_chain_valid == true);
  }

  // 2. Populate ProfileStore (2 chromium, 1 gecko, 1 registered engine).
  const auto p_chr_1 =
      store.CreateProfile("Work Chromium", "anchor-c1", "chromium");
  const auto p_chr_2 =
      store.CreateProfile("Personal Chromium", "anchor-c2", "chromium");
  const auto p_gecko =
      store.CreateProfile("Research Gecko", "anchor-g1", "gecko");
  PRISM_REQUIRE(!p_chr_1.id.empty());
  PRISM_REQUIRE(!p_chr_2.id.empty());
  PRISM_REQUIRE(!p_gecko.id.empty());

  ScopedExecStub engine_stub(tmp.path(), "prism_chromium_stub.sh");
  PRISM_REQUIRE(
      store.RegisterEngine("chromium", "130.0.0", engine_stub.path().string()));

  // 3. Start 2 loopback proxy relays.
  prismd::ProxyRelayConfig relay_cfg_1;
  relay_cfg_1.profile_id = p_chr_1.id;
  relay_cfg_1.upstream_scheme = "http";
  relay_cfg_1.upstream_host = "127.0.0.1";
  relay_cfg_1.upstream_port = 18080;
  const auto relay_1 = relays.StartRelay(relay_cfg_1);
  PRISM_REQUIRE(relay_1.has_value());
  PRISM_REQUIRE(relay_1->local_port > 0);

  prismd::ProxyRelayConfig relay_cfg_2;
  relay_cfg_2.profile_id = p_gecko.id;
  relay_cfg_2.upstream_scheme = "socks5";
  relay_cfg_2.upstream_host = "127.0.0.1";
  relay_cfg_2.upstream_port = 11080;
  const auto relay_2 = relays.StartRelay(relay_cfg_2);
  PRISM_REQUIRE(relay_2.has_value());
  PRISM_REQUIRE(relay_2->local_port > 0);

  // 4. Import 2 coherent device captures.
  const auto cap_1 = captures.ImportCapture(
      "cap-win-01",
      "windows",
      "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0, D3D11)",
      "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36",
      "America/New_York",
      "en-US",
      R"({"capture_id":"cap-win-01","os_family":"windows"})");
  PRISM_REQUIRE(cap_1.ok);

  const auto cap_2 = captures.ImportCapture(
      "cap-mac-01",
      "macos",
      "Apple M2 Pro",
      "Mozilla/5.0 (Macintosh; Intel Mac OS X 14_5) AppleWebKit/537.36",
      "America/Los_Angeles",
      "en-US",
      R"({"capture_id":"cap-mac-01","os_family":"macos"})");
  PRISM_REQUIRE(cap_2.ok);

  // 5. Launch 1 profile process using the registered verified engine stub.
  const auto launch = launcher.LaunchProfile(
      p_chr_1, store, engine_stub.path().string(), relay_1->local_port,
      "cap-win-01");
  PRISM_REQUIRE(launch.ok);
  PRISM_REQUIRE(launch.info.pid > 0);

  // 6. Append entries to AuditLedger.
  ledger.Append("profile.create", p_chr_1.id);
  ledger.Append("session.launch", p_chr_1.id);

  // 7. Verify all aggregated stats.
  {
    const auto active =
        prismd::ComputeDaemonStats(store, relays, launcher, captures, ledger);
    PRISM_REQUIRE(active.profiles_total == 3);
    PRISM_REQUIRE(active.chromium_profiles == 2);
    PRISM_REQUIRE(active.gecko_profiles == 1);
    PRISM_REQUIRE(active.registered_engines == 1);
    PRISM_REQUIRE(active.active_relays == 2);
    PRISM_REQUIRE(active.running_processes == 1);
    PRISM_REQUIRE(active.stored_captures == 2);
    PRISM_REQUIRE(active.audit_chain_valid == true);
  }

  // 8. Stop process, stop one relay, delete one chromium profile, and re-verify.
  PRISM_REQUIRE(launcher.StopProfile(p_chr_1.id));
  PRISM_REQUIRE(relays.StopRelay(p_gecko.id));
  PRISM_REQUIRE(store.DeleteProfile(p_chr_2.id));

  {
    const auto updated =
        prismd::ComputeDaemonStats(store, relays, launcher, captures, ledger);
    PRISM_REQUIRE(updated.profiles_total == 2);
    PRISM_REQUIRE(updated.chromium_profiles == 1);
    PRISM_REQUIRE(updated.gecko_profiles == 1);
    PRISM_REQUIRE(updated.registered_engines == 1);
    PRISM_REQUIRE(updated.active_relays == 1);
    PRISM_REQUIRE(updated.running_processes == 0);
    PRISM_REQUIRE(updated.stored_captures == 2);
    PRISM_REQUIRE(updated.audit_chain_valid == true);
  }

  relays.StopAll();
  launcher.StopAll();

  // 9. Verify tampered AuditLedger surfaces audit_chain_valid == false.
  const std::filesystem::path audit_path = tmp.path() / "audit_ledger.log";
  {
    std::string audit_content;
    {
      std::ifstream in(audit_path, std::ios::in | std::ios::binary);
      PRISM_REQUIRE(in.is_open());
      std::ostringstream buf;
      buf << in.rdbuf();
      audit_content = buf.str();
    }
    const std::string target = "session.launch";
    const std::size_t pos = audit_content.find(target);
    PRISM_REQUIRE(pos != std::string::npos);
    audit_content.replace(pos, target.size(), "tampered.event");

    std::ofstream out(audit_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    PRISM_REQUIRE(out.is_open());
    out << audit_content;
    out.flush();
    PRISM_REQUIRE(out.good());
  }

  prismd::AuditLedger tampered_ledger(tmp.path());
  const auto after_tamper = prismd::ComputeDaemonStats(
      store, relays, launcher, captures, tampered_ledger);
  PRISM_REQUIRE(after_tamper.active_relays == 0);
  PRISM_REQUIRE(after_tamper.audit_chain_valid == false);
}

}  // namespace

int main() {
  TestParseNetscapeCookies();
  TestComputeDaemonStats();
  std::cout << R"({"suite":"prismd_cookies_and_stats","status":"PASS"})"
            << '\n';
  return 0;
}
