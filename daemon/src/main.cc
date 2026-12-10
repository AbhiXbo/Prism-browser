// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// prismd — Prism Browser Native C++20 Control Plane Daemon (Zero Python Runtime)

#include "audit_ledger.h"
#include "crypto_vault.h"
#include "device_capture.h"
#include "http_server.h"
#include "platform_compat.h"
#include "prism_cabi.h"
#include "process_launcher.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "proxy_relay.h"

#include <cassert>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

prismd::HttpServer* g_server = nullptr;

void OnSignal(int) {
  if (g_server) g_server->Stop();
}

int RunSelfTest() {
  // 1. Native C++20 Engine C-ABI checks
  assert(prism_engine_module_count() == 35);
  assert(prism_canvas_verify_determinism(1337, 256, 128) == 1);
  assert(prism_webgl_validate_pair("windows", "ANGLE (NVIDIA, Direct3D11)") == 1);
  assert(prism_webgl_validate_pair("windows", "ANGLE Metal Renderer: Apple M4") == 0);

  // 2. OpenSSL AES-256-GCM Encrypt / Decrypt / Wrong-Passphrase / Tamper checks
  auto env = prismd::EncryptAes256Gcm("prism-secret-session-cookie", "master-key-v010");
  assert(env.has_value());
  auto pt = prismd::DecryptAes256Gcm(*env, "master-key-v010");
  assert(pt.has_value() && *pt == "prism-secret-session-cookie");
  assert(!prismd::DecryptAes256Gcm(*env, "wrong-key").has_value());
  auto tampered = *env;
  tampered.ciphertext_hex[0] = (tampered.ciphertext_hex[0] == 'a') ? 'b' : 'a';
  assert(!prismd::DecryptAes256Gcm(tampered, "master-key-v010").has_value());

  // 3. Crash-safe atomic ProfileStore, SHA-256 EngineRegistry & Real-Device Capture checks
  auto td = std::filesystem::temp_directory_path() / "prismd_selftest_tmp";
  std::filesystem::remove_all(td);
  {
    prismd::ProfileStore store(td);
    auto p = store.CreateProfile("Win11-Real", "windows-11-rtx4070", "chromium");
    assert(store.ListProfiles().size() == 1);
    auto fake_bin = td / "prism-chromium";
    { std::ofstream f(fake_bin); f << "#!/bin/sh\necho prism\n"; }
    assert(store.RegisterEngine("chromium", "M159", fake_bin.string(), 35));
    assert(store.VerifyEngineIntegrity("chromium", "M159"));
    { std::ofstream f(fake_bin); f << "#!/bin/sh\necho tampered\n"; }
    assert(!store.VerifyEngineIntegrity("chromium", "M159"));

    prismd::DeviceCaptureStore caps(td);
    auto ok_cap = caps.ImportCapture(
        "win11-real-01", "windows", "ANGLE (NVIDIA, Direct3D11)",
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64)", "America/New_York", "en-US",
        "{\"capture_id\":\"win11-real-01\",\"os_family\":\"windows\"}");
    assert(ok_cap.ok);
    auto bad_cap = caps.ImportCapture(
        "fake-combo-01", "windows", "ANGLE Metal Renderer: Apple M4",
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64)", "UTC", "en-US", "{}");
    assert(!bad_cap.ok);

    assert(store.DeleteProfile(p.id));
    assert(store.ListProfiles().empty());
  }
  std::filesystem::remove_all(td);
  std::cout << "{\"daemon\":\"prismd-cpp20\",\"version\":\"0.1.0-alpha.88\",\"self_test\":\"PASS\","
            << "\"cpp20_modules\":35,\"crypto\":\"AES-256-GCM\","
            << "\"proxy_relay\":\"HTTP+SOCKS5\",\"process_launcher\":\""
            << prismd::platform::PlatformName() << "\"}"
            << std::endl;
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  prismd::platform::WinsockInitGuard winsock_guard;
  std::string host = "127.0.0.1";
  uint16_t port = 17777;
  std::string data_dir = "./.prism-data";
  bool self_test = false;

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--self-test") {
      self_test = true;
    } else if (arg == "--host" && i + 1 < argc) {
      host = argv[++i];
    } else if (arg == "--port" && i + 1 < argc) {
      port = static_cast<uint16_t>(std::atoi(argv[++i]));
    } else if (arg == "--data-dir" && i + 1 < argc) {
      data_dir = argv[++i];
    }
  }

  if (self_test) {
    return RunSelfTest();
  }

  prismd::ProfileStore store(data_dir);
  prismd::ProxyRelayManager relays;
  prismd::ProcessLauncher launcher(data_dir);
  prismd::DeviceCaptureStore captures(data_dir);
  prismd::AuditLedger ledger(data_dir);
  prismd::SnapshotStore snapshots(data_dir);
  prismd::ProfileMetaStore meta_store(data_dir);

  prismd::HttpServer server(host, port, store, relays, launcher, captures, ledger, snapshots, meta_store);
  if (!server.Start()) {
    return 1;
  }
  g_server = &server;
  std::signal(SIGINT, OnSignal);
  std::signal(SIGTERM, OnSignal);

  std::cout << "PRISMD_READY http://" << host << ":" << server.bound_port() << std::endl;
  server.RunLoop();
  launcher.StopAll();
  relays.StopAll();
  return 0;
}
