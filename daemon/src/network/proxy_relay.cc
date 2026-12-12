// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "proxy_relay.h"

#include "platform_compat.h"

#if !defined(_WIN32)
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

#if defined(_WIN32)
using PrismPollFd = WSAPOLLFD;
inline int PrismPoll(PrismPollFd* fds, unsigned long nfds, int timeout_ms) {
  return ::WSAPoll(fds, nfds, timeout_ms);
}
inline constexpr int kPrismShutWr = SD_SEND;
#else
using PrismPollFd = pollfd;
inline int PrismPoll(PrismPollFd* fds, nfds_t nfds, int timeout_ms) {
  return ::poll(fds, nfds, timeout_ms);
}
inline constexpr int kPrismShutWr = SHUT_WR;
#endif

class ScopedFd {
 public:
  ScopedFd() = default;
  explicit ScopedFd(int fd) : fd_(fd) {}
  ~ScopedFd() { Reset(); }

  ScopedFd(const ScopedFd&) = delete;
  ScopedFd& operator=(const ScopedFd&) = delete;

  ScopedFd(ScopedFd&& other) noexcept : fd_(other.fd_) { other.fd_ = -1; }
  ScopedFd& operator=(ScopedFd&& other) noexcept {
    if (this != &other) {
      Reset();
      fd_ = other.fd_;
      other.fd_ = -1;
    }
    return *this;
  }

  int get() const { return fd_; }
  bool valid() const { return fd_ >= 0; }

  int Release() noexcept {
    int out = fd_;
    fd_ = -1;
    return out;
  }

  void Reset(int new_fd = -1) noexcept {
    if (fd_ >= 0) {
      prismd::platform::CloseSocket(fd_);
    }
    fd_ = new_fd;
  }

 private:
  int fd_ = -1;
};

void SecureZeroBytes(void* data, std::size_t len) noexcept {
  if (data == nullptr || len == 0) {
    return;
  }
  volatile unsigned char* p = static_cast<volatile unsigned char*>(data);
  while (len-- > 0) {
    *p++ = 0;
  }
}

void SecureZeroString(std::string& s) noexcept {
  if (!s.empty()) {
    SecureZeroBytes(s.data(), s.size());
    s.clear();
  }
}

struct ScopedStringWiper {
  std::string& s;
  ~ScopedStringWiper() { SecureZeroString(s); }
};

struct ScopedByteVectorWiper {
  std::vector<uint8_t>& buf;
  ~ScopedByteVectorWiper() {
    if (!buf.empty()) {
      SecureZeroBytes(buf.data(), buf.size());
      buf.clear();
    }
  }
};

struct ScopedCredentialWiper {
  ProxyRelayConfig& cfg;
  ~ScopedCredentialWiper() {
    SecureZeroString(cfg.username);
    SecureZeroString(cfg.password);
  }
};

struct ScopedTunnelSlot {
  std::shared_ptr<std::atomic<std::size_t>> counter;
  ~ScopedTunnelSlot() {
    if (counter) {
      counter->fetch_sub(1, std::memory_order_relaxed);
    }
  }
};

bool HasControlChars(std::string_view s) {
  for (char c : s) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '\0' || c == '\r' || c == '\n' || uc < 0x20 || uc == 0x7F) {
      return true;
    }
  }
  return false;
}

bool IsWhitespaceOnly(std::string_view s) {
  for (char c : s) {
    if (!std::isspace(static_cast<unsigned char>(c))) {
      return false;
    }
  }
  return true;
}

bool IsHttpTokenChar(unsigned char c) {
  if (c <= 0x20 || c >= 0x7F) {
    return false;
  }
  switch (c) {
    case '(':
    case ')':
    case '<':
    case '>':
    case '@':
    case ',':
    case ';':
    case ':':
    case '\\':
    case '"':
    case '/':
    case '[':
    case ']':
    case '?':
    case '=':
    case '{':
    case '}':
      return false;
    default:
      return true;
  }
}

bool AsciiEqualsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    const unsigned char ca = static_cast<unsigned char>(a[i]);
    const unsigned char cb = static_cast<unsigned char>(b[i]);
    if (std::tolower(ca) != std::tolower(cb)) {
      return false;
    }
  }
  return true;
}

std::string_view TrimOws(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
    s.remove_prefix(1);
  }
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
    s.remove_suffix(1);
  }
  return s;
}

void SetSocketCloexec(int fd) noexcept {
  if (fd < 0) {
    return;
  }
  prismd::platform::DisableSigPipe(fd);
#if !defined(_WIN32)
  const int flags = ::fcntl(fd, F_GETFD, 0);
  if (flags >= 0) {
    (void)::fcntl(fd, F_SETFD, flags | FD_CLOEXEC);
  }
#endif
}

void SetSocketTimeouts(int fd, int timeout_sec) noexcept {
  if (fd < 0 || timeout_sec <= 0) {
    return;
  }
#if defined(_WIN32)
  DWORD ms = static_cast<DWORD>(timeout_sec) * 1000U;
  (void)::setsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, SO_RCVTIMEO,
                     reinterpret_cast<const char*>(&ms), sizeof(ms));
  (void)::setsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, SO_SNDTIMEO,
                     reinterpret_cast<const char*>(&ms), sizeof(ms));
#else
  timeval tv{};
  tv.tv_sec = timeout_sec;
  tv.tv_usec = 0;
  (void)::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  (void)::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

std::string Base64Encode(const std::string& in) {
  static constexpr char kTable[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve(((in.size() + 2) / 3) * 4);
  int val = 0;
  int valb = -6;
  for (char raw_c : in) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    val = (val << 8) + c;
    valb += 8;
    while (valb >= 0) {
      out.push_back(kTable[(val >> valb) & 0x3F]);
      valb -= 6;
    }
  }
  if (valb > -6) out.push_back(kTable[((val << 8) >> (valb + 8)) & 0x3F]);
  while (out.size() % 4) out.push_back('=');
  return out;
}

