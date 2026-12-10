// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Bulk Proxy List Parser

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace prismd {

// Maximum accepted bulk proxy list payload size (1 MiB).
inline constexpr std::size_t kMaxBulkProxyInputBytes = 1U * 1024U * 1024U;

// Maximum accepted single proxy line length in bytes.
inline constexpr std::size_t kMaxBulkProxyLineBytes = 2048U;

// Maximum accepted parsed proxy entries per batch.
inline constexpr std::size_t kMaxBulkProxyEntries = 10000U;

// Maximum accepted proxy hostname length (RFC 1035 / RFC 1123).
inline constexpr std::size_t kMaxProxyHostnameBytes = 253U;

struct ParsedProxyEntry {
  std::string scheme;
  std::string host;
  uint16_t port = 0;
  std::string username;
  std::string password;
};

struct BulkProxyParseResult {
  std::vector<ParsedProxyEntry> entries;
  std::size_t skipped_lines = 0;
};

BulkProxyParseResult ParseBulkProxyList(const std::string& raw_text);

}  // namespace prismd
