// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism/webrtc/prism_webrtc_sdp.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <mutex>
#include <shared_mutex>
#include <system_error>
#include <utility>
#include <vector>

namespace prism::webrtc_sdp {
namespace {

constexpr std::string_view kAttrCandidatePrefix = "a=candidate:";
constexpr std::string_view kRawCandidatePrefix = "candidate:";

constexpr void SaturatingIncrement(uint32_t& counter) noexcept {
  if (counter < std::numeric_limits<uint32_t>::max()) {
    ++counter;
  }
}

constexpr uint64_t Fnv1a64(std::string_view data,
                           uint64_t basis = 14695981039346656037ULL) noexcept {
  uint64_t hash = basis;
  if (data.data() == nullptr) {
    return hash;
  }
  for (char ch : data) {
    const auto c = static_cast<unsigned char>(ch);
    hash ^= static_cast<uint64_t>(c);
    hash *= 1099511628211ULL;
  }
  return hash;
}

constexpr uint64_t SplitMix64Next(uint64_t& state) noexcept {
  uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

bool EqualsIgnoreCase(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  if (a.empty()) return true;
  if (a.data() == nullptr || b.data() == nullptr) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(a[i])) !=
        std::tolower(static_cast<unsigned char>(b[i]))) return false;
  }
  return true;
}

bool ParseIPv4(std::string_view addr, std::array<uint8_t, 4>& out) noexcept {
  if (addr.empty() || addr.data() == nullptr || addr.size() > 15u) return false;
  size_t octets = 0u;
  size_t pos = 0u;
  while (pos < addr.size()) {
    if (octets >= 4u) return false;
    size_t dot = addr.find('.', pos);
    std::string_view part = (dot == std::string_view::npos) ? addr.substr(pos) : addr.substr(pos, dot - pos);
    if (part.empty() || part.size() > 3u || (part.size() > 1u && part[0] == '0')) return false;
    for (char c : part) {
      if (c < '0' || c > '9') return false;
    }
    int value = 0;
    auto [ptr, ec] = std::from_chars(part.data(), part.data() + part.size(), value);
    if (ec != std::errc{} || ptr != part.data() + part.size() || value < 0 || value > 255) return false;
    out[octets] = static_cast<uint8_t>(value);
    ++octets;
    if (dot == std::string_view::npos) break;
    pos = dot + 1u;
    if (pos == addr.size()) return false;
  }
  return octets == 4u;
}

bool IsPrivateOrLocalIPv4(const std::array<uint8_t, 4>& octets) noexcept {
  if (octets[0] == 10) return true;
  if (octets[0] == 127) return true;
  if (octets[0] == 169 && octets[1] == 254) return true;
  if (octets[0] == 172 && octets[1] >= 16 && octets[1] <= 31) return true;
  if (octets[0] == 192 && octets[1] == 168) return true;
  return false;
}

bool ParseIPv6(std::string_view addr, std::array<uint16_t, 8>& out) noexcept {
  if (addr.empty() || addr.data() == nullptr) return false;
  if (size_t pct = addr.find('%'); pct != std::string_view::npos) addr = addr.substr(0, pct);
  if (addr.size() < 2 || addr.size() > 45 || addr.find(':') == std::string_view::npos) return false;

  std::array<uint16_t, 8> head{};
  std::array<uint16_t, 8> tail{};
  size_t head_count = 0;
  size_t tail_count = 0;
  bool seen_double = false;
  size_t pos = 0;

  if (addr.starts_with("::")) {
    seen_double = true;
    pos = 2;
  } else if (addr.front() == ':') {
    return false;
  }

  while (pos < addr.size()) {
    if (addr[pos] == ':') return false;
    size_t colon = addr.find(':', pos);
    std::string_view seg = (colon == std::string_view::npos) ? addr.substr(pos) : addr.substr(pos, colon - pos);

    if (colon == std::string_view::npos && seg.find('.') != std::string_view::npos) {
      std::array<uint8_t, 4> v4{};
      if (!ParseIPv4(seg, v4)) return false;
      if (head_count + tail_count + 2 > 8) return false;
      const uint16_t hi = static_cast<uint16_t>((static_cast<uint16_t>(v4[0]) << 8) | v4[1]);
      const uint16_t lo = static_cast<uint16_t>((static_cast<uint16_t>(v4[2]) << 8) | v4[3]);
      if (seen_double) {
        tail[tail_count++] = hi;
        tail[tail_count++] = lo;
      } else {
        head[head_count++] = hi;
        head[head_count++] = lo;
      }
      break;
    }

    if (seg.empty() || seg.size() > 4) return false;
    for (char c : seg) {
      if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    }
    unsigned int value = 0;
    auto [ptr, ec] = std::from_chars(seg.data(), seg.data() + seg.size(), value, 16);
    if (ec != std::errc{} || ptr != seg.data() + seg.size() || value > 0xFFFFU) return false;
    if (head_count + tail_count >= 8) return false;
    if (seen_double) {
      tail[tail_count++] = static_cast<uint16_t>(value);
    } else {
      head[head_count++] = static_cast<uint16_t>(value);
    }

    if (colon == std::string_view::npos) break;
    if (colon + 1 < addr.size() && addr[colon + 1] == ':') {
      if (seen_double) return false;
      seen_double = true;
      pos = colon + 2;
      if (pos == addr.size()) break;
    } else {
      pos = colon + 1;
      if (pos == addr.size()) return false;
    }
  }

  if (head_count > 8u || tail_count > 8u) return false;
  const size_t total = head_count + tail_count;
  if (seen_double ? (total >= 8u) : (total != 8u)) return false;

  out.fill(0);
  for (size_t i = 0; i < head_count; ++i) out[i] = head[i];
  for (size_t i = 0; i < tail_count; ++i) out[8u - tail_count + i] = tail[i];
  return true;
}