bool WaitSocketReady(int fd,
                     short events,
                     std::chrono::steady_clock::time_point deadline) {
  while (true) {
    const auto now = std::chrono::steady_clock::now();
    if (now >= deadline) {
      return false;
    }
    const auto rem_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            deadline - now)
                            .count();
    const int poll_timeout_ms =
        (rem_ms > 0) ? static_cast<int>(std::min<long long>(rem_ms, 60000)) : 1;
#if defined(_WIN32)
    WSAPOLLFD pfd{};
    pfd.fd = static_cast<SOCKET>(fd);
    pfd.events = events;
    const int prc = ::WSAPoll(&pfd, 1, poll_timeout_ms);
#else
    pollfd pfd{};
    pfd.fd = fd;
    pfd.events = events;
    const int prc = ::poll(&pfd, 1, poll_timeout_ms);
#endif
    if (prc < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    if (prc == 0 || (pfd.revents & POLLNVAL) != 0) {
      return false;
    }
    if ((events & POLLOUT) != 0 && (pfd.revents & (POLLERR | POLLHUP)) != 0) {
      return false;
    }
    return true;
  }
}

bool SendAll(int fd, const void* data, std::size_t len, int timeout_sec = 15) {
  if (fd < 0 || (len > 0 && data == nullptr) || timeout_sec <= 0) {
    return false;
  }
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(timeout_sec);
  const char* p = static_cast<const char*>(data);
  while (len > 0) {
    #if defined(_WIN32)
    const int chunk = static_cast<int>(std::min<std::size_t>(len, 1U << 20));
    const int w = ::send(static_cast<SOCKET>(fd), p, chunk, 0);
#else
    const ssize_t w = ::send(fd, p, len, prismd::platform::kSendNoSignal);
#endif
    if (w < 0) {
      if (errno == EINTR) {
        if (std::chrono::steady_clock::now() >= deadline) return false;
        continue;
      }
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        if (!WaitSocketReady(fd, POLLOUT, deadline)) return false;
        continue;
      }
      return false;
    }
    if (w == 0) return false;
    p += w;
    len -= static_cast<std::size_t>(w);
  }
  return true;
}

bool RecvExactUntil(int fd,
                    void* data,
                    std::size_t len,
                    std::chrono::steady_clock::time_point deadline) {
  if (fd < 0 || (len > 0 && data == nullptr)) {
    return false;
  }
  char* p = static_cast<char*>(data);
  while (len > 0) {
    #if defined(_WIN32)
    const int chunk = static_cast<int>(std::min<std::size_t>(len, 1U << 20));
    const int r = ::recv(static_cast<SOCKET>(fd), p, chunk, 0);
#else
    const ssize_t r = ::recv(fd, p, len, 0);
#endif
    if (r < 0) {
      if (errno == EINTR) {
        if (std::chrono::steady_clock::now() >= deadline) return false;
        continue;
      }
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        if (!WaitSocketReady(fd, POLLIN, deadline)) return false;
        continue;
      }
      return false;
    }
    if (r == 0) return false;
    p += r;
    len -= static_cast<std::size_t>(r);
  }
  return true;
}

bool RecvExact(int fd, void* data, std::size_t len, int timeout_sec = 15) {
  if (timeout_sec <= 0) {
    return false;
  }
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(timeout_sec);
  return RecvExactUntil(fd, data, len, deadline);
}

// Reads HTTP headers up to and including "\r\n\r\n" without over-reading
// tunneled payload bytes, while strictly enforcing max_bytes, total deadline,
// and rejecting NUL bytes.
bool ReadHttpHeadersBounded(int fd,
                            std::size_t max_bytes,
                            int timeout_sec,
                            std::string& out,
                            bool& too_large) {
  out.clear();
  too_large = false;
  if (fd < 0 || max_bytes < 4 || timeout_sec <= 0) {
    return false;
  }
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(timeout_sec);
  std::array<char, 2048> buf{};
  struct ScopedBufWiper {
    std::array<char, 2048>& b;
    ~ScopedBufWiper() { SecureZeroBytes(b.data(), b.size()); }
  } buf_wiper{buf};

  while (true) {
    if (out.size() >= 4 &&
        out.compare(out.size() - 4, 4, "\r\n\r\n") == 0) {
      return true;
    }
    if (out.size() >= max_bytes) {
      too_large = true;
      return false;
    }

    const auto now = std::chrono::steady_clock::now();
    if (now >= deadline) {
      return false;
    }
    const auto rem_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            deadline - now)
                            .count();
    const int poll_timeout_ms =
        (rem_ms > 0) ? static_cast<int>(std::min<long long>(rem_ms, 60000)) : 1;

#if defined(_WIN32)
    WSAPOLLFD pfd{};
    pfd.fd = static_cast<SOCKET>(fd);
    pfd.events = POLLIN;
    int prc = ::WSAPoll(&pfd, 1, poll_timeout_ms);
#else
    pollfd pfd{};
    pfd.fd = fd;
    pfd.events = POLLIN;
    int prc = ::poll(&pfd, 1, poll_timeout_ms);
#endif
    if (prc < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    if (prc == 0 || (pfd.revents & POLLNVAL) != 0) {
      return false;
    }

    const std::size_t remaining = max_bytes - out.size();
    const std::size_t to_peek = std::min(buf.size(), remaining);
    #if defined(_WIN32)
    const int peeked = ::recv(static_cast<SOCKET>(fd), buf.data(), static_cast<int>(to_peek), MSG_PEEK);
#else
    const ssize_t peeked = ::recv(fd, buf.data(), to_peek, MSG_PEEK);
#endif
    if (peeked < 0) {
      if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) continue;
      return false;
    }
    if (peeked == 0) {
      return false;
    }

    const std::size_t peek_len = static_cast<std::size_t>(peeked);
    std::string_view chunk(buf.data(), peek_len);

    // Determine whether "\r\n\r\n" completes within this peeked chunk (including
    // across the boundary of the last 3 bytes already in `out`).
    std::size_t consume_len = peek_len;
    const std::size_t tail_len = std::min<std::size_t>(out.size(), 3);
    std::string boundary;
    ScopedStringWiper boundary_wiper{boundary};
    boundary.reserve(tail_len + peek_len);
    boundary.append(out.data() + (out.size() - tail_len), tail_len);
    boundary.append(chunk);
    const auto term_pos = boundary.find("\r\n\r\n");
    if (term_pos != std::string::npos) {
      const std::size_t total_end = term_pos + 4;
      consume_len = (total_end > tail_len) ? (total_end - tail_len) : 0;
    }

    if (consume_len == 0) {
      return true;
    }
    if (consume_len > remaining) {
      too_large = true;
      return false;
    }
    if (std::memchr(buf.data(), '\0', consume_len) != nullptr) {
      return false;
    }
    if (!RecvExactUntil(fd, buf.data(), consume_len, deadline)) {
      return false;
    }
    out.append(buf.data(), consume_len);
    if (term_pos != std::string::npos) {
      return true;
    }
  }
}

