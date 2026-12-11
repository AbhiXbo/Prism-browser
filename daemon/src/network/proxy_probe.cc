// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Non-Blocking POSIX TCP Proxy Endpoint Probe

#include "proxy_probe.h"

#include "platform_compat.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#if !defined(_WIN32)
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace prismd {
namespace {

constexpr std::size_t kMaxHostLength = 253;
constexpr std::size_t kMaxErrorLength = 256;
constexpr std::size_t kMaxAddressAttempts = 16;
constexpr int kMinTimeoutMs = 100;
constexpr int kMaxTimeoutMs = 15000;

class ScopedFd {
 public:
  explicit ScopedFd(int fd) noexcept : fd_(fd) {}
  ~ScopedFd() {
    if (fd_ >= 0) {
      prismd::platform::CloseSocket(fd_);
    }
  }

  ScopedFd(const ScopedFd&) = delete;
  ScopedFd& operator=(const ScopedFd&) = delete;

  int get() const noexcept { return fd_; }
  bool valid() const noexcept { return fd_ >= 0; }

 private:
  int fd_ = -1;
};

bool IsWhitespaceOrControl(unsigned char uc) noexcept {
  return uc <= 0x20U || uc == 0x7FU || (uc >= 0x80U && uc <= 0x9FU);
}

bool IsAsciiHostnameChar(char ch) noexcept {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
         (ch >= '0' && ch <= '9') || ch == '-' || ch == '.';
}

bool IsValidIpv6Literal(std::string_view literal) {
  if (literal.empty() || literal.size() > kMaxHostLength) {
    return false;
  }
  bool has_colon = false;
  for (const char ch : literal) {
    const bool is_hex = (ch >= '0' && ch <= '9') ||
                        (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
    if (ch == ':') {
      has_colon = true;
    } else if (!is_hex && ch != '.') {
      return false;
    }
  }
  if (!has_colon) {
    return false;
  }
  const std::string addr_str(literal);
  struct in6_addr addr6 {};
  return ::inet_pton(AF_INET6, addr_str.c_str(), &addr6) == 1;
}

std::string SanitizeErrorText(std::string_view raw) {
  std::string out;
  const std::size_t limit = std::min(raw.size(), kMaxErrorLength);
  out.reserve(limit);
  for (std::size_t i = 0; i < limit; ++i) {
    const auto uc = static_cast<unsigned char>(raw[i]);
    if (uc < 0x20U || uc == 0x7FU || (uc >= 0x80U && uc <= 0x9FU)) {
      continue;
    }
    out.push_back(raw[i]);
  }
  return out;
}

double ElapsedMs(std::chrono::steady_clock::time_point start) {
  const auto now = std::chrono::steady_clock::now();
  const double ms =
      std::chrono::duration<double, std::milli>(now - start).count();
  return (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0;
}

bool ValidateAndNormalizeHost(const std::string& host,
                              std::string& normalized_host,
                              std::string& error) {
  if (host.empty()) {
    error = "host must not be empty";
    return false;
  }
  if (host.size() > kMaxHostLength) {
    error = "host exceeds maximum length of 253 characters";
    return false;
  }
  for (const char ch : host) {
    const auto uc = static_cast<unsigned char>(ch);
    if (IsWhitespaceOrControl(uc)) {
      error = "host must not contain whitespace or control characters";
      return false;
    }
    if (uc >= 0x80U) {
      error = "host must contain only ASCII characters";
      return false;
    }
  }

  const std::string_view host_sv(host);
  if (host_sv.front() == '[' || host_sv.back() == ']') {
    if (host_sv.size() <= 2 || host_sv.front() != '[' ||
        host_sv.back() != ']') {
      error = "host contains malformed IPv6 brackets";
      return false;
    }
    const std::string_view inner = host_sv.substr(1, host_sv.size() - 2);
    if (!IsValidIpv6Literal(inner)) {
      error = "host contains invalid IPv6 literal";
      return false;
    }
    normalized_host = std::string(inner);
    return true;
  }

  if (host_sv.find('[') != std::string_view::npos ||
      host_sv.find(']') != std::string_view::npos) {
    error = "host contains malformed IPv6 brackets";
    return false;
  }

  if (host_sv.find(':') != std::string_view::npos) {
    if (!IsValidIpv6Literal(host_sv)) {
      error = "host contains invalid IPv6 literal";
      return false;
    }
    normalized_host = host;
    return true;
  }

  if (host_sv.front() == '-' || host_sv == "." || host_sv == ".." ||
      host_sv.find("..") != std::string_view::npos) {
    error = "host contains invalid hostname syntax";
    return false;
  }
  for (const char ch : host_sv) {
    if (!IsAsciiHostnameChar(ch)) {
      error = "host contains invalid characters";
      return false;
    }
  }

  normalized_host = host;
  return true;
}

}  // namespace

ProxyProbeResult ProbeTcpEndpoint(const std::string& host,
                                  uint16_t port,
                                  int timeout_ms) {
  ProxyProbeResult result;
  std::string normalized_host;

  if (!ValidateAndNormalizeHost(host, normalized_host, result.error)) {
    return result;
  }
  if (port == 0) {
    result.error = "port must be non-zero";
    return result;
  }

  const int effective_timeout_ms =
      std::clamp(timeout_ms, kMinTimeoutMs, kMaxTimeoutMs);
  const auto overall_start = std::chrono::steady_clock::now();
  const auto deadline =
      overall_start + std::chrono::milliseconds(effective_timeout_ms);

  struct addrinfo hints {};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_TCP;

  const std::string port_str = std::to_string(port);
  struct addrinfo* raw_res = nullptr;
  const int gai_rc = ::getaddrinfo(normalized_host.c_str(), port_str.c_str(),
                                   &hints, &raw_res);
  if (gai_rc != 0 || raw_res == nullptr) {
    result.latency_ms = ElapsedMs(overall_start);
    result.error = SanitizeErrorText(std::string("getaddrinfo failed: ") +
                                     ::gai_strerror(gai_rc));
    return result;
  }

  std::unique_ptr<struct addrinfo, decltype(&::freeaddrinfo)> res(
      raw_res, &::freeaddrinfo);

  std::string last_error = "no resolved addresses";
  std::size_t attempt_count = 0;

  for (struct addrinfo* rp = res.get();
       rp != nullptr && attempt_count < kMaxAddressAttempts;
       rp = rp->ai_next, ++attempt_count) {
    const auto now = std::chrono::steady_clock::now();
    if (now >= deadline) {
      last_error = "connection timed out";
      break;
    }

    ScopedFd sock(static_cast<int>(::socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol)));
    if (!sock.valid()) {
      last_error = SanitizeErrorText(std::string("socket failed: ") +
                                     std::strerror(errno));
      continue;
    }

    const auto attempt_start = std::chrono::steady_clock::now();
#if defined(_WIN32)
    u_long nonblock = 1;
    if (::ioctlsocket(static_cast<SOCKET>(sock.get()), FIONBIO, &nonblock) != 0) {
      last_error = "ioctlsocket(FIONBIO) failed";
      continue;
    }
    const int connect_rc = ::connect(static_cast<SOCKET>(sock.get()), rp->ai_addr,
                                     static_cast<int>(rp->ai_addrlen));
    if (connect_rc == 0) {
      result.reachable = true;
      result.latency_ms = ElapsedMs(attempt_start);
      result.error.clear();
      return result;
    }
    const int wsa_err = ::WSAGetLastError();
    if (wsa_err != WSAEWOULDBLOCK && wsa_err != WSAEINPROGRESS) {
      last_error = "connect failed (WSA " + std::to_string(wsa_err) + ")";
      continue;
    }
#else
    (void)::fcntl(sock.get(), F_SETFD, FD_CLOEXEC);

    const int flags = ::fcntl(sock.get(), F_GETFL, 0);
    if (flags < 0 ||
        ::fcntl(sock.get(), F_SETFL, flags | O_NONBLOCK) < 0) {
      last_error = SanitizeErrorText(std::string("fcntl(O_NONBLOCK) failed: ") +
                                     std::strerror(errno));
      continue;
    }

    const int connect_rc = ::connect(sock.get(), rp->ai_addr, rp->ai_addrlen);
    if (connect_rc == 0) {
      result.reachable = true;
      result.latency_ms = ElapsedMs(attempt_start);
      result.error.clear();
      return result;
    }

    if (errno != EINPROGRESS) {
      last_error = SanitizeErrorText(std::string("connect failed: ") +
                                     std::strerror(errno));
      continue;
    }
#endif

    for (;;) {
      const auto poll_now = std::chrono::steady_clock::now();
      if (poll_now >= deadline) {
        last_error = "connection timed out";
        break;
      }

      const auto remaining =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              deadline - poll_now)
              .count();
      const int poll_timeout_ms = static_cast<int>(
          std::clamp<long long>(remaining, 1LL,
                                static_cast<long long>(kMaxTimeoutMs)));

#if defined(_WIN32)
      WSAPOLLFD pfd {};
      pfd.fd = static_cast<SOCKET>(sock.get());
      pfd.events = POLLOUT;
      pfd.revents = 0;

      const int poll_rc = ::WSAPoll(&pfd, 1, poll_timeout_ms);
#else
      struct pollfd pfd {};
      pfd.fd = sock.get();
      pfd.events = POLLOUT;
      pfd.revents = 0;

      const int poll_rc = ::poll(&pfd, 1, poll_timeout_ms);
#endif
      if (poll_rc < 0) {
        if (errno == EINTR) {
          continue;
        }
        last_error = SanitizeErrorText(std::string("poll failed: ") +
                                       std::strerror(errno));
        break;
      }
      if (poll_rc == 0) {
        last_error = "connection timed out";
        break;
      }

      if ((pfd.revents & POLLNVAL) != 0) {
        last_error = "socket error during connect";
        break;
      }

      int so_error = 0;
      socklen_t so_len = sizeof(so_error);
      if (::getsockopt(sock.get(), SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_error), &so_len) <
          0) {
        last_error = SanitizeErrorText(
            std::string("getsockopt(SO_ERROR) failed: ") +
            std::strerror(errno));
        break;
      }
      if (so_error != 0) {
        last_error = SanitizeErrorText(std::string("connect failed: ") +
                                       std::strerror(so_error));
        break;
      }
      if ((pfd.revents & (POLLERR | POLLHUP)) != 0 &&
          (pfd.revents & POLLOUT) == 0) {
        last_error = "socket error during connect";
        break;
      }

      result.reachable = true;
      result.latency_ms = ElapsedMs(attempt_start);
      result.error.clear();
      return result;
    }
  }

  result.reachable = false;
  result.latency_ms = ElapsedMs(overall_start);
  result.error = SanitizeErrorText(last_error);
  return result;
}

}  // namespace prismd