bool IsPlaceholderAddress(std::string_view addr) noexcept {
  return addr == "0.0.0.0" || addr == "127.0.0.1" || addr == "::" || addr == "::1";
}

std::vector<std::string_view> SplitSpaces(std::string_view text) {
  std::vector<std::string_view> tokens;
  size_t pos = 0;
  while (pos < text.size()) {
    while (pos < text.size() && text[pos] == ' ') ++pos;
    if (pos >= text.size()) break;
    size_t end = text.find(' ', pos);
    if (end == std::string_view::npos) {
      tokens.push_back(text.substr(pos));
      break;
    }
    tokens.push_back(text.substr(pos, end - pos));
    pos = end + 1;
  }
  return tokens;
}

std::string JoinSpaces(const std::vector<std::string>& tokens) {
  std::string out;
  for (size_t i = 0; i < tokens.size(); ++i) {
    if (i > 0) out.push_back(' ');
    out.append(tokens[i]);
  }
  return out;
}

std::string RewriteOriginOrConnectionLine(std::string_view line,
                                          const WebRtcSdpConfig& config,
                                          RewriteStats* stats) {
  if (line.empty() || line.data() == nullptr) return {};
  const bool is_conn = line.starts_with("c=");
  const bool is_orig = line.starts_with("o=");
  if (!is_conn && !is_orig) return std::string(line);

  std::vector<std::string_view> tokens = SplitSpaces(line.substr(2));
  size_t addrtype_idx = is_conn ? 1 : 4;
  size_t addr_idx = is_conn ? 2 : 5;
  if (is_conn && (tokens.size() < 3 || tokens[0] != "IN")) return std::string(line);
  if (is_orig && (tokens.size() < 6 || tokens[3] != "IN")) return std::string(line);

  std::string_view raw_addr = tokens[addr_idx];
  std::string_view suffix;
  if (is_conn) {
    if (size_t slash = raw_addr.find('/'); slash != std::string_view::npos) {
      suffix = raw_addr.substr(slash);
      raw_addr = raw_addr.substr(0, slash);
    }
  }
  if (IsPlaceholderAddress(raw_addr)) return std::string(line);

  std::string replacement;
  if (tokens[addrtype_idx] == "IP4" && IsValidIPv4(raw_addr)) {
    replacement = (!config.proxy_exit_ipv4.empty() && IsValidIPv4(config.proxy_exit_ipv4))
                      ? config.proxy_exit_ipv4
                      : ((!config.synthetic_rfc1918_ipv4.empty() && IsValidIPv4(config.synthetic_rfc1918_ipv4))
                             ? config.synthetic_rfc1918_ipv4 : "0.0.0.0");
  } else if (tokens[addrtype_idx] == "IP6" && IsValidIPv6(raw_addr)) {
    replacement = (!config.proxy_exit_ipv6.empty() && IsValidIPv6(config.proxy_exit_ipv6))
                      ? config.proxy_exit_ipv6
                      : ((!config.synthetic_ula_ipv6.empty() && IsValidIPv6(config.synthetic_ula_ipv6))
                             ? config.synthetic_ula_ipv6 : "::");
  } else {
    return std::string(line);
  }
  if (replacement == raw_addr) return std::string(line);

  std::vector<std::string> rebuilt;
  rebuilt.reserve(tokens.size());
  for (size_t i = 0; i < tokens.size(); ++i) {
    rebuilt.push_back(i == addr_idx ? (replacement + std::string(suffix)) : std::string(tokens[i]));
  }
  if (stats) SaturatingIncrement(stats->sdp_header_lines_rewritten);
  return std::string(line.substr(0, 2)) + JoinSpaces(rebuilt);
}

