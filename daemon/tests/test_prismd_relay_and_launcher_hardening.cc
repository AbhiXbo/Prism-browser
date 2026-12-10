// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 ProxyRelayManager and ProcessLauncher Hardening

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "process_launcher.h"
#include "profile_store.h"
#include "proxy_relay.h"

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
           ("prismd_relay_launcher_hardening_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestIsSafeUpstreamHostValid() {
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("127.0.0.1"),
          "IsSafeUpstreamHost should accept 127.0.0.1");
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy.example.com"),
          "IsSafeUpstreamHost should accept proxy.example.com");
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("localhost"),
          "IsSafeUpstreamHost should accept localhost");
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost("::1"),
          "IsSafeUpstreamHost should accept ::1");

  const std::string max_len_host(253, 'a');
  Require(prismd::ProxyRelayManager::IsSafeUpstreamHost(max_len_host),
          "IsSafeUpstreamHost should accept 253-char host");
}

void TestIsSafeUpstreamHostInvalid() {
  // Empty host
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost(""),
          "IsSafeUpstreamHost should reject empty host");

  // Whitespace
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost(" 127.0.0.1"),
          "IsSafeUpstreamHost should reject leading space");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost("127.0.0.1 "),
          "IsSafeUpstreamHost should reject trailing space");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy .example.com"),
          "IsSafeUpstreamHost should reject embedded space");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\t.example.com"),
          "IsSafeUpstreamHost should reject tab character");

  // CRLF and control characters
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost(
              "proxy.example.com\r\nX-Injected: 1"),
          "IsSafeUpstreamHost should reject CRLF header injection");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy.example.com\r"),
          "IsSafeUpstreamHost should reject CR");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy.example.com\n"),
          "IsSafeUpstreamHost should reject LF");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost(
              std::string("127.0.0.1\0evil", 14)),
          "IsSafeUpstreamHost should reject embedded NUL");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\x01.example.com"),
          "IsSafeUpstreamHost should reject low control character");
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost("proxy\x7f.example.com"),
          "IsSafeUpstreamHost should reject DEL character");

  // Overlength (>253 chars)
  const std::string over_253(254, 'a');
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost(over_253),
          "IsSafeUpstreamHost should reject 254-char host");
  const std::string over_300(300, 'b');
  Require(!prismd::ProxyRelayManager::IsSafeUpstreamHost(over_300),
          "IsSafeUpstreamHost should reject 300-char host");
}

void TestStartRelayRejectsPortZeroAndInvalidHost() {
  prismd::ProxyRelayManager manager;

  // Reject upstream_port == 0
  {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = "prof_port_zero";
    cfg.upstream_scheme = "http";
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = 0;
    const auto res = manager.StartRelay(cfg);
    Require(!res.has_value(), "StartRelay should reject port 0");
  }

  // Reject invalid hosts with valid port
  const std::vector<std::string> bad_hosts = {
      "",
      "proxy example.com",
      "proxy.example.com\r\nHost: evil",
      "proxy.example.com\n",
      std::string("127.0.0.1\0bad", 13),
      std::string(254, 'z'),
  };
  for (const auto& host : bad_hosts) {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = "prof_bad_host";
    cfg.upstream_scheme = "http";
    cfg.upstream_host = host;
    cfg.upstream_port = 8080;
    const auto res = manager.StartRelay(cfg);
    Require(!res.has_value(), "StartRelay should reject invalid upstream_host");
  }

  // Reject invalid scheme and empty profile_id
  {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = "";
    cfg.upstream_scheme = "http";
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = 8080;
    Require(!manager.StartRelay(cfg).has_value(),
            "StartRelay should reject empty profile_id");
  }
  {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = "prof_bad_scheme";
    cfg.upstream_scheme = "ftp";
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = 8080;
    Require(!manager.StartRelay(cfg).has_value(),
            "StartRelay should reject unsupported upstream_scheme");
  }

  Require(manager.ListRelays().empty(),
          "No relays should be active after rejected StartRelay calls");

  // Positive sanity check: valid loopback config starts and stops cleanly
  {
    prismd::ProxyRelayConfig cfg;
    cfg.profile_id = "prof_valid_relay";
    cfg.upstream_scheme = "http";
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = 8080;
    const auto info = manager.StartRelay(cfg);
    Require(info.has_value(), "StartRelay should accept valid host and port");
    Require(info->local_host == "127.0.0.1",
            "Relay should bind strictly to 127.0.0.1");
    Require(info->local_port > 0,
            "Relay should allocate a non-zero ephemeral loopback port");
    Require(info->upstream_host == "127.0.0.1" && info->upstream_port == 8080,
            "Relay info should reflect configured upstream");
    Require(manager.StopRelay("prof_valid_relay"),
            "StopRelay should stop active relay cleanly");
    Require(manager.ListRelays().empty(),
            "Relays list should be empty after StopRelay");
  }
}

