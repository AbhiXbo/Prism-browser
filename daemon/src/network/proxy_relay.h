// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Loopback HTTP/SOCKS5 Authenticated Proxy Relay (Zero MV3 Extension)

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace prismd {

struct ProxyRelayConfig {
  std::string profile_id;
  std::string upstream_scheme;  // "http" or "socks5"
  std::string upstream_host;
  uint16_t upstream_port = 0;
  std::string username;
  std::string password;
};

struct ProxyRelayInfo {
  std::string profile_id;
  std::string local_host;
  uint16_t local_port = 0;
  std::string upstream_scheme;
  std::string upstream_host;
  uint16_t upstream_port = 0;
  bool authenticated = false;
};

class ProxyRelayManager {
 public:
  ProxyRelayManager() = default;
  ~ProxyRelayManager();

  ProxyRelayManager(const ProxyRelayManager&) = delete;
  ProxyRelayManager& operator=(const ProxyRelayManager&) = delete;

  static bool IsSafeUpstreamHost(const std::string& host);

  std::optional<ProxyRelayInfo> StartRelay(const ProxyRelayConfig& cfg);
  bool StopRelay(const std::string& profile_id);
  std::optional<ProxyRelayInfo> GetRelay(const std::string& profile_id) const;
  std::vector<ProxyRelayInfo> ListRelays() const;
  void StopAll();

 private:
  static constexpr std::size_t kMaxRelayRequestHeaderBytes = 8192;
  static constexpr std::size_t kMaxRelayResponseHeaderBytes = 8192;
  static constexpr std::size_t kMaxRequestLineBytes = 2048;
  static constexpr std::size_t kMaxHttpHeaderLines = 128;
  static constexpr std::size_t kMaxHttpCredentialBytes = 512;
  static constexpr std::size_t kMaxSocks5CredentialBytes = 255;
  static constexpr std::size_t kMaxProfileIdBytes = 256;
  static constexpr std::size_t kMaxUpstreamHostBytes = 253;
  static constexpr std::size_t kMaxConcurrentTunnelsPerRelay = 64;
  static constexpr int kSocketIoTimeoutSec = 15;

  struct RelayInstance {
    ProxyRelayConfig config;
    int listen_fd = -1;
    uint16_t local_port = 0;
    std::atomic<bool> running{false};
    std::shared_ptr<std::atomic<std::size_t>> active_tunnels =
        std::make_shared<std::atomic<std::size_t>>(0);
    std::thread accept_thread;

    ~RelayInstance();
  };

  static bool IsSafeCredentialValue(const std::string& value, bool allow_colon);
  static bool IsSafeRelayConfig(const ProxyRelayConfig& cfg);
  static bool IsSafeHttpHeaderBlock(std::string_view raw_headers,
                                    bool is_request);
  static void AcceptLoop(RelayInstance* inst);
  static void HandleTunnelClient(
      int client_fd,
      ProxyRelayConfig cfg,
      std::shared_ptr<std::atomic<std::size_t>> active_tunnels);
  static int ConnectTcp(const std::string& host, uint16_t port);
  static bool HandshakeUpstreamHttp(int up_fd,
                                    const ProxyRelayConfig& cfg,
                                    const std::string& target_host,
                                    uint16_t target_port);
  static bool HandshakeUpstreamSocks5(int up_fd,
                                      const ProxyRelayConfig& cfg,
                                      const std::string& target_host,
                                      uint16_t target_port);
  static void BidirectionalPump(int fd_a, int fd_b);

  mutable std::mutex mu_;
  std::map<std::string, std::unique_ptr<RelayInstance>> relays_;
};

}  // namespace prismd
