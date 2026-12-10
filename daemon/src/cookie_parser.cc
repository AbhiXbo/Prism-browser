// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Netscape HTTP Cookie File Parser

#include "cookie_parser.h"

#include <array>
#include <cctype>
#include <charconv>
#include <string_view>

namespace prismd {
namespace {

constexpr std::string_view kHttpOnlyPrefix = "#HttpOnly_";

bool IsBlankLine(std::string_view line) {
  for (char ch : line) {
    if (!std::isspace(static_cast<unsigned char>(ch))) {
      return false;
    }
  }
  return true;
}

bool ParseBoolToken(std::string_view token, bool& out) {
  if (token.size() == 4) {
    if (std::toupper(static_cast<unsigned char>(token[0])) == 'T' &&
        std::toupper(static_cast<unsigned char>(token[1])) == 'R' &&
        std::toupper(static_cast<unsigned char>(token[2])) == 'U' &&
        std::toupper(static_cast<unsigned char>(token[3])) == 'E') {
      out = true;
      return true;
    }
    return false;
  }
  if (token.size() == 5) {
    if (std::toupper(static_cast<unsigned char>(token[0])) == 'F' &&
        std::toupper(static_cast<unsigned char>(token[1])) == 'A' &&
        std::toupper(static_cast<unsigned char>(token[2])) == 'L' &&
        std::toupper(static_cast<unsigned char>(token[3])) == 'S' &&
        std::toupper(static_cast<unsigned char>(token[4])) == 'E') {
      out = false;
      return true;
    }
    return false;
  }
  return false;
}

bool ParseInt64Token(std::string_view token, int64_t& out) {
  if (token.empty()) {
    return false;
  }
  int64_t parsed = 0;
  const char* begin = token.data();
  const char* end = token.data() + token.size();
  const auto [ptr, ec] = std::from_chars(begin, end, parsed);
  if (ec != std::errc() || ptr != end) {
    return false;
  }
  out = parsed;
  return true;
}

bool SplitSevenTabFields(std::string_view line,
                         std::array<std::string_view, 7>& fields) {
  std::size_t start = 0;
  for (std::size_t i = 0; i < 6; ++i) {
    const std::size_t tab_pos = line.find('\t', start);
    if (tab_pos == std::string_view::npos) {
      return false;
    }
    fields[i] = line.substr(start, tab_pos - start);
    start = tab_pos + 1;
  }
  if (line.find('\t', start) != std::string_view::npos) {
    return false;
  }
  fields[6] = line.substr(start);
  return true;
}

}  // namespace

CookieParseResult ParseNetscapeCookies(const std::string& netscape_text) {
  CookieParseResult result;

  // Reject oversized (>16 MiB) payloads and NUL-byte injection before parsing.
  if (netscape_text.size() > kMaxCookieInputBytes ||
      netscape_text.find('\0') != std::string::npos) {
    result.skipped_lines = 1;
    return result;
  }

  const std::string_view input(netscape_text);

  std::size_t pos = 0;
  while (pos < input.size()) {
    std::size_t nl = input.find('\n', pos);
    std::string_view line =
        (nl == std::string_view::npos) ? input.substr(pos)
                                       : input.substr(pos, nl - pos);
    pos = (nl == std::string_view::npos) ? input.size() : nl + 1;

    if (!line.empty() && line.back() == '\r') {
      line.remove_suffix(1);
    }

    if (IsBlankLine(line)) {
      continue;
    }

    if (line.starts_with(kHttpOnlyPrefix)) {
      line.remove_prefix(kHttpOnlyPrefix.size());
    } else {
      std::size_t first_non_ws = 0;
      while (first_non_ws < line.size() &&
             std::isspace(static_cast<unsigned char>(line[first_non_ws]))) {
        ++first_non_ws;
      }
      if (first_non_ws < line.size() && line[first_non_ws] == '#') {
        continue;
      }
    }

    std::array<std::string_view, 7> fields;
    if (!SplitSevenTabFields(line, fields)) {
      ++result.skipped_lines;
      continue;
    }

    const std::string_view domain = fields[0];
    const std::string_view include_subdomains_sv = fields[1];
    const std::string_view path = fields[2];
    const std::string_view secure_sv = fields[3];
    const std::string_view expires_sv = fields[4];
    const std::string_view name = fields[5];
    const std::string_view value = fields[6];

    bool include_subdomains = false;
    bool secure = false;
    int64_t expires = 0;

    if (domain.empty() || path.empty() || name.empty() ||
        !ParseBoolToken(include_subdomains_sv, include_subdomains) ||
        !ParseBoolToken(secure_sv, secure) ||
        !ParseInt64Token(expires_sv, expires)) {
      ++result.skipped_lines;
      continue;
    }

    NetscapeCookie cookie;
    cookie.domain = std::string(domain);
    cookie.include_subdomains = include_subdomains;
    cookie.path = std::string(path);
    cookie.secure = secure;
    cookie.expires = expires;
    cookie.name = std::string(name);
    cookie.value = std::string(value);
    result.cookies.push_back(std::move(cookie));
  }

  return result;
}

}  // namespace prismd