bool IsHttp200StatusLine(std::string_view resp,
                         std::size_t max_status_line_bytes = 2048) {
  if (resp.empty() || resp.find('\0') != std::string_view::npos) {
    return false;
  }
  const auto line_end = resp.find("\r\n");
  if (line_end == std::string_view::npos || line_end == 0 ||
      line_end > max_status_line_bytes) {
    return false;
  }
  const std::string_view status_line = resp.substr(0, line_end);
  if (HasControlChars(status_line)) {
    return false;
  }
  // Minimum valid status line: "HTTP/1.x 200" (12 bytes).
  if (status_line.size() < 12) {
    return false;
  }
  const bool valid_proto =
      status_line.rfind("HTTP/1.1 ", 0) == 0 ||
      status_line.rfind("HTTP/1.0 ", 0) == 0;
  if (!valid_proto) {
    return false;
  }
  const std::string_view after_proto = status_line.substr(9);
  if (after_proto.size() < 3 || after_proto.substr(0, 3) != "200") {
    return false;
  }
  if (after_proto.size() > 3 && after_proto[3] != ' ') {
    return false;
  }
  return true;
}

bool ParseHostPort(const std::string& authority, std::string& host, uint16_t& port) {
  static constexpr std::size_t kMaxAuthorityBytes = 253 + 8;  // "[<host>]:65535"
  if (authority.empty() || authority.size() > kMaxAuthorityBytes ||
      HasControlChars(authority)) {
    return false;
  }
  if (std::isspace(static_cast<unsigned char>(authority.front())) ||
      std::isspace(static_cast<unsigned char>(authority.back()))) {
    return false;
  }

  std::string parsed_host;
  std::string_view port_str;
  if (authority.front() == '[') {
    const auto close_bracket = authority.find(']');
    // Shortest valid IPv6 literal is "::", so ']' must be at index >= 3 and
    // must be followed by ':' and at least one port digit.
    if (close_bracket == std::string::npos || close_bracket < 3 ||
        close_bracket + 2 >= authority.size() ||
        authority[close_bracket + 1] != ':') {
      return false;
    }
    parsed_host = authority.substr(1, close_bracket - 1);
    if (parsed_host.find('[') != std::string::npos ||
        parsed_host.find(']') != std::string::npos ||
        parsed_host.find(':') == std::string::npos) {
      return false;
    }
    port_str = std::string_view(authority).substr(close_bracket + 2);
  } else {
    if (authority.find('[') != std::string::npos ||
        authority.find(']') != std::string::npos) {
      return false;
    }
    const auto colon = authority.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= authority.size()) {
      return false;
    }
    // Reject unbracketed IPv6 literals and extra ':' trailing garbage.
    if (authority.find(':', colon + 1) != std::string::npos) {
      return false;
    }
    parsed_host = authority.substr(0, colon);
    port_str = std::string_view(authority).substr(colon + 1);
  }

  if (!ProxyRelayManager::IsSafeUpstreamHost(parsed_host)) {
    return false;
  }

  if (port_str.empty() || port_str.size() > 5 || port_str.front() == '0') {
    return false;
  }
  uint32_t port_num = 0;
  for (char c : port_str) {
    if (c < '0' || c > '9') {
      return false;
    }
    port_num = port_num * 10U + static_cast<uint32_t>(c - '0');
  }
  if (port_num == 0 || port_num > 65535U) {
    return false;
  }

  host = std::move(parsed_host);
  port = static_cast<uint16_t>(port_num);
  return true;
}

bool ParseConnectRequestLine(std::string_view req_line,
                             std::string& method,
                             std::string& target,
                             std::string& version) {
  if (req_line.empty() || HasControlChars(req_line)) {
    return false;
  }
  const auto sp1 = req_line.find(' ');
  if (sp1 == std::string_view::npos || sp1 == 0) {
    return false;
  }
  const auto sp2 = req_line.find(' ', sp1 + 1);
  if (sp2 == std::string_view::npos || sp2 == sp1 + 1 || sp2 + 1 >= req_line.size()) {
    return false;
  }
  if (req_line.find(' ', sp2 + 1) != std::string_view::npos) {
    return false;
  }
  method.assign(req_line.substr(0, sp1));
  target.assign(req_line.substr(sp1 + 1, sp2 - (sp1 + 1)));
  version.assign(req_line.substr(sp2 + 1));
  return true;
}

}  // namespace

ProxyRelayManager::RelayInstance::~RelayInstance() {
  running.store(false, std::memory_order_release);
  if (listen_fd >= 0) {
    #if defined(_WIN32)
    ::shutdown(static_cast<SOCKET>(listen_fd), SD_BOTH);
#else
    ::shutdown(listen_fd, SHUT_RDWR);
#endif
  }
  if (accept_thread.joinable()) {
    accept_thread.join();
  }
  if (listen_fd >= 0) {
    prismd::platform::CloseSocket(listen_fd);
    listen_fd = -1;
  }
  SecureZeroString(config.username);
  SecureZeroString(config.password);
}

