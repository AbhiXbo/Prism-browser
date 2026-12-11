// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WEBRTC_PRISM_WEBRTC_SDP_H_
#define PRISM_WEBRTC_PRISM_WEBRTC_SDP_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace prism::webrtc_sdp {

enum class HostRewriteMode : uint8_t {
  kMdnsLocal = 0,
  kSyntheticRfc1918 = 1,
  kProxyExit = 2,
  kDropHost = 3,
};

struct WebRtcSdpConfig {
  bool enabled = true;
  std::string proxy_exit_ipv4;
  std::string proxy_exit_ipv6;
  HostRewriteMode host_mode = HostRewriteMode::kMdnsLocal;
  std::string synthetic_rfc1918_ipv4 = "192.168.1.100";
  std::string synthetic_ula_ipv6;
  std::string synthetic_mdns_hostname;
  uint64_t session_seed = 0x505249534D343030ULL;
  bool rewrite_prflx = true;
  bool drop_unmatched_ipv6_srflx = true;
  bool drop_unmatched_ipv4_srflx = false;
  bool sanitize_raddr = true;
  bool strip_network_id = true;
  bool strip_network_cost = true;
  bool rewrite_sdp_connection_lines = true;
};

struct RewriteStats {
  uint32_t candidates_seen = 0;
  uint32_t candidates_rewritten = 0;
  uint32_t candidates_dropped = 0;
  uint32_t network_id_stripped = 0;
  uint32_t network_cost_stripped = 0;
  uint32_t raddr_sanitized = 0;
  uint32_t sdp_header_lines_rewritten = 0;
};

enum class AddressKind : uint8_t {
  kUnknown = 0,
  kIPv4 = 1,
  kIPv6 = 2,
  kMdnsLocal = 3,
};

[[nodiscard]] bool IsValidIPv4(std::string_view addr) noexcept;
[[nodiscard]] bool IsValidIPv6(std::string_view addr) noexcept;
[[nodiscard]] bool IsMdnsLocal(std::string_view addr) noexcept;
[[nodiscard]] bool IsIceCandidatePrivateLanIp(const std::string& ip) noexcept;
[[nodiscard]] bool ShouldStripMdnsLocalHost(bool proxy_enforced) noexcept;
[[nodiscard]] int64_t CoarsenEncodedFrameTimestampUs(int64_t raw_us) noexcept;
// Coarsens WebRTC RTCIceCandidatePairStats jitter timing to 2.0 ms buckets
// (clamped to [0.0, 10000.0]) to prevent leaking network/NIC hardware traits.
[[nodiscard]] double CoarsenIcePairJitterMs(double raw_ms) noexcept;
[[nodiscard]] AddressKind ClassifyAddress(std::string_view addr) noexcept;
[[nodiscard]] std::string SynthesizeMdnsHostname(uint64_t session_seed, std::string_view key);
[[nodiscard]] std::optional<std::string> RewriteCandidateLine(
    std::string_view line, const WebRtcSdpConfig& config, RewriteStats* stats = nullptr);
[[nodiscard]] std::string RewriteSdp(
    std::string_view sdp, const WebRtcSdpConfig& config, RewriteStats* stats = nullptr);

class ConfigStore {
 public:
  static void SetConfig(WebRtcSdpConfig config);
  [[nodiscard]] static WebRtcSdpConfig GetConfig();
  static void Reset();
};

}  // namespace prism::webrtc_sdp

namespace prism::webrtc {
using prism::webrtc_sdp::CoarsenIcePairJitterMs;
}  // namespace prism::webrtc

#endif  // PRISM_WEBRTC_PRISM_WEBRTC_SDP_H_