struct GlobalConfigState {
  std::shared_mutex mutex;
  WebRtcSdpConfig config;
};

GlobalConfigState& GetGlobalConfigState() {
  static GlobalConfigState state;
  return state;
}

}  // namespace

bool IsValidIPv4(std::string_view addr) noexcept {
  std::array<uint8_t, 4> octets{};
  return ParseIPv4(addr, octets);
}

bool IsValidIPv6(std::string_view addr) noexcept {
  std::array<uint16_t, 8> hextets{};
  return ParseIPv6(addr, hextets);
}

bool IsMdnsLocal(std::string_view addr) noexcept {
  constexpr std::string_view kLocalSuffix = ".local";
  return addr.data() != nullptr && addr.size() > kLocalSuffix.size() &&
         EqualsIgnoreCase(addr.substr(addr.size() - kLocalSuffix.size()), kLocalSuffix);
}

bool IsIceCandidatePrivateLanIp(const std::string& ip) noexcept {
  std::string_view addr(ip);
  if (addr.size() >= 2 && addr.front() == '[' && addr.back() == ']') {
    addr = addr.substr(1, addr.size() - 2);
  }
  if (addr.empty()) return false;

  if (IsMdnsLocal(addr)) return true;

  std::array<uint8_t, 4> v4{};
  if (ParseIPv4(addr, v4)) {
    return IsPrivateOrLocalIPv4(v4);
  }

  std::array<uint16_t, 8> v6{};
  if (ParseIPv6(addr, v6)) {
    if (v6[0] == 0 && v6[1] == 0 && v6[2] == 0 && v6[3] == 0 &&
        v6[4] == 0 && v6[5] == 0 && v6[6] == 0 && v6[7] == 1) {
      return true;
    }
    if ((v6[0] & 0xFFC0U) == 0xFE80U) return true;
    if ((v6[0] & 0xFE00U) == 0xFC00U) return true;
    if (v6[0] == 0 && v6[1] == 0 && v6[2] == 0 && v6[3] == 0 &&
        v6[4] == 0 && v6[5] == 0xFFFFU) {
      const std::array<uint8_t, 4> mapped{
          static_cast<uint8_t>((v6[6] >> 8) & 0xFFU),
          static_cast<uint8_t>(v6[6] & 0xFFU),
          static_cast<uint8_t>((v6[7] >> 8) & 0xFFU),
          static_cast<uint8_t>(v6[7] & 0xFFU),
      };
      return IsPrivateOrLocalIPv4(mapped);
    }
  }

  return false;
}

bool ShouldStripMdnsLocalHost(bool proxy_enforced) noexcept {
  return proxy_enforced;
}

int64_t CoarsenEncodedFrameTimestampUs(int64_t raw_us) noexcept {
  if (raw_us <= 0) return 0;
  return (raw_us / 100) * 100;
}

double CoarsenIcePairJitterMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) return 0.0;
  const double clamped = std::min(raw_ms, 10000.0);
  const double quantized = std::floor(clamped / 2.0) * 2.0;
  return quantized == 0.0 ? 0.0 : quantized;
}

AddressKind ClassifyAddress(std::string_view addr) noexcept {
  if (IsValidIPv4(addr)) return AddressKind::kIPv4;
  if (IsValidIPv6(addr)) return AddressKind::kIPv6;
  if (IsMdnsLocal(addr)) return AddressKind::kMdnsLocal;
  return AddressKind::kUnknown;
}

