// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Bulk Proxy List Parser

#include "proxy_bulk_parser.h"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace prismd {
namespace {

bool IsLineTrimWhitespace(char ch) {
  return ch == ' ' || ch == '\t' || ch == '\r';
}

std::string_view TrimLineWhitespace(std::string_view text) {
  while (!text.empty() && IsLineTrimWhitespace(text.front())) {
    text.remove_prefix(1);
  }
  while (!text.empty() && IsLineTrimWhitespace(text.back())) {
    text.remove_suffix(1);
  }
  return text;
}

bool ContainsControlOrNul(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (ch == '\0' || uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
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

void SaturatingIncrement(std::size_t& value) {
  if (value < std::numeric_limits<std::size_t>::max()) {
    ++value;
  }
}

bool IsValidHost(std::string_view host) {
  if (host.empty() || host.size() > kMaxProxyHostnameBytes) {
    return false;
  }
  for (const char ch : host) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch <= 0x20U || uch == 0x7FU || ch == '/' || ch == '?' || ch == '#' ||
        ch == '@' || ch == '[' || ch == ']' || ch == '\\' || ch == '"' ||
        ch == '\'') {
      return false;
    }
  }
  return true;
}

bool ParsePort(std::string_view token, uint16_t& port_out) {
  if (token.empty() || token.size() > 5U || token.front() == '0') {
    return false;
  }
  for (const char ch : token) {
    if (ch < '0' || ch > '9') {
      return false;
    }
  }
  uint32_t parsed = 0;
  const char* begin = token.data();
  const char* end = token.data() + token.size();
  const auto [ptr, ec] = std::from_chars(begin, end, parsed);
  if (ec != std::errc() || ptr != end || parsed < 1U || parsed > 65535U) {
    return false;
  }
  port_out = static_cast<uint16_t>(parsed);
  return true;
}

bool ParseHostAndPort(std::string_view hostport, std::string_view& host_out,
                      uint16_t& port_out) {
  if (hostport.empty()) {
    return false;
  }
  if (hostport.front() == '[') {
    const std::size_t close_bracket = hostport.find(']');
    if (close_bracket == std::string_view::npos || close_bracket == 1) {
      return false;
    }
    if (close_bracket + 1 >= hostport.size() ||
        hostport[close_bracket + 1] != ':') {
      return false;
    }
    const std::string_view host = hostport.substr(1, close_bracket - 1);
    const std::string_view port_sv = hostport.substr(close_bracket + 2);
    if (!IsValidHost(host) || !ParsePort(port_sv, port_out)) {
      return false;
    }
    host_out = host;
    return true;
  }

  const std::size_t colon = hostport.find(':');
  if (colon == std::string_view::npos ||
      hostport.find(':', colon + 1) != std::string_view::npos) {
    return false;
  }
  const std::string_view host = hostport.substr(0, colon);
  const std::string_view port_sv = hostport.substr(colon + 1);
  if (!IsValidHost(host) || !ParsePort(port_sv, port_out)) {
    return false;
  }
  host_out = host;
  return true;
}

bool ParseSchemeLine(std::string_view line, std::size_t scheme_sep,
                     ParsedProxyEntry& entry_out) {
  std::string scheme = ToLowerAscii(line.substr(0, scheme_sep));
  if (scheme != "http" && scheme != "socks5") {
    return false;
  }

  std::string_view authority = line.substr(scheme_sep + 3);
  if (!authority.empty() && authority.back() == '/') {
    authority.remove_suffix(1);
  }
  if (authority.empty() || authority.find('/') != std::string_view::npos) {
    return false;
  }

  std::string_view username;
  std::string_view password;
  std::string_view hostport = authority;

  const std::size_t at_pos = authority.rfind('@');
  if (at_pos != std::string_view::npos) {
    const std::string_view userinfo = authority.substr(0, at_pos);
    hostport = authority.substr(at_pos + 1);
    const std::size_t colon = userinfo.find(':');
    if (colon == std::string_view::npos) {
      return false;
    }
    username = userinfo.substr(0, colon);
    password = userinfo.substr(colon + 1);
    if (username.empty()) {
      return false;
    }
  }

  std::string_view host;
  uint16_t port = 0;
  if (!ParseHostAndPort(hostport, host, port) || port == 0) {
    return false;
  }

  entry_out.scheme = std::move(scheme);
  entry_out.host = std::string(host);
  entry_out.port = port;
  entry_out.username = std::string(username);
  entry_out.password = std::string(password);
  return true;
}

bool ParseSchemelessLine(std::string_view line, ParsedProxyEntry& entry_out) {
  if (line.find('/') != std::string_view::npos ||
      line.find('@') != std::string_view::npos) {
    return false;
  }

  std::string_view host;
  std::string_view rest;

  if (line.front() == '[') {
    const std::size_t close_bracket = line.find(']');
    if (close_bracket == std::string_view::npos || close_bracket == 1) {
      return false;
    }
    if (close_bracket + 1 >= line.size() || line[close_bracket + 1] != ':') {
      return false;
    }
    host = line.substr(1, close_bracket - 1);
    rest = line.substr(close_bracket + 2);
  } else {
    const std::size_t first_colon = line.find(':');
    if (first_colon == std::string_view::npos) {
      return false;
    }
    host = line.substr(0, first_colon);
    rest = line.substr(first_colon + 1);
  }

  if (!IsValidHost(host)) {
    return false;
  }

  std::string_view port_sv;
  std::string_view username;
  std::string_view password;

  const std::size_t second_colon = rest.find(':');
  if (second_colon == std::string_view::npos) {
    port_sv = rest;
  } else {
    port_sv = rest.substr(0, second_colon);
    const std::string_view creds = rest.substr(second_colon + 1);
    const std::size_t third_colon = creds.find(':');
    if (third_colon == std::string_view::npos) {
      return false;
    }
    username = creds.substr(0, third_colon);
    password = creds.substr(third_colon + 1);
    if (username.empty()) {
      return false;
    }
  }

  uint16_t port = 0;
  if (!ParsePort(port_sv, port) || port == 0) {
    return false;
  }

  entry_out.scheme = "http";
  entry_out.host = std::string(host);
  entry_out.port = port;
  entry_out.username = std::string(username);
  entry_out.password = std::string(password);
  return true;
}

}  // namespace

