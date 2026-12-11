// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Netscape HTTP Cookie File Parser

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace prismd {

// Maximum accepted Netscape cookie file payload size (16 MiB).
inline constexpr std::size_t kMaxCookieInputBytes = 16U * 1024U * 1024U;

struct NetscapeCookie {
  std::string domain;
  bool include_subdomains = false;
  std::string path;
  bool secure = false;
  int64_t expires = 0;
  std::string name;
  std::string value;
};

struct CookieParseResult {
  std::vector<NetscapeCookie> cookies;
  std::size_t skipped_lines = 0;
};

CookieParseResult ParseNetscapeCookies(const std::string& netscape_text);

}  // namespace prismd