std::string SynthesizeMdnsHostname(uint64_t session_seed, std::string_view key) {
  uint64_t state = session_seed ^ Fnv1a64(key);
  uint64_t hi = (SplitMix64Next(state) & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
  uint64_t lo = (SplitMix64Next(state) & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;
  std::array<char, 48> buf{};
  int n = std::snprintf(buf.data(), buf.size(), "%08x-%04x-%04x-%04x-%012llx.local",
                        static_cast<unsigned int>((hi >> 32) & 0xFFFFFFFFU),
                        static_cast<unsigned int>((hi >> 16) & 0xFFFFU),
                        static_cast<unsigned int>(hi & 0xFFFFU),
                        static_cast<unsigned int>((lo >> 48) & 0xFFFFU),
                        static_cast<unsigned long long>(lo & 0x0000FFFFFFFFFFFFULL));
  return (n > 0 && static_cast<size_t>(n) < buf.size())
             ? std::string(buf.data(), static_cast<size_t>(n))
             : "00000000-0000-4000-8000-000000000000.local";
}

std::optional<std::string> RewriteCandidateLine(std::string_view line,
                                                const WebRtcSdpConfig& config,
                                                RewriteStats* stats) {
  if (line.empty() || line.data() == nullptr) return std::string{};
  if (!config.enabled) return std::string(line);
  std::string_view prefix, body;
  if (line.starts_with(kAttrCandidatePrefix)) {
    prefix = kAttrCandidatePrefix;
    body = line.substr(kAttrCandidatePrefix.size());
  } else if (line.starts_with(kRawCandidatePrefix)) {
    prefix = kRawCandidatePrefix;
    body = line.substr(kRawCandidatePrefix.size());
  } else {
    return std::string(line);
  }

  auto tokens = SplitSpaces(body);
  if (tokens.size() < 8 || tokens[6] != "typ") return std::string(line);
  if (stats) SaturatingIncrement(stats->candidates_seen);

  const std::string_view orig_addr = tokens[4];
  const std::string_view cand_type = tokens[7];
  const AddressKind addr_kind = ClassifyAddress(orig_addr);
  std::string new_addr(orig_addr);
  bool modified = false;

  if (cand_type == "host") {
    switch (config.host_mode) {
      case HostRewriteMode::kDropHost:
        if (stats) SaturatingIncrement(stats->candidates_dropped);
        return std::nullopt;
      case HostRewriteMode::kMdnsLocal:
        if (addr_kind == AddressKind::kIPv4 || addr_kind == AddressKind::kIPv6) {
          new_addr = !config.synthetic_mdns_hostname.empty()
                         ? config.synthetic_mdns_hostname
                         : SynthesizeMdnsHostname(config.session_seed, orig_addr);
          modified = (new_addr != orig_addr);
        }
        break;
      case HostRewriteMode::kSyntheticRfc1918:
        if (addr_kind == AddressKind::kIPv4 && IsValidIPv4(config.synthetic_rfc1918_ipv4)) {
          new_addr = config.synthetic_rfc1918_ipv4;
          modified = (new_addr != orig_addr);
        } else if (addr_kind == AddressKind::kIPv6) {
          if (IsValidIPv6(config.synthetic_ula_ipv6)) {
            new_addr = config.synthetic_ula_ipv6;
            modified = (new_addr != orig_addr);
          } else {
            if (stats) SaturatingIncrement(stats->candidates_dropped);
            return std::nullopt;
          }
        }
        break;
      case HostRewriteMode::kProxyExit:
        if (addr_kind == AddressKind::kIPv4 && IsValidIPv4(config.proxy_exit_ipv4)) {
          new_addr = config.proxy_exit_ipv4;
          modified = (new_addr != orig_addr);
        } else if (addr_kind == AddressKind::kIPv6 && IsValidIPv6(config.proxy_exit_ipv6)) {
          new_addr = config.proxy_exit_ipv6;
          modified = (new_addr != orig_addr);
        } else {
          if (stats) SaturatingIncrement(stats->candidates_dropped);
          return std::nullopt;
        }
        break;
    }
  } else if (cand_type == "srflx" || (config.rewrite_prflx && cand_type == "prflx")) {
    if (addr_kind == AddressKind::kIPv4) {
      if (IsValidIPv4(config.proxy_exit_ipv4)) {
        new_addr = config.proxy_exit_ipv4;
        modified = (new_addr != orig_addr);
      } else if (config.drop_unmatched_ipv4_srflx) {
        if (stats) SaturatingIncrement(stats->candidates_dropped);
        return std::nullopt;
      }
    } else if (addr_kind == AddressKind::kIPv6) {
      if (IsValidIPv6(config.proxy_exit_ipv6)) {
        new_addr = config.proxy_exit_ipv6;
        modified = (new_addr != orig_addr);
      } else if (config.drop_unmatched_ipv6_srflx) {
        if (stats) SaturatingIncrement(stats->candidates_dropped);
        return std::nullopt;
      }
    }
  }

  std::vector<std::string> out_tokens;
  out_tokens.reserve(tokens.size());
  for (size_t i = 0; i < 8; ++i) out_tokens.push_back(i == 4 ? new_addr : std::string(tokens[i]));

  for (size_t i = 8; i < tokens.size();) {
    const std::string_view key = tokens[i];
    const bool has_val = (tokens.size() - i > 1u);
    if (config.strip_network_id && key == "network-id") {
      if (stats) SaturatingIncrement(stats->network_id_stripped);
      modified = true;
      i += has_val ? 2 : 1;
      continue;
    }
    if (config.strip_network_cost && key == "network-cost") {
      if (stats) SaturatingIncrement(stats->network_cost_stripped);
      modified = true;
      i += has_val ? 2 : 1;
      continue;
    }
    if (config.sanitize_raddr && key == "raddr" && has_val) {
      const AddressKind rk = ClassifyAddress(tokens[i + 1]);
      std::string nr(tokens[i + 1]);
      if (rk == AddressKind::kIPv4 && nr != "0.0.0.0") nr = "0.0.0.0";
      else if (rk == AddressKind::kIPv6 && nr != "::") nr = "::";
      if (nr != tokens[i + 1]) {
        modified = true;
        if (stats) SaturatingIncrement(stats->raddr_sanitized);
      }
      out_tokens.emplace_back(key);
      out_tokens.push_back(std::move(nr));
      i += 2;
      continue;
    }
    if (config.sanitize_raddr && key == "rport" && has_val) {
      out_tokens.emplace_back(key);
      if (tokens[i + 1] != "0") {
        out_tokens.emplace_back("0");
        modified = true;
      } else {
        out_tokens.emplace_back(tokens[i + 1]);
      }
      i += 2;
      continue;
    }
    out_tokens.emplace_back(key);
    if (has_val) {
      out_tokens.emplace_back(tokens[i + 1]);
      i += 2;
    } else {
      i += 1;
    }
  }
  if (modified && stats) SaturatingIncrement(stats->candidates_rewritten);
  return std::string(prefix) + JoinSpaces(out_tokens);
}

std::string RewriteSdp(std::string_view sdp, const WebRtcSdpConfig& config, RewriteStats* stats) {
  if (sdp.empty() || sdp.data() == nullptr) return std::string{};
  if (!config.enabled) return std::string(sdp);
  if (sdp.find('\n') == std::string_view::npos && sdp.find('\r') == std::string_view::npos &&
      (sdp.starts_with(kAttrCandidatePrefix) || sdp.starts_with(kRawCandidatePrefix))) {
    return RewriteCandidateLine(sdp, config, stats).value_or(std::string{});
  }
  std::string output;
  output.reserve(sdp.size());
  size_t pos = 0;
  while (pos < sdp.size()) {
    size_t lf = sdp.find('\n', pos);
    bool has_lf = (lf != std::string_view::npos);
    size_t line_end = has_lf ? lf : sdp.size();
    bool has_cr = (line_end > pos && sdp[line_end - 1] == '\r');
    std::string_view line = sdp.substr(pos, (has_cr ? line_end - 1 : line_end) - pos);

    std::optional<std::string> processed;
    if (line.starts_with(kAttrCandidatePrefix) || line.starts_with(kRawCandidatePrefix)) {
      processed = RewriteCandidateLine(line, config, stats);
    } else if (config.rewrite_sdp_connection_lines && (line.starts_with("c=") || line.starts_with("o="))) {
      processed = RewriteOriginOrConnectionLine(line, config, stats);
    } else {
      processed = std::string(line);
    }
    if (processed.has_value()) {
      output.append(*processed);
      if (has_cr) output.push_back('\r');
      if (has_lf) output.push_back('\n');
    }
    if (!has_lf) break;
    pos = lf + 1;
  }
  return output;
}

void ConfigStore::SetConfig(WebRtcSdpConfig config) {
  auto& state = GetGlobalConfigState();
  std::unique_lock lock(state.mutex);
  state.config = std::move(config);
}

WebRtcSdpConfig ConfigStore::GetConfig() {
  auto& state = GetGlobalConfigState();
  std::shared_lock lock(state.mutex);
  return state.config;
}

void ConfigStore::Reset() { SetConfig(WebRtcSdpConfig{}); }

}  // namespace prism::webrtc_sdp
