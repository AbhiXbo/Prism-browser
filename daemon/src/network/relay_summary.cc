// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Relay Summary Aggregator

#include "relay_summary.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

void SaturatingIncrement(std::size_t& value) {
  if (value < std::numeric_limits<std::size_t>::max()) {
    ++value;
  }
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_item > 0 && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count > rem / per_item) ? rem : (count * per_item);
  }
  return total;
}

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    if (ch >= 'A' && ch <= 'Z') {
      out.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

bool IsAuthorityTerminator(char ch) {
  const unsigned char uch = static_cast<unsigned char>(ch);
  return uch <= 0x20U || uch == 0x7FU || ch == '/' || ch == '?' || ch == '#' ||
         ch == '"' || ch == '\'' || ch == ',' || ch == ')' || ch == '>' ||
         ch == '}' || ch == ';';
}

std::string RedactEmbeddedCredentials(std::string_view text) {
  if (text.find("://") == std::string_view::npos ||
      text.find('@') == std::string_view::npos) {
    return std::string(text);
  }

  std::string out;
  out.reserve(text.size());
  std::size_t cursor = 0;
  while (cursor < text.size()) {
    const std::size_t sep = text.find("://", cursor);
    if (sep == std::string_view::npos) {
      out.append(text.substr(cursor));
      break;
    }
    const std::size_t auth_start = sep + 3;
    out.append(text.substr(cursor, auth_start - cursor));

    std::size_t auth_end = auth_start;
    while (auth_end < text.size() && !IsAuthorityTerminator(text[auth_end])) {
      ++auth_end;
    }

    const std::string_view authority =
        text.substr(auth_start, auth_end - auth_start);
    const std::size_t at_pos = authority.rfind('@');
    if (at_pos != std::string_view::npos) {
      out.append(authority.substr(at_pos + 1));
    } else {
      out.append(authority);
    }
    cursor = auth_end;
  }
  return out;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHex[] = "0123456789abcdef";
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (ch) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (uch < 0x20U || uch == 0x7FU) {
          out.append("\\u00");
          out.push_back(kHex[(uch >> 4U) & 0x0FU]);
          out.push_back(kHex[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

}  // namespace

RelaySummary SummarizeRelays(const ProxyRelayManager& relays) {
  RelaySummary summary{};
  const std::vector<ProxyRelayInfo> active = relays.ListRelays();
  if (active.empty()) {
    return summary;
  }

  summary.total_active = active.size();
  summary.profile_ids.reserve(active.size());

  for (const auto& relay : active) {
    if (ToLowerAscii(relay.upstream_scheme) == "socks5") {
      SaturatingIncrement(summary.socks5_count);
    } else {
      SaturatingIncrement(summary.http_count);
    }
    summary.profile_ids.push_back(relay.profile_id);
  }

  std::sort(summary.profile_ids.begin(), summary.profile_ids.end());
  return summary;
}

std::string RelaySummaryToJson(const RelaySummary& summary) {
  std::string out;
  out.reserve(ComputeSafeReserve(96U, summary.profile_ids.size(), 32U));

  out.append("{\"total_active\":");
  out.append(std::to_string(summary.total_active));
  out.append(",\"http_count\":");
  out.append(std::to_string(summary.http_count));
  out.append(",\"socks5_count\":");
  out.append(std::to_string(summary.socks5_count));
  out.append(",\"profile_ids\":[");

  for (std::size_t i = 0; i < summary.profile_ids.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    AppendJsonEscaped(out, RedactEmbeddedCredentials(summary.profile_ids[i]));
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
