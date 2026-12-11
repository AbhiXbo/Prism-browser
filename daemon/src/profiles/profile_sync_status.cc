// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Profile Sync Readiness Status Aggregator

#include "profile_sync_status.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kRecentAuditWindow = 100;

bool IsControlByte(unsigned char uch) noexcept {
  return uch < 0x20U || uch == 0x7FU;
}

bool HasControlBytes(std::string_view value) noexcept {
  for (const char ch : value) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::string SanitizeControlBytes(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (!IsControlByte(uch)) {
      clean.push_back(ch);
    }
  }
  return clean;
}

double SanitizePercentage(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double clamped = std::clamp(value, 0.0, 100.0);
  return (clamped == 0.0) ? 0.0 : clamped;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  out.push_back('"');
  for (const char ch : value) {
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
        if (IsControlByte(uch)) {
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

void AppendJsonDouble(std::string& out, double value) {
  const double safe_value = SanitizePercentage(value);
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  out.append(oss.str());
}

void AppendJsonBool(std::string& out, bool value) {
  out.append(value ? "true" : "false");
}

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch >= 'A' && uch <= 'Z') {
      out.push_back(static_cast<char>(uch - 'A' + 'a'));
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

bool IsSyncAuditEvent(std::string_view event_name) {
  if (event_name.empty() || HasControlBytes(event_name)) {
    return false;
  }
  const std::string lower = ToLowerAscii(event_name);
  return lower.find("sync") != std::string::npos ||
         lower.find("snapshot") != std::string::npos ||
         lower.find("export") != std::string::npos ||
         lower.find("import") != std::string::npos ||
         lower.find("backup") != std::string::npos;
}

}  // namespace

FleetSyncStatus BuildFleetSyncStatus(const ProfileStore& store,
                                     const SnapshotStore& snapshots,
                                     const AuditLedger& ledger) {
  FleetSyncStatus status{};

  const std::vector<ProfileRecord> all_profiles = store.ListProfiles();
  if (!all_profiles.empty()) {
    status.profiles.reserve(all_profiles.size());

    for (const ProfileRecord& p : all_profiles) {
      if (p.deleted) {
        continue;
      }

      const std::string clean_id = SanitizeControlBytes(p.id);
      if (clean_id.empty()) {
        continue;
      }

      const std::vector<SnapshotRecord> profile_snapshots =
          HasControlBytes(p.id) ? std::vector<SnapshotRecord>{}
                                : snapshots.ListSnapshots(clean_id);

      ProfileSyncStatusEntry entry{};
      entry.profile_id = clean_id;
      entry.name = SanitizeControlBytes(p.name);
      entry.snapshot_count = profile_snapshots.size();
      entry.has_snapshot = entry.snapshot_count > 0;
      entry.has_proxy = false;

      const std::string clean_anchor_id = SanitizeControlBytes(p.anchor_id);
      if (!entry.has_snapshot) {
        entry.sync_ready = false;
        entry.reason = "needs_snapshot";
        ++status.needs_snapshot_count;
      } else if (clean_anchor_id.empty() || HasControlBytes(p.anchor_id)) {
        entry.sync_ready = false;
        entry.reason = "missing_anchor";
      } else {
        entry.sync_ready = true;
        entry.reason = "ready";
        ++status.sync_ready_count;
      }

      status.total_snapshots += entry.snapshot_count;
      status.profiles.push_back(std::move(entry));
    }

    std::sort(status.profiles.begin(), status.profiles.end(),
              [](const ProfileSyncStatusEntry& a,
                 const ProfileSyncStatusEntry& b) {
                return a.profile_id < b.profile_id;
              });
  }

  status.total_profiles = status.profiles.size();
  status.sync_readiness_pct =
      (status.total_profiles == 0)
          ? 0.0
          : SanitizePercentage(100.0 *
                               static_cast<double>(status.sync_ready_count) /
                               static_cast<double>(status.total_profiles));

  const std::vector<AuditEntry> recent_entries =
      ledger.Tail(kRecentAuditWindow);
  for (const AuditEntry& entry : recent_entries) {
    if (IsSyncAuditEvent(entry.event)) {
      ++status.recent_sync_audit_events;
    }
  }

  return status;
}

std::string FleetSyncStatusToJson(const FleetSyncStatus& status) {
  std::string out;
  out.reserve(256 + status.profiles.size() * 160);

  out.append("{\"total_profiles\":");
  out.append(std::to_string(status.total_profiles));
  out.append(",\"sync_ready_count\":");
  out.append(std::to_string(status.sync_ready_count));
  out.append(",\"needs_snapshot_count\":");
  out.append(std::to_string(status.needs_snapshot_count));
  out.append(",\"total_snapshots\":");
  out.append(std::to_string(status.total_snapshots));
  out.append(",\"recent_sync_audit_events\":");
  out.append(std::to_string(status.recent_sync_audit_events));
  out.append(",\"sync_readiness_pct\":");
  AppendJsonDouble(out, status.sync_readiness_pct);
  out.append(",\"profiles\":[");

  for (std::size_t i = 0; i < status.profiles.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const ProfileSyncStatusEntry& entry = status.profiles[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, entry.profile_id);
    out.append(",\"name\":");
    AppendJsonEscaped(out, entry.name);
    out.append(",\"snapshot_count\":");
    out.append(std::to_string(entry.snapshot_count));
    out.append(",\"has_snapshot\":");
    AppendJsonBool(out, entry.has_snapshot);
    out.append(",\"has_proxy\":");
    AppendJsonBool(out, entry.has_proxy);
    out.append(",\"sync_ready\":");
    AppendJsonBool(out, entry.sync_ready);
    out.append(",\"reason\":");
    AppendJsonEscaped(out, entry.reason);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
