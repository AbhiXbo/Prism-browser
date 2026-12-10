// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy Relay Health Evaluator

#include "relay_health.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool ContainsControlOrNul(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (ch == '\0' || uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool ContainsWhitespaceOrControl(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (ch == '\0' || uch <= 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool IsAsciiAlpha(char ch) {
  return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

bool IsAsciiDigit(char ch) {
  return ch >= '0' && ch <= '9';
}

bool IsValidIdentifier(std::string_view id) {
  return !id.empty() && id.size() <= kMaxRelayIdentifierLength &&
         !ContainsControlOrNul(id);
}

bool IsValidScheme(std::string_view scheme) {
  if (scheme.empty() || scheme.size() > kMaxRelaySchemeLength ||
      ContainsWhitespaceOrControl(scheme) || !IsAsciiAlpha(scheme.front())) {
    return false;
  }
  for (const char ch : scheme) {
    if (!IsAsciiAlpha(ch) && !IsAsciiDigit(ch) && ch != '+' && ch != '-' &&
        ch != '.') {
      return false;
    }
  }
  return true;
}

bool IsValidHost(std::string_view host) {
  if (host.empty() || host.size() > kMaxRelayHostnameLength ||
      ContainsWhitespaceOrControl(host)) {
    return false;
  }
  for (const char ch : host) {
    if (ch == '/' || ch == '?' || ch == '#' || ch == '@' || ch == '[' ||
        ch == ']') {
      return false;
    }
  }
  return true;
}

void SaturatingIncrement(std::size_t& value) {
  if (value < std::numeric_limits<std::size_t>::max()) {
    ++value;
  }
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count_a,
                               std::size_t per_a,
                               std::size_t count_b,
                               std::size_t per_b) {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_a > 0) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count_a > rem / per_a) ? rem : (count_a * per_a);
  }
  if (per_b > 0 && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count_b > rem / per_b) ? rem : (count_b * per_b);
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