BulkProxyParseResult ParseBulkProxyList(const std::string& raw_text) {
  BulkProxyParseResult result;

  // Reject oversized (>1 MiB) payloads and NUL-byte injection before parsing.
  if (raw_text.size() > kMaxBulkProxyInputBytes ||
      raw_text.find('\0') != std::string::npos) {
    result.skipped_lines = 1;
    return result;
  }

  const std::string_view input(raw_text);

  std::size_t pos = 0;
  while (pos < input.size()) {
    const std::size_t nl = input.find('\n', pos);
    std::string_view line =
        (nl == std::string_view::npos) ? input.substr(pos)
                                       : input.substr(pos, nl - pos);
    pos = (nl == std::string_view::npos) ? input.size() : nl + 1;

    line = TrimLineWhitespace(line);
    if (line.empty() || line.front() == '#') {
      continue;
    }

    if (line.size() > kMaxBulkProxyLineBytes || ContainsControlOrNul(line) ||
        result.entries.size() >= kMaxBulkProxyEntries) {
      SaturatingIncrement(result.skipped_lines);
      continue;
    }

    ParsedProxyEntry entry;
    const std::size_t scheme_sep = line.find("://");
    const bool ok = (scheme_sep != std::string_view::npos)
                        ? ParseSchemeLine(line, scheme_sep, entry)
                        : ParseSchemelessLine(line, entry);
    if (!ok) {
      SaturatingIncrement(result.skipped_lines);
      continue;
    }

    result.entries.push_back(std::move(entry));
  }

  return result;
}

}  // namespace prismd
