// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Loopback HTTP/1.1 Control Plane Server (Anti-DNS-Rebinding + Anti-CSRF)

#pragma once

#include "audit_ledger.h"
#include "device_capture.h"
#include "process_launcher.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "proxy_relay.h"
#include "rate_limiter.h"

#include <atomic>
#include <cstdint>
#include <string>

namespace prismd {

class HttpServer {
 public:
  HttpServer(std::string host,
             uint16_t port,
             ProfileStore& store,
             ProxyRelayManager& relays,
             ProcessLauncher& launcher,
             DeviceCaptureStore& captures,
             AuditLedger& ledger,
             SnapshotStore& snapshots,
             ProfileMetaStore& meta_store);
  ~HttpServer();

  bool Start();
  void RunLoop();
  void Stop();
  uint16_t bound_port() const { return bound_port_; }

 private:
  void HandleClient(int client_fd);

  std::string host_;
  uint16_t requested_port_;
  uint16_t bound_port_ = 0;
  ProfileStore& store_;
  ProxyRelayManager& relays_;
  ProcessLauncher& launcher_;
  DeviceCaptureStore& captures_;
  AuditLedger& ledger_;
  SnapshotStore& snapshots_;
  ProfileMetaStore& meta_store_;
  LoopbackRateLimiter rate_limiter_{500, 1000};
  int listen_fd_ = -1;
  std::atomic<bool> running_{false};
};

}  // namespace prismd