bool ProxyRelayManager::IsSafeUpstreamHost(const std::string& host) {
  if (host.empty() || host.size() > kMaxUpstreamHostBytes) {
    return false;
  }
  bool has_colon = false;
  for (char raw_c : host) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    if (c == '\0' || c < 0x20 || c >= 0x7F || std::isspace(c) || std::iscntrl(c)) {
      return false;
    }
    if (c == ':') {
      has_colon = true;
      continue;
    }
    const bool allowed =
        std::isalnum(c) != 0 || c == '.' || c == '-' || c == '_';
    if (!allowed) {
      return false;
    }
  }
  if (has_colon) {
    // Only valid IPv6 literals may contain ':'; rejects host:port and scheme://host.
    in6_addr addr6{};
    return ::inet_pton(AF_INET6, host.c_str(), &addr6) == 1;
  }
  if (host.front() == '.' || host.front() == '-' || host.back() == '-' ||
      host.find("..") != std::string::npos) {
    return false;
  }
  return true;
}

bool ProxyRelayManager::IsSafeCredentialValue(const std::string& value,
                                              bool allow_colon) {
  if (HasControlChars(value)) {
    return false;
  }
  if (!allow_colon && value.find(':') != std::string::npos) {
    return false;
  }
  return true;
}

bool ProxyRelayManager::IsSafeRelayConfig(const ProxyRelayConfig& cfg) {
  if (cfg.profile_id.empty() || cfg.profile_id.size() > kMaxProfileIdBytes ||
      IsWhitespaceOnly(cfg.profile_id) || HasControlChars(cfg.profile_id)) {
    return false;
  }
  if (!IsSafeUpstreamHost(cfg.upstream_host) || cfg.upstream_port == 0) {
    return false;
  }
  if (cfg.upstream_scheme == "http") {
    if (!IsSafeCredentialValue(cfg.username, false) ||
        !IsSafeCredentialValue(cfg.password, true) ||
        cfg.username.size() > kMaxHttpCredentialBytes ||
        cfg.password.size() > kMaxHttpCredentialBytes) {
      return false;
    }
  } else if (cfg.upstream_scheme == "socks5") {
    if (!IsSafeCredentialValue(cfg.username, true) ||
        !IsSafeCredentialValue(cfg.password, true) ||
        cfg.username.size() > kMaxSocks5CredentialBytes ||
        cfg.password.size() > kMaxSocks5CredentialBytes) {
      return false;
    }
  } else {
    return false;
  }
  return true;
}

bool ProxyRelayManager::IsSafeHttpHeaderBlock(std::string_view raw_headers,
                                              bool is_request) {
  if (raw_headers.size() < 4 ||
      raw_headers.find('\0') != std::string_view::npos ||
      raw_headers.substr(raw_headers.size() - 4) != "\r\n\r\n") {
    return false;
  }
  const auto first_end = raw_headers.find("\r\n");
  if (first_end == std::string_view::npos || first_end == 0 ||
      first_end > kMaxRequestLineBytes) {
    return false;
  }
  if (HasControlChars(raw_headers.substr(0, first_end))) {
    return false;
  }

  std::size_t pos = first_end + 2;
  std::size_t header_count = 0;
  bool seen_host = false;
  while (pos < raw_headers.size()) {
    const auto eol = raw_headers.find("\r\n", pos);
    if (eol == std::string_view::npos) {
      return false;
    }
    if (eol == pos) {
      // Terminating empty line must be at the exact end of the header block.
      return (eol + 2) == raw_headers.size();
    }
    if (++header_count > kMaxHttpHeaderLines) {
      return false;
    }
    const std::string_view line = raw_headers.substr(pos, eol - pos);
    for (char c : line) {
      const auto uc = static_cast<unsigned char>(c);
      if (c == '\0' || c == '\r' || c == '\n' ||
          (uc < 0x20 && c != '\t') || uc == 0x7F) {
        return false;
      }
    }
    const auto colon = line.find(':');
    if (colon == std::string_view::npos || colon == 0) {
      return false;
    }
    const std::string_view name = line.substr(0, colon);
    for (char c : name) {
      if (!IsHttpTokenChar(static_cast<unsigned char>(c))) {
        return false;
      }
    }
    const std::string_view raw_value = line.substr(colon + 1);
    const std::string_view value = TrimOws(raw_value);
    if (AsciiEqualsIgnoreCase(name, "transfer-encoding")) {
      return false;
    }
    if (AsciiEqualsIgnoreCase(name, "content-length") && value != "0") {
      return false;
    }
    if (is_request && AsciiEqualsIgnoreCase(name, "host")) {
      if (seen_host || raw_value.empty() || HasControlChars(raw_value) ||
          std::isspace(static_cast<unsigned char>(raw_value.back()))) {
        return false;
      }
      seen_host = true;
      std::string_view host_val = raw_value;
      if (host_val.front() == ' ') {
        host_val.remove_prefix(1);
      }
      if (host_val.empty()) {
        return false;
      }
      for (char c : host_val) {
        if (std::isspace(static_cast<unsigned char>(c))) {
          return false;
        }
      }
    }
    if (is_request && AsciiEqualsIgnoreCase(name, "proxy-authorization")) {
      if (raw_value.empty() || HasControlChars(raw_value) ||
          std::isspace(static_cast<unsigned char>(raw_value.back()))) {
        return false;
      }
      std::string_view auth_val = raw_value;
      if (auth_val.front() == ' ') {
        auth_val.remove_prefix(1);
      }
      if (auth_val.empty() ||
          std::isspace(static_cast<unsigned char>(auth_val.front()))) {
        return false;
      }
    }
    pos = eol + 2;
  }
  return false;
}

ProxyRelayManager::~ProxyRelayManager() { StopAll(); }

