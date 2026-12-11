// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy URL Validator

#include "proxy_validator.h"

#include "platform_compat.h"

#if !defined(_WIN32)
#include <arpa/inet.h>
#include <netinet/in.h>
#endif
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace prismd {
namespace {

constexpr std::size_t kMaxProxyUrlLength = 4096;
constexpr std::size_t kMaxHostnameLength = 253;
constexpr std::size_t kMaxPortTokenLength = 5;
constexpr uint32_t kMinPort = 1;
constexpr uint32_t kMaxPort = 65535;

ProxyValidationResult MakeError(std::string message) {
  ProxyValidationResult result;
  result.valid = false;
  result.error = std::move(message);
  return result;
}

bool IsControlOrWhitespace(char ch) noexcept {
  const auto uch = static_cast<unsigned char>(ch);
  return uch <= 0x20U || uch == 0x7FU || (uch >= 0x80U && uch <= 0x9FU);
}

bool HasWhitespaceOrControl(std::string_view text) noexcept {
  for (const char ch : text) {
    if (IsControlOrWhitespace(ch)) {
      return true;
    }
  }
  return false;
}

bool IsAsciiHostnameChar(char ch) noexcept {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
         (ch >= '0' && ch <= '9') || ch == '-' || ch == '.';
}

bool IsValidIpv6Literal(std::string_view literal) {
  if (literal.empty() || literal.size() > kMaxHostnameLength) {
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

std::string ToLowerAscii(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (const char ch : text) {
    if (ch >= 'A' && ch <= 'Z') {
      out.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

bool ValidateCredentials(std::string_view username, std::string_view password,
                         std::string& error_out) {
  if (username.empty()) {
    error_out = "Proxy username must not be empty";
    return false;
  }
  if (HasWhitespaceOrControl(username)) {
    error_out =
        "Proxy username must not contain spaces or control characters";
    return false;
  }
  if (HasWhitespaceOrControl(password)) {
    error_out =
        "Proxy password must not contain spaces or control characters";
    return false;
  }
  return true;
}

bool ValidateHost(std::string_view host, bool is_bracketed_ipv6,
                  std::string& error_out) {
  if (host.empty()) {
    error_out = "Proxy host must not be empty";
    return false;
  }
  if (host.size() > kMaxHostnameLength) {
    error_out = "Proxy host must not exceed 253 characters";
    return false;
  }
  for (const char ch : host) {
    const auto uch = static_cast<unsigned char>(ch);
    if (IsControlOrWhitespace(ch)) {
      error_out = "Proxy host must not contain spaces or control characters";
      return false;
    }
    if (uch >= 0x80U) {
      error_out = "Proxy host must contain only ASCII characters";
      return false;
    }
    if (ch == '/' || ch == '\\' || ch == '?' || ch == '#' || ch == '@' ||
        ch == '[' || ch == ']') {
      error_out = "Proxy host contains an invalid character";
      return false;
    }
  }

  if (is_bracketed_ipv6) {
    if (!IsValidIpv6Literal(host)) {
      error_out = "Proxy IPv6 host literal is invalid";
      return false;
    }
    return true;
  }

  if (host.front() == '-' || host == "." || host == ".." ||
      host.find("..") != std::string_view::npos) {
    error_out = "Proxy host syntax is invalid";
    return false;
  }
  for (const char ch : host) {
    if (!IsAsciiHostnameChar(ch)) {
      error_out = "Proxy host contains an invalid character";
      return false;
    }
  }
  return true;
}

bool ParsePort(std::string_view token, uint16_t& port_out,
               std::string& error_out) {
  port_out = 0;
  if (token.empty()) {
    error_out = "Proxy port must not be empty";
    return false;
  }
  if (token.size() > kMaxPortTokenLength) {
    error_out = "Proxy port must be between 1 and 65535";
    return false;
  }
  for (const char ch : token) {
    if (ch < '0' || ch > '9') {
      error_out = "Proxy port must contain only ASCII digits (1-65535)";
      return false;
    }
  }
  if (token.front() == '0') {
    error_out = "Proxy port must be between 1 and 65535 without leading zeros";
    return false;
  }
  uint32_t parsed = 0;
  const char* begin = token.data();
  const char* end = token.data() + token.size();
  const auto [ptr, ec] = std::from_chars(begin, end, parsed);
  if (ec == std::errc::result_out_of_range || parsed < kMinPort ||
      parsed > kMaxPort) {
    error_out = "Proxy port must be between 1 and 65535";
    return false;
  }
  if (ec != std::errc() || ptr != end) {
    error_out = "Proxy port is invalid";
    return false;
  }
  port_out = static_cast<uint16_t>(parsed);
  return true;
}

}  // namespace

ProxyValidationResult ValidateProxyUrl(const std::string& raw_url) {
  if (raw_url.empty()) {
    return MakeError("Proxy URL must not be empty");
  }
  if (raw_url.size() > kMaxProxyUrlLength) {
    return MakeError("Proxy URL exceeds maximum length");
  }

  const std::string_view url(raw_url);
  if (HasWhitespaceOrControl(url)) {
    return MakeError("Proxy URL must not contain spaces or control characters");
  }

  const std::size_t scheme_sep = url.find("://");
  if (scheme_sep == std::string_view::npos) {
    return MakeError(
        "Proxy URL must include a scheme separator '://' (http, https, or "
        "socks5)");
  }

  const std::string_view raw_scheme = url.substr(0, scheme_sep);
  if (raw_scheme.empty()) {
    return MakeError("Proxy scheme must not be empty");
  }
  if (raw_scheme.size() > 16 || HasWhitespaceOrControl(raw_scheme)) {
    return MakeError(
        "Unsupported proxy scheme (expected http, https, or socks5)");
  }

  std::string scheme = ToLowerAscii(raw_scheme);
  if (scheme != "http" && scheme != "https" && scheme != "socks5") {
    return MakeError(
        "Unsupported proxy scheme (expected http, https, or socks5)");
  }

  std::string_view authority = url.substr(scheme_sep + 3);
  if (authority.find('?') != std::string_view::npos ||
      authority.find('#') != std::string_view::npos) {
    return MakeError("Proxy URL must not contain a query or fragment");
  }

  if (!authority.empty() && authority.back() == '/') {
    authority.remove_suffix(1);
  }
  if (authority.empty()) {
    return MakeError("Proxy host and port must not be empty");
  }
  if (authority.find('/') != std::string_view::npos) {
    return MakeError("Proxy URL must not contain a path");
  }

  bool has_auth = false;
  std::string_view hostport = authority;
  const std::size_t at_pos = authority.rfind('@');
  if (at_pos != std::string_view::npos) {
    const std::string_view userinfo = authority.substr(0, at_pos);
    hostport = authority.substr(at_pos + 1);
    if (userinfo.empty()) {
      return MakeError("Proxy credentials before '@' must not be empty");
    }
    const std::size_t colon = userinfo.find(':');
    if (colon == std::string_view::npos) {
      return MakeError("Proxy credentials must be in 'user:pass' format");
    }
    const std::string_view username = userinfo.substr(0, colon);
    const std::string_view password = userinfo.substr(colon + 1);
    std::string cred_error;
    if (!ValidateCredentials(username, password, cred_error)) {
      return MakeError(std::move(cred_error));
    }
    has_auth = true;
  }

  if (hostport.empty()) {
    return MakeError("Proxy host and port must not be empty");
  }

  std::string_view host_sv;
  std::string_view port_sv;
  bool is_bracketed_ipv6 = false;
  if (hostport.front() == '[') {
    is_bracketed_ipv6 = true;
    const std::size_t close_bracket = hostport.find(']');
    if (close_bracket == std::string_view::npos) {
      return MakeError("Proxy IPv6 host is missing closing ']'");
    }
    if (close_bracket <= 1) {
      return MakeError("Proxy host must not be empty");
    }
    host_sv = hostport.substr(1, close_bracket - 1);
    if (close_bracket + 1 >= hostport.size() ||
        hostport[close_bracket + 1] != ':') {
      return MakeError("Proxy URL must include a port (1-65535)");
    }
    if (close_bracket + 2 >= hostport.size()) {
      return MakeError("Proxy port must not be empty");
    }
    port_sv = hostport.substr(close_bracket + 2);
  } else {
    if (hostport.find('[') != std::string_view::npos ||
        hostport.find(']') != std::string_view::npos) {
      return MakeError("Proxy host contains an invalid bracket");
    }
    const std::size_t colon = hostport.find(':');
    if (colon == std::string_view::npos) {
      return MakeError("Proxy URL must include a port (1-65535)");
    }
    if (hostport.find(':', colon + 1) != std::string_view::npos) {
      return MakeError(
          "Proxy host contains multiple ':' characters (enclose IPv6 literals "
          "in brackets)");
    }
    host_sv = hostport.substr(0, colon);
    port_sv = hostport.substr(colon + 1);
  }

  std::string validation_error;
  if (!ValidateHost(host_sv, is_bracketed_ipv6, validation_error)) {
    return MakeError(std::move(validation_error));
  }

  uint16_t port = 0;
  if (!ParsePort(port_sv, port, validation_error)) {
    return MakeError(std::move(validation_error));
  }

  ProxyValidationResult result;
  result.valid = true;
  result.scheme = std::move(scheme);
  result.host = std::string(host_sv);
  result.port = port;
  result.has_auth = has_auth;
  return result;
}

}  // namespace prismd