void TestProcessLauncherRejectsControlCharBinaryPaths() {
  ScopedTempDir temp_dir("ctrl_bin");
  prismd::ProfileStore store(temp_dir.path / "store");
  prismd::ProcessLauncher launcher(temp_dir.path / "launcher");

  prismd::ProfileRecord profile;
  profile.id = "prof_ctrl_bin_01";
  profile.name = "HardeningTest";
  profile.anchor_id = "real-ubuntu24-rtx4060-de";
  profile.engine_flavor = "chromium";

  const std::vector<std::string> bad_binaries = {
      "/usr/bin/prism\n--evil",
      "/usr/bin/prism\r--evil",
      "/usr/bin/prism\r\n--evil",
      std::string("/usr/bin/prism\0--evil", 21),
      "/usr/bin/prism\t--evil",
      "/usr/bin/prism\x1b--evil",
      "/usr/bin/prism\x7f--evil",
  };

  for (const auto& bin : bad_binaries) {
    const prismd::LaunchResult res =
        launcher.LaunchProfile(profile, store, bin, 0, "cap-01");
    Require(!res.ok,
            "LaunchProfile should reject binary_path containing control chars");
    Require(res.error.find("control") != std::string::npos,
            "Error message should report forbidden control characters");
    Require(res.info.pid == -1,
            "Rejected launch should not return a valid pid");
  }

  Require(launcher.ListRunning().empty(),
          "No processes should be running after rejected control-char paths");
}

void TestProcessLauncherRejectsPathTraversalProfileIds() {
  ScopedTempDir temp_dir("traversal");
  prismd::ProfileStore store(temp_dir.path / "store");
  prismd::ProcessLauncher launcher(temp_dir.path / "launcher");

  const std::vector<std::string> bad_profile_ids = {
      "..",
      "../escape",
      "../../etc/passwd",
      "nested/../escape",
      "prof..escape",
      ".",
      "",
      "sub/dir",
      "sub\\dir",
      "prof\nid",
      "prof\rid",
      std::string("prof\0id", 7),
  };

  for (const auto& bad_id : bad_profile_ids) {
    prismd::ProfileRecord profile;
    profile.id = bad_id;
    profile.name = "TraversalTest";
    profile.anchor_id = "real-ubuntu24-rtx4060-de";
    profile.engine_flavor = "chromium";

    const prismd::LaunchResult res =
        launcher.LaunchProfile(profile, store, "/bin/true", 0, "cap-02");
    Require(!res.ok,
            "LaunchProfile should reject path-traversal or unsafe profile_id");
    Require(res.error.find("Invalid profile_id") != std::string::npos,
            "Error message should report Invalid profile_id");
    Require(res.info.pid == -1,
            "Rejected traversal launch should not return a valid pid");
  }

  Require(!std::filesystem::exists(temp_dir.path / "launcher" / "escape"),
          "Path traversal attempt must not create directories outside profiles");
  Require(launcher.ListRunning().empty(),
          "No processes should be running after rejected traversal launches");
}

void TestProcessLauncherRejectsControlCharsInMetadata() {
  ScopedTempDir temp_dir("ctrl_meta");
  prismd::ProfileStore store(temp_dir.path / "store");
  prismd::ProcessLauncher launcher(temp_dir.path / "launcher");

  prismd::ProfileRecord bad_name;
  bad_name.id = "prof_meta_01";
  bad_name.name = "Bad\nName";
  bad_name.anchor_id = "real-ubuntu24-rtx4060-de";
  bad_name.engine_flavor = "chromium";
  const auto r1 = launcher.LaunchProfile(bad_name, store, "/bin/true", 0, "cap");
  Require(!r1.ok && r1.error.find("control") != std::string::npos,
          "LaunchProfile should reject control chars in profile.name");

  prismd::ProfileRecord good_prof;
  good_prof.id = "prof_meta_02";
  good_prof.name = "GoodName";
  good_prof.anchor_id = "real-ubuntu24-rtx4060-de";
  good_prof.engine_flavor = "chromium";
  const auto r2 =
      launcher.LaunchProfile(good_prof, store, "/bin/true", 0, "cap\r\n");
  Require(!r2.ok && r2.error.find("control") != std::string::npos,
          "LaunchProfile should reject control chars in capture_id");
}

}  // namespace

int main() {
  TestIsSafeUpstreamHostValid();
  TestIsSafeUpstreamHostInvalid();
  TestStartRelayRejectsPortZeroAndInvalidHost();
  TestProcessLauncherRejectsControlCharBinaryPaths();
  TestProcessLauncherRejectsPathTraversalProfileIds();
  TestProcessLauncherRejectsControlCharsInMetadata();

  std::cout << R"({"suite":"prismd_relay_and_launcher_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