std::optional<ProxyRelayInfo> ProxyRelayManager::StartRelay(const ProxyRelayConfig& cfg) {
  if (!IsSafeRelayConfig(cfg)) {
    return std::nullopt;
  }

  StopRelay(cfg.profile_id);

#ifdef SOCK_CLOEXEC
  ScopedFd listen_fd(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0));
#else
  ScopedFd listen_fd(static_cast<int>(::socket(AF_INET, SOCK_STREAM, 0)));
#endif
  if (!listen_fd.valid()) {
    return std::nullopt;
  }
  SetSocketCloexec(listen_fd.get());

  int opt = 1;
  ::setsockopt(listen_fd.get(), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(0);  // ephemeral loopback port
  if (::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1) {
    return std::nullopt;
  }

  if (::bind(listen_fd.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 ||
      ::listen(listen_fd.get(), 32) < 0) {
    return std::nullopt;
  }

  sockaddr_in bound{};
  socklen_t blen = sizeof(bound);
  if (::getsockname(listen_fd.get(), reinterpret_cast<sockaddr*>(&bound), &blen) != 0 ||
      ntohs(bound.sin_port) == 0) {
    return std::nullopt;
  }

  auto inst = std::make_unique<RelayInstance>();
  inst->config = cfg;
  if (inst->config.username.empty()) {
    // Never retain unused passwords in memory when authentication is disabled.
    SecureZeroString(inst->config.password);
  }
  inst->listen_fd = listen_fd.Release();
  inst->local_port = ntohs(bound.sin_port);
  inst->running.store(true);

  ProxyRelayInfo info;
  info.profile_id = cfg.profile_id;
  info.local_host = "127.0.0.1";
  info.local_port = inst->local_port;
  info.upstream_scheme = cfg.upstream_scheme;
  info.upstream_host = cfg.upstream_host;
  info.upstream_port = cfg.upstream_port;
  info.authenticated = !cfg.username.empty();

  RelayInstance* raw = inst.get();
  try {
    inst->accept_thread = std::thread(&ProxyRelayManager::AcceptLoop, raw);
  } catch (...) {
    return std::nullopt;
  }

  std::unique_ptr<RelayInstance> replaced;
  {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = relays_.find(cfg.profile_id);
    if (it != relays_.end()) {
      replaced = std::move(it->second);
      it->second = std::move(inst);
    } else {
      relays_.emplace(cfg.profile_id, std::move(inst));
    }
  }
  // Destroy any concurrently replaced instance outside mu_ to avoid joining under lock.
  replaced.reset();
  return info;
}

bool ProxyRelayManager::StopRelay(const std::string& profile_id) {
  if (profile_id.empty() || profile_id.size() > kMaxProfileIdBytes ||
      HasControlChars(profile_id)) {
    return false;
  }
  std::unique_ptr<RelayInstance> inst;
  {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = relays_.find(profile_id);
    if (it == relays_.end()) return false;
    inst = std::move(it->second);
    relays_.erase(it);
  }
  // RelayInstance destructor shuts down, closes listen_fd, joins accept_thread,
  // and securely zeroes stored credentials.
  inst.reset();
  return true;
}

std::optional<ProxyRelayInfo> ProxyRelayManager::GetRelay(const std::string& profile_id) const {
  if (profile_id.empty() || profile_id.size() > kMaxProfileIdBytes ||
      HasControlChars(profile_id)) {
    return std::nullopt;
  }
  std::lock_guard<std::mutex> lock(mu_);
  auto it = relays_.find(profile_id);
  if (it == relays_.end()) return std::nullopt;
  const auto& inst = it->second;
  return ProxyRelayInfo{
      inst->config.profile_id,
      "127.0.0.1",
      inst->local_port,
      inst->config.upstream_scheme,
      inst->config.upstream_host,
      inst->config.upstream_port,
      !inst->config.username.empty(),
  };
}

std::vector<ProxyRelayInfo> ProxyRelayManager::ListRelays() const {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<ProxyRelayInfo> out;
  for (const auto& kv : relays_) {
    const auto& inst = kv.second;
    out.push_back(ProxyRelayInfo{
        inst->config.profile_id,
        "127.0.0.1",
        inst->local_port,
        inst->config.upstream_scheme,
        inst->config.upstream_host,
        inst->config.upstream_port,
        !inst->config.username.empty(),
    });
  }
  return out;
}

void ProxyRelayManager::StopAll() {
  std::vector<std::string> ids;
  {
    std::lock_guard<std::mutex> lock(mu_);
    for (const auto& kv : relays_) ids.push_back(kv.first);
  }
  for (const auto& id : ids) StopRelay(id);
}

void ProxyRelayManager::AcceptLoop(RelayInstance* inst) {
  while (inst->running.load(std::memory_order_acquire)) {
    PrismPollFd pfd{};
    pfd.fd = inst->listen_fd;
    pfd.events = POLLIN;
    int prc = PrismPoll(&pfd, 1, 50);
    if (prc < 0) {
      if (errno == EINTR) continue;
      if (!inst->running.load(std::memory_order_acquire)) break;
      continue;
    }
    if (prc == 0) {
      continue;
    }
    if ((pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0 &&
        !inst->running.load(std::memory_order_acquire)) {
      break;
    }
    sockaddr_in cli{};
    socklen_t clen = sizeof(cli);
#if defined(__linux__) && defined(SOCK_CLOEXEC)
    int cfd = ::accept4(inst->listen_fd, reinterpret_cast<sockaddr*>(&cli),
                        &clen, SOCK_CLOEXEC);
#else
    int cfd = static_cast<int>(::accept(inst->listen_fd, reinterpret_cast<sockaddr*>(&cli), &clen));
#endif
    if (cfd < 0) {
      if (!inst->running.load(std::memory_order_acquire)) break;
      if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK ||
          errno == ECONNABORTED) {
        continue;
      }
      if (errno == EMFILE || errno == ENFILE || errno == ENOBUFS ||
          errno == ENOMEM) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      continue;
    }
    ScopedFd client_guard(cfd);
    SetSocketCloexec(client_guard.get());

    // Defense-in-depth: strictly allow only loopback peers.
    if (cli.sin_family != AF_INET ||
        (ntohl(cli.sin_addr.s_addr) & 0xFF000000U) != 0x7F000000U) {
      continue;
    }

    const std::size_t current =
        inst->active_tunnels->fetch_add(1, std::memory_order_relaxed);
    if (current >= kMaxConcurrentTunnelsPerRelay) {
      inst->active_tunnels->fetch_sub(1, std::memory_order_relaxed);
      const char* busy =
          "HTTP/1.1 503 Service Unavailable\r\n"
          "Content-Length: 0\r\nConnection: close\r\n\r\n";
      SendAll(client_guard.get(), busy, std::strlen(busy));
      continue;
    }

    try {
      std::thread(&ProxyRelayManager::HandleTunnelClient,
                  client_guard.get(),
                  inst->config,
                  inst->active_tunnels)
          .detach();
      (void)client_guard.Release();
    } catch (...) {
      inst->active_tunnels->fetch_sub(1, std::memory_order_relaxed);
      // client_guard closes cfd automatically on thread creation failure.
    }
  }
}

int ProxyRelayManager::ConnectTcp(const std::string& host, uint16_t port) {
  if (!IsSafeUpstreamHost(host) || port == 0) {
    return -1;
  }
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* res = nullptr;
  std::string port_str = std::to_string(port);
  if (::getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
    return -1;
  }
  ScopedFd connected_fd;
  for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
#ifdef SOCK_CLOEXEC
    ScopedFd candidate(
        ::socket(p->ai_family, p->ai_socktype | SOCK_CLOEXEC, p->ai_protocol));
#else
    ScopedFd candidate(static_cast<int>(::socket(p->ai_family, p->ai_socktype, p->ai_protocol)));
#endif
    if (!candidate.valid()) continue;
    SetSocketCloexec(candidate.get());
    SetSocketTimeouts(candidate.get(), kSocketIoTimeoutSec);
#ifdef _WIN32
    int crc = ::connect(candidate.get(), p->ai_addr, static_cast<int>(p->ai_addrlen));
#else
    int crc = ::connect(candidate.get(), p->ai_addr, p->ai_addrlen);
#endif
    if (crc == 0) {
      connected_fd = std::move(candidate);
      break;
    }
    if (errno == EINTR || errno == EINPROGRESS) {
      const auto deadline = std::chrono::steady_clock::now() +
                            std::chrono::seconds(kSocketIoTimeoutSec);
      bool ok = false;
      while (true) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) break;
        const auto rem_ms =
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now)
                .count();
        PrismPollFd pfd{};
        pfd.fd = candidate.get();
        pfd.events = POLLOUT;
        int prc = PrismPoll(&pfd, 1,
                         rem_ms > 0 ? static_cast<int>(
                                          std::min<long long>(rem_ms, 60000))
                                    : 1);
        if (prc < 0) {
          if (errno == EINTR) continue;
          break;
        }
        if (prc == 0 || (pfd.revents & POLLNVAL) != 0) break;
        int so_err = 0;
        socklen_t slen = sizeof(so_err);
#if defined(_WIN32)
        char* optval = reinterpret_cast<char*>(&so_err);
#else
        int* optval = &so_err;
#endif
        if (::getsockopt(candidate.get(), SOL_SOCKET, SO_ERROR, optval,
                         &slen) == 0 &&
            so_err == 0) {
          ok = true;
        }
        break;
      }
      if (ok) {
        connected_fd = std::move(candidate);
        break;
      }
    }
  }
  ::freeaddrinfo(res);
  return connected_fd.Release();
}