std::string SanitizeIdentifierForIssue(std::string_view id) {
  std::string redacted = RedactEmbeddedCredentials(id);
  if (redacted.size() > kMaxRelayIdentifierLength) {
    redacted.resize(kMaxRelayIdentifierLength);
  }
  return redacted;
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

RelayHealthReport EvaluateRelayHealth(
    const std::vector<ProxyRelayInfo>& relays,
    const std::vector<ProfileRecord>& profiles) {
  RelayHealthReport report{};
  if (relays.empty()) {
    return report;
  }
  report.total_relays = relays.size();

  std::unordered_set<std::string_view> active_profile_ids;
  active_profile_ids.reserve(profiles.size());
  for (const ProfileRecord& profile : profiles) {
    if (!profile.deleted && IsValidIdentifier(profile.id)) {
      active_profile_ids.insert(profile.id);
    }
  }

  std::unordered_map<uint16_t, std::size_t> port_counts;
  port_counts.reserve(relays.size());
  for (const ProxyRelayInfo& relay : relays) {
    if (relay.local_port != 0) {
      SaturatingIncrement(port_counts[relay.local_port]);
    }
  }

  for (const ProxyRelayInfo& relay : relays) {
    const bool valid_profile_id = IsValidIdentifier(relay.profile_id);
    const std::string issue_profile_id =
        relay.profile_id.empty()
            ? std::string{}
            : SanitizeIdentifierForIssue(relay.profile_id);

    bool has_invalid_field = false;

    std::string scheme;
    if (relay.upstream_scheme.empty()) {
      scheme = "unknown";
    } else if (!IsValidScheme(relay.upstream_scheme)) {
      scheme = "invalid";
      has_invalid_field = true;
      report.issues.push_back(RelayHealthIssue{
          issue_profile_id,
          "INVALID_SCHEME",
          "Relay upstream_scheme contains invalid characters or exceeds "
          "maximum length.",
      });
    } else {
      scheme = ToLowerAscii(relay.upstream_scheme);
    }
    SaturatingIncrement(report.by_scheme[scheme]);

    if (relay.authenticated) {
      SaturatingIncrement(report.authenticated_relays);
    } else {
      SaturatingIncrement(report.unauthenticated_relays);
    }

    if (!relay.profile_id.empty() && !valid_profile_id) {
      has_invalid_field = true;
      report.issues.push_back(RelayHealthIssue{
          issue_profile_id,
          "INVALID_PROFILE_ID",
          "Relay profile_id contains control characters, NUL bytes, or exceeds "
          "maximum length.",
      });
    }

    if (!relay.upstream_host.empty() && !IsValidHost(relay.upstream_host)) {
      has_invalid_field = true;
      report.issues.push_back(RelayHealthIssue{
          issue_profile_id,
          "INVALID_UPSTREAM_HOST",
          "Relay upstream_host contains invalid characters, embedded "
          "credentials, or exceeds maximum length.",
      });
    }

    if (!relay.local_host.empty() && !IsValidHost(relay.local_host)) {
      has_invalid_field = true;
      report.issues.push_back(RelayHealthIssue{
          issue_profile_id,
          "INVALID_LOCAL_HOST",
          "Relay local_host contains invalid characters or exceeds maximum "
          "length.",
      });
    }

    const bool is_orphaned =
        !valid_profile_id ||
        active_profile_ids.find(relay.profile_id) == active_profile_ids.end();
    if (is_orphaned) {
      SaturatingIncrement(report.orphaned_relays);
      report.issues.push_back(RelayHealthIssue{
          issue_profile_id,
          "ORPHANED_RELAY",
          "Relay references missing or deleted profile.",
      });
    }

    const bool has_port_conflict =
        relay.local_port != 0 && port_counts[relay.local_port] > 1;
    if (has_port_conflict) {
      SaturatingIncrement(report.port_conflicts);
      report.issues.push_back(RelayHealthIssue{
          issue_profile_id,
          "PORT_CONFLICT",
          "Local port " + std::to_string(relay.local_port) +
              " is shared by " +
              std::to_string(port_counts[relay.local_port]) + " relays.",
      });
    }

    if (!is_orphaned && !has_port_conflict && !has_invalid_field) {
      SaturatingIncrement(report.healthy_relays);
    }
  }

  std::sort(report.issues.begin(), report.issues.end(),
            [](const RelayHealthIssue& a, const RelayHealthIssue& b) {
              return std::tie(a.profile_id, a.code, a.detail) <
                     std::tie(b.profile_id, b.code, b.detail);
            });

  report.status = (report.orphaned_relays == 0 && report.port_conflicts == 0 &&
                   report.issues.empty())
                      ? "healthy"
                      : "degraded";
  return report;
}

std::string RelayHealthToJson(const RelayHealthReport& report) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, report.by_scheme.size(), 32U,
                                 report.issues.size(), 128U));

  out.append("{\"status\":");
  AppendJsonEscaped(out, RedactEmbeddedCredentials(report.status));
  out.append(",\"total_relays\":");
  out.append(std::to_string(report.total_relays));
  out.append(",\"healthy_relays\":");
  out.append(std::to_string(report.healthy_relays));
  out.append(",\"orphaned_relays\":");
  out.append(std::to_string(report.orphaned_relays));
  out.append(",\"authenticated_relays\":");
  out.append(std::to_string(report.authenticated_relays));
  out.append(",\"unauthenticated_relays\":");
  out.append(std::to_string(report.unauthenticated_relays));
  out.append(",\"port_conflicts\":");
  out.append(std::to_string(report.port_conflicts));
  out.append(",\"by_scheme\":{");

  bool first_scheme = true;
  for (const auto& [scheme, count] : report.by_scheme) {
    if (!first_scheme) {
      out.push_back(',');
    }
    first_scheme = false;
    AppendJsonEscaped(out, RedactEmbeddedCredentials(scheme));
    out.push_back(':');
    out.append(std::to_string(count));
  }

  out.append("},\"issues\":[");
  for (std::size_t i = 0; i < report.issues.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const RelayHealthIssue& issue = report.issues[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, RedactEmbeddedCredentials(issue.profile_id));
    out.append(",\"code\":");
    AppendJsonEscaped(out, RedactEmbeddedCredentials(issue.code));
    out.append(",\"detail\":");
    AppendJsonEscaped(out, RedactEmbeddedCredentials(issue.detail));
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
