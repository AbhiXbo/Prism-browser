// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Audit Digest & Chain Integrity Summary

#include "fleet_audit_digest.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxFleetAuditEntries = 100000;
constexpr std::size_t kMaxFleetProfiles = 100000;
constexpr std::size_t kMaxLatestHashBytes = 4096;
constexpr double kMaxJsonAvgValue = 1e12;

bool IsAsciiWhitespace(char ch) {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\v' ||
         ch == '\f';
}

bool IsTokenDelimiter(char ch) {
  return IsAsciiWhitespace(ch) || ch == ';' || ch == ',' || ch == '|';
}

bool IsProfileIdChar(char ch) {
  const unsigned char uch = static_cast<unsigned char>(ch);
  return std::isalnum(uch) != 0 || ch == '_';
}

std::string_view TrimAscii(std::string_view value) {
  std::size_t begin = 0;
  std::size_t end = value.size();
  while (begin < end && IsAsciiWhitespace(value[begin])) {
    ++begin;
  }
  while (end > begin && IsAsciiWhitespace(value[end - 1])) {
    --end;
  }
  return value.substr(begin, end - begin);
}

std::string ExtractAction(const AuditEntry& entry) {
  const std::string_view event = TrimAscii(entry.event);
  if (event.empty()) {
    return "unknown";
  }
  return std::string(event);
}

bool ContainsProfileId(std::string_view detail, std::string_view profile_id) {
  if (profile_id.empty() || detail.size() < profile_id.size()) {
    return false;
  }

  std::size_t pos = 0;
  while (pos <= detail.size() - profile_id.size()) {
    const std::size_t found = detail.find(profile_id, pos);
    if (found == std::string_view::npos) {
      return false;
    }

    const bool left_ok =
        (found == 0) ||
        (!IsProfileIdChar(detail[found - 1]) && detail[found - 1] != '-');

    const std::size_t after = found + profile_id.size();
    bool right_ok = false;
    if (after == detail.size()) {
      right_ok = true;
    } else if (detail[after] == '-') {
      // Allow "->" separator used by profile.clone entries (e.g., "p1->p2").
      right_ok = (after + 1 < detail.size() && detail[after + 1] == '>');
    } else {
      right_ok = !IsProfileIdChar(detail[after]);
    }

    if (left_ok && right_ok) {
      return true;
    }
    pos = found + 1;
  }

  return false;
}

void ExtractExplicitProfileIds(std::string_view detail,
                               std::set<std::string>& out_ids) {
  constexpr std::string_view kProfileKey = "profile_id=";
  std::size_t pos = 0;
  while (pos < detail.size()) {
    const std::size_t found = detail.find(kProfileKey, pos);
    if (found == std::string_view::npos) {
      break;
    }
    const bool valid_boundary =
        (found == 0) || IsTokenDelimiter(detail[found - 1]);
    if (valid_boundary) {
      const std::size_t value_start = found + kProfileKey.size();
      std::size_t value_end = value_start;
      while (value_end < detail.size() &&
             !IsTokenDelimiter(detail[value_end])) {
        ++value_end;
      }
      const std::string_view token =
          TrimAscii(detail.substr(value_start, value_end - value_start));
      if (!token.empty()) {
        out_ids.emplace(token);
      }
    }
    pos = found + kProfileKey.size();
  }
}

void AppendJsonEscaped(std::string& out, std::string_view value,
                       std::size_t max_bytes) {
  static constexpr char kHexDigits[] = "0123456789abcdef";

  const std::string_view bounded =
      value.size() > max_bytes ? value.substr(0, max_bytes) : value;
  out.push_back('"');
  for (const char ch : bounded) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (uch) {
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
          out.push_back(kHexDigits[(uch >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

std::string FormatFixedDouble(double value) {
  double safe_value = std::isfinite(value) ? value : 0.0;
  if (safe_value <= 0.0) {
    safe_value = 0.0;
  } else if (safe_value > kMaxJsonAvgValue) {
    safe_value = kMaxJsonAvgValue;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  std::string formatted = oss.str();
  if (formatted == "-0.00") {
    return "0.00";
  }
  return formatted;
}

}  // namespace

FleetAuditDigest BuildFleetAuditDigest(const AuditLedger& ledger,
                                       const ProfileStore& store) {
  FleetAuditDigest digest{};
  const std::vector<AuditEntry> entries = ledger.Tail(kMaxFleetAuditEntries);
  const std::vector<ProfileRecord> profiles = store.ListProfiles();

  const std::size_t entry_count =
      std::min(entries.size(), kMaxFleetAuditEntries);
  const std::size_t profile_count =
      std::min(profiles.size(), kMaxFleetProfiles);

  digest.total_events = entry_count;
  digest.chain_valid = ledger.VerifyChain();
  if (entry_count == 0) {
    return digest;
  }

  digest.latest_hash = entries[entry_count - 1].hash;

  std::set<std::string> unique_actions;
  std::set<std::string> referenced_profiles;

  for (std::size_t i = 0; i < entry_count; ++i) {
    const AuditEntry& entry = entries[i];
    unique_actions.insert(ExtractAction(entry));
    ExtractExplicitProfileIds(entry.detail, referenced_profiles);
    for (std::size_t j = 0; j < profile_count; ++j) {
      const ProfileRecord& profile = profiles[j];
      if (!profile.id.empty() && ContainsProfileId(entry.detail, profile.id)) {
        referenced_profiles.insert(profile.id);
      }
    }
  }

  digest.unique_actions = unique_actions.size();
  digest.unique_profiles_referenced = referenced_profiles.size();

  double avg = 0.0;
  if (profile_count > 0) {
    avg = static_cast<double>(digest.total_events) /
          static_cast<double>(profile_count);
  } else if (digest.unique_profiles_referenced > 0) {
    avg = static_cast<double>(digest.total_events) /
          static_cast<double>(digest.unique_profiles_referenced);
  }
  digest.events_per_profile_avg = std::isfinite(avg) ? avg : 0.0;

  return digest;
}

std::string FleetAuditDigestToJson(const FleetAuditDigest& digest) {
  constexpr std::size_t kBaseJsonReserve = 256;
  const std::size_t bounded_hash_len =
      std::min(digest.latest_hash.size(), kMaxLatestHashBytes);

  std::string out;
  out.reserve(kBaseJsonReserve + bounded_hash_len);

  out.append("{\"total_events\":");
  out.append(std::to_string(digest.total_events));
  out.append(",\"chain_valid\":");
  out.append(digest.chain_valid ? "true" : "false");
  out.append(",\"latest_hash\":");
  AppendJsonEscaped(out, digest.latest_hash, kMaxLatestHashBytes);
  out.append(",\"unique_actions\":");
  out.append(std::to_string(digest.unique_actions));
  out.append(",\"unique_profiles_referenced\":");
  out.append(std::to_string(digest.unique_profiles_referenced));
  out.append(",\"events_per_profile_avg\":");
  out.append(FormatFixedDouble(digest.events_per_profile_avg));
  out.push_back('}');

  return out;
}

}  // namespace prismd