bool ProxyRelayManager::HandshakeUpstreamHttp(int up_fd,
                                              const ProxyRelayConfig& cfg,
                                              const std::string& target_host,
                                              uint16_t target_port) {
  if (up_fd < 0 || !IsSafeUpstreamHost(target_host) || target_port == 0) {
    return false;
  }
  if (!IsSafeCredentialValue(cfg.username, false) ||
      !IsSafeCredentialValue(cfg.password, true) ||
      cfg.username.size() > kMaxHttpCredentialBytes ||
      cfg.password.size() > kMaxHttpCredentialBytes) {
    return false;
  }

  const std::string formatted_host =
      (target_host.find(':') != std::string::npos)
          ? ("[" + target_host + "]")
          : target_host;

  std::string data;
  ScopedStringWiper data_wiper{data};
  data.reserve(256 + formatted_host.size() * 2);
  data += "CONNECT ";
  data += formatted_host;
  data += ":";
  data += std::to_string(target_port);
  data += " HTTP/1.1\r\nHost: ";
  data += formatted_host;
  data += ":";
  data += std::to_string(target_port);
  data += "\r\n";

  if (!cfg.username.empty()) {
    std::string raw_cred = cfg.username + ":" + cfg.password;
    ScopedStringWiper raw_wiper{raw_cred};
    std::string encoded_cred = Base64Encode(raw_cred);
    ScopedStringWiper enc_wiper{encoded_cred};
    data += "Proxy-Authorization: Basic ";
    data += encoded_cred;
    data += "\r\n";
  }
  data += "\r\n";

  bool sent = false;
  if (data.size() <= kMaxRelayRequestHeaderBytes) {
    sent = SendAll(up_fd, data.data(), data.size());
  }
  SecureZeroString(data);
  if (!sent) {
    return false;
  }

  std::string resp;
  bool too_large = false;
  if (!ReadHttpHeadersBounded(up_fd, kMaxRelayResponseHeaderBytes,
                              kSocketIoTimeoutSec, resp, too_large) ||
      too_large) {
    return false;
  }
  return IsHttp200StatusLine(resp, kMaxRequestLineBytes) &&
         IsSafeHttpHeaderBlock(resp, false);
}

