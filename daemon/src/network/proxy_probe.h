// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Non-Blocking POSIX TCP Proxy Endpoint Probe

#pragma once

#include <cstdint>
#include <string>

namespace prismd {

struct ProxyProbeResult {
  bool reachable = false;
  double latency_ms = 0.0;
  std::string error;
};

ProxyProbeResult ProbeTcpEndpoint(const std::string& host,
                                  uint16_t port,
                                  int timeout_ms = 2000);

}  // namespace prismd