bool ProxyRelayManager::HandshakeUpstreamSocks5(int up_fd,
                                                const ProxyRelayConfig& cfg,
                                                const std::string& target_host,
                                                uint16_t target_port) {
  if (up_fd < 0 || !IsSafeUpstreamHost(target_host) || target_port == 0 ||
      target_host.empty() || target_host.size() > 255 ||
      !IsSafeCredentialValue(cfg.username, true) ||
      !IsSafeCredentialValue(cfg.password, true) ||
      cfg.username.size() > kMaxSocks5CredentialBytes ||
      cfg.password.size() > kMaxSocks5CredentialBytes) {
    return false;
  }

  const bool has_auth = !cfg.username.empty();

  // 1. Greeting (RFC 1928)
  std::vector<uint8_t> greet;
  if (has_auth) {
    greet = {0x05, 0x02, 0x00, 0x02};  // NO AUTH or USER/PASS
  } else {
    greet = {0x05, 0x01, 0x00};        // NO AUTH
  }
  if (!SendAll(up_fd, greet.data(), greet.size())) return false;

  uint8_t method_rep[2] = {0, 0};
  if (!RecvExact(up_fd, method_rep, sizeof(method_rep)) || method_rep[0] != 0x05) {
    return false;
  }

  // 2. Username/Password subnegotiation (RFC 1929)
  if (method_rep[1] == 0x02) {
    if (!has_auth) {
      // Upstream selected USER/PASS even though we only offered NO AUTH.
      return false;
    }
    std::vector<uint8_t> auth;
    ScopedByteVectorWiper auth_wiper{auth};
    auth.reserve(3 + cfg.username.size() + cfg.password.size());
    auth.push_back(0x01);
    auth.push_back(static_cast<uint8_t>(cfg.username.size()));
    auth.insert(auth.end(), cfg.username.begin(), cfg.username.end());
    auth.push_back(static_cast<uint8_t>(cfg.password.size()));
    auth.insert(auth.end(), cfg.password.begin(), cfg.password.end());
    const bool sent_auth = SendAll(up_fd, auth.data(), auth.size());
    if (!sent_auth) return false;

    uint8_t auth_rep[2] = {0, 0};
    if (!RecvExact(up_fd, auth_rep, sizeof(auth_rep)) ||
        auth_rep[0] != 0x01 || auth_rep[1] != 0x00) {
      return false;
    }
  } else if (method_rep[1] != 0x00) {
    return false;
  }

  // 3. CONNECT request (RFC 1928 ATYP=0x03 DOMAINNAME for remote resolution / socks5h)
  std::vector<uint8_t> conn;
  conn.reserve(7 + target_host.size());
  conn.push_back(0x05);
  conn.push_back(0x01);  // CONNECT
  conn.push_back(0x00);  // RSV
  conn.push_back(0x03);  // DOMAINNAME
  conn.push_back(static_cast<uint8_t>(target_host.size()));
  conn.insert(conn.end(), target_host.begin(), target_host.end());
  conn.push_back(static_cast<uint8_t>((target_port >> 8) & 0xFF));
  conn.push_back(static_cast<uint8_t>(target_port & 0xFF));
  if (!SendAll(up_fd, conn.data(), conn.size())) return false;

  static constexpr uint8_t kSocks5Version = 0x05;
  static constexpr uint8_t kSocks5RepSucceeded = 0x00;
  static constexpr uint8_t kSocks5Rsv = 0x00;
  static constexpr uint8_t kSocks5AtypIpv4 = 0x01;
  static constexpr uint8_t kSocks5AtypDomain = 0x03;
  static constexpr uint8_t kSocks5AtypIpv6 = 0x04;
  static constexpr std::size_t kSocks5Ipv4AddrLen = 4;
  static constexpr std::size_t kSocks5Ipv6AddrLen = 16;
  static constexpr std::size_t kSocks5PortLen = 2;

  const auto reply_deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(kSocketIoTimeoutSec);

  uint8_t rep_hdr[4] = {0, 0, 0, 0};
  if (!RecvExactUntil(up_fd, rep_hdr, sizeof(rep_hdr), reply_deadline) ||
      rep_hdr[0] != kSocks5Version ||
      rep_hdr[1] != kSocks5RepSucceeded ||
      rep_hdr[2] != kSocks5Rsv) {
    return false;
  }

  // Drain exact BND.ADDR + BND.PORT into a fixed stack buffer (max 255 + 2 = 257 bytes).
  std::size_t addr_len = 0;
  switch (rep_hdr[3]) {
    case kSocks5AtypIpv4:
      addr_len = kSocks5Ipv4AddrLen;
      break;
    case kSocks5AtypIpv6:
      addr_len = kSocks5Ipv6AddrLen;
      break;
    case kSocks5AtypDomain: {
      uint8_t dlen = 0;
      if (!RecvExactUntil(up_fd, &dlen, 1, reply_deadline) || dlen == 0) {
        return false;
      }
      addr_len = dlen;
      break;
    }
    default:
      return false;
  }

  std::array<uint8_t, 255 + kSocks5PortLen> drain{};
  const std::size_t total_drain = addr_len + kSocks5PortLen;
  if (total_drain < (1 + kSocks5PortLen) || total_drain > drain.size()) {
    return false;
  }
  if (!RecvExactUntil(up_fd, drain.data(), total_drain, reply_deadline)) {
    return false;
  }
  if (rep_hdr[3] == kSocks5AtypDomain) {
    const std::string_view bnd_domain(
        reinterpret_cast<const char*>(drain.data()), addr_len);
    if (HasControlChars(bnd_domain)) {
      return false;
    }
  }
  return true;
}

void ProxyRelayManager::BidirectionalPump(int fd_a, int fd_b) {
  if (fd_a < 0 || fd_b < 0) {
    return;
  }
  std::array<char, 8192> buf{};
  bool a_eof = false;
  bool b_eof = false;

  while (!a_eof || !b_eof) {
    PrismPollFd fds[2]{};
    fds[0].fd = a_eof ? -1 : fd_a;
    fds[0].events = a_eof ? 0 : POLLIN;
    fds[1].fd = b_eof ? -1 : fd_b;
    fds[1].events = b_eof ? 0 : POLLIN;

    int rc = PrismPoll(fds, 2, kSocketIoTimeoutSec * 1000);
    if (rc < 0 && errno == EINTR) continue;
    if (rc <= 0) break;
    if ((fds[0].revents & POLLNVAL) || (fds[1].revents & POLLNVAL)) break;

    if (!a_eof && (fds[0].revents & (POLLIN | POLLHUP | POLLERR))) {
#if defined(_WIN32)
      const int n = ::recv(static_cast<SOCKET>(fd_a), buf.data(), static_cast<int>(buf.size()), 0);
#else
      const ssize_t n = ::recv(fd_a, buf.data(), buf.size(), 0);
#endif
      if (n > 0) {
        if (!SendAll(fd_b, buf.data(), static_cast<std::size_t>(n),
                     kSocketIoTimeoutSec)) {
          break;
        }
      } else if (n == 0) {
        a_eof = true;
        (void)::shutdown(fd_b, kPrismShutWr);
      } else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
        break;
      }
    }

    if (!b_eof && (fds[1].revents & (POLLIN | POLLHUP | POLLERR))) {
#if defined(_WIN32)
      const int n = ::recv(static_cast<SOCKET>(fd_b), buf.data(), static_cast<int>(buf.size()), 0);
#else
      const ssize_t n = ::recv(fd_b, buf.data(), buf.size(), 0);
#endif
      if (n > 0) {
        if (!SendAll(fd_a, buf.data(), static_cast<std::size_t>(n),
                     kSocketIoTimeoutSec)) {
          break;
        }
      } else if (n == 0) {
        b_eof = true;
        (void)::shutdown(fd_a, kPrismShutWr);
      } else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
        break;
      }
    }
  }

  if (!a_eof) {
    (void)::shutdown(fd_b, kPrismShutWr);
  }
  if (!b_eof) {
    (void)::shutdown(fd_a, kPrismShutWr);
  }
  SecureZeroBytes(buf.data(), buf.size());
}

void ProxyRelayManager::HandleTunnelClient(
    int client_fd,
    ProxyRelayConfig cfg,
    std::shared_ptr<std::atomic<std::size_t>> active_tunnels) {
  ScopedTunnelSlot tunnel_slot{std::move(active_tunnels)};
  ScopedFd client_guard(client_fd);
  ScopedCredentialWiper cred_wiper{cfg};
  if (!client_guard.valid()) {
    return;
  }
  SetSocketTimeouts(client_guard.get(), kSocketIoTimeoutSec);

  std::string raw;
  ScopedStringWiper raw_wiper{raw};
  bool too_large = false;
  if (!ReadHttpHeadersBounded(client_guard.get(),
                              kMaxRelayRequestHeaderBytes,
                              kSocketIoTimeoutSec,
                              raw,
                              too_large)) {
    if (too_large) {
      const char* hdr_too_large =
          "HTTP/1.1 431 Request Header Fields Too Large\r\n"
          "Content-Length: 0\r\nConnection: close\r\n\r\n";
      SendAll(client_guard.get(), hdr_too_large, std::strlen(hdr_too_large));
    }
    return;
  }

  const auto line_end = raw.find("\r\n");
  if (line_end == std::string::npos || line_end == 0 ||
      line_end > kMaxRequestLineBytes ||
      !IsSafeHttpHeaderBlock(raw, true)) {
    const char* bad =
        "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    SendAll(client_guard.get(), bad, std::strlen(bad));
    return;
  }

  std::string method;
  std::string target;
  std::string version;
  if (!ParseConnectRequestLine(std::string_view(raw).substr(0, line_end),
                               method, target, version)) {
    const char* bad =
        "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    SendAll(client_guard.get(), bad, std::strlen(bad));
    return;
  }

  if (method != "CONNECT") {
    const char* bad =
        "HTTP/1.1 405 Method Not Allowed\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    SendAll(client_guard.get(), bad, std::strlen(bad));
    return;
  }

  std::string target_host;
  uint16_t target_port = 0;
  if ((version != "HTTP/1.1" && version != "HTTP/1.0") ||
      !ParseHostPort(target, target_host, target_port)) {
    const char* bad =
        "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    SendAll(client_guard.get(), bad, std::strlen(bad));
    return;
  }

  if (!IsSafeRelayConfig(cfg)) {
    const char* fail =
        "HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    SendAll(client_guard.get(), fail, std::strlen(fail));
    return;
  }

  ScopedFd up_guard(ConnectTcp(cfg.upstream_host, cfg.upstream_port));
  if (!up_guard.valid()) {
    const char* fail =
        "HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    SendAll(client_guard.get(), fail, std::strlen(fail));
    return;
  }

  bool ok = false;
  if (cfg.upstream_scheme == "socks5") {
    ok = HandshakeUpstreamSocks5(up_guard.get(), cfg, target_host, target_port);
  } else {
    ok = HandshakeUpstreamHttp(up_guard.get(), cfg, target_host, target_port);
  }

  // Credentials are no longer needed once the upstream handshake finishes.
  SecureZeroString(cfg.username);
  SecureZeroString(cfg.password);

  if (!ok) {
    const char* fail =
        "HTTP/1.1 502 Bad Gateway\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    SendAll(client_guard.get(), fail, std::strlen(fail));
    return;
  }

  const char* est =
      "HTTP/1.1 200 Connection Established\r\nX-Prism-Proxy-Relay: native-cpp20\r\n\r\n";
  if (SendAll(client_guard.get(), est, std::strlen(est))) {
    BidirectionalPump(client_guard.get(), up_guard.get());
  }
}

}  // namespace prismd
