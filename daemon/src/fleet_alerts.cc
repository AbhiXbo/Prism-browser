// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Alerts Evaluator

#include "fleet_alerts.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxFleetAlerts = 1000;
constexpr std::size_t kMaxAnchorMessageBytes = 256;
constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool HasControlBytes(std::string_view sv) {
  for (const char ch : sv) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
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

void AppendJsonEscaped(std::string& out, std::string_view value) {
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
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uch));
          out.append(buf);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

void AddAlert(FleetAlertsReport& report,
              std::string severity,
              std::string code,
              std::string message,
              std::string profile_id) {
  if (severity == "critical") {
    ++report.critical_count;
  } else if (severity == "warning") {
    ++report.warning_count;
  } else if (severity == "info") {
    ++report.info_count;
  }
  if (report.alerts.size() < kMaxFleetAlerts) {
    report.alerts.push_back(FleetAlertItem{
        std::move(severity),
        std::move(code),
        std::move(message),
        std::move(profile_id),
    });
  }
}

}  // namespace

FleetAlertsReport EvaluateFleetAlerts(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const AuditLedger& ledger,
    const std::vector<AnchorSummary>& anchors) {
  FleetAlertsReport report;

  if (!ledger.VerifyChain()) {
    AddAlert(report,
             "critical",
             "AUDIT_CHAIN_BROKEN",
             "Audit ledger hash chain verification failed.",
             "");
  }

  std::unordered_set<std::string_view> valid_anchor_ids;
  if (!anchors.empty()) {
    valid_anchor_ids.reserve(anchors.size());
    for (const AnchorSummary& anchor : anchors) {
      if (!anchor.anchor_id.empty() && !HasControlBytes(anchor.anchor_id)) {
        valid_anchor_ids.insert(anchor.anchor_id);
      }
    }
  }

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  std::unordered_set<std::string_view> active_profile_ids;
  if (!profiles.empty()) {
    active_profile_ids.reserve(profiles.size());
    for (const ProfileRecord& profile : profiles) {
      if (profile.deleted) {
        continue;
      }
      if (!profile.id.empty() && !HasControlBytes(profile.id)) {
        active_profile_ids.insert(profile.id);
      }

      if (profile.anchor_id.empty() || HasControlBytes(profile.anchor_id) ||
          valid_anchor_ids.find(profile.anchor_id) == valid_anchor_ids.end()) {
        const std::string_view anchor_view =
            profile.anchor_id.size() > kMaxAnchorMessageBytes
                ? std::string_view(profile.anchor_id)
                      .substr(0, kMaxAnchorMessageBytes)
                : std::string_view(profile.anchor_id);
        std::string msg = "Profile references an unknown hardware anchor: ";
        msg.append(anchor_view);
        AddAlert(report,
                 "warning",
                 "UNKNOWN_ANCHOR",
                 std::move(msg),
                 profile.id);
      }

      if (profile.id.empty() || HasControlBytes(profile.id) ||
          snapshots.ListSnapshots(profile.id).empty()) {
        AddAlert(report,
                 "info",
                 "NO_SNAPSHOTS",
                 "Active profile has no recorded snapshots.",
                 profile.id);
      }
    }
  }

  const std::vector<ProxyRelayInfo> active_relays = relays.ListRelays();
  for (const ProxyRelayInfo& relay : active_relays) {
    if (relay.profile_id.empty() || HasControlBytes(relay.profile_id) ||
        active_profile_ids.find(relay.profile_id) == active_profile_ids.end()) {
      AddAlert(report,
               "warning",
               "ORPHANED_RELAY",
               "Active proxy relay is bound to a missing or deleted profile.",
               relay.profile_id);
    }
  }

  report.total_alerts =
      report.critical_count + report.warning_count + report.info_count;
  report.status = (report.critical_count > 0)
                      ? "critical"
                      : ((report.warning_count > 0) ? "warning" : "ok");

  return report;
}

std::string FleetAlertsToJson(const FleetAlertsReport& report) {
  std::string out;
  out.reserve(ComputeSafeReserve(192U, report.alerts.size(), 128U));

  out.append("{\"status\":");
  AppendJsonEscaped(out, report.status);
  out.append(",\"total_alerts\":");
  out.append(std::to_string(report.total_alerts));
  out.append(",\"critical_count\":");
  out.append(std::to_string(report.critical_count));
  out.append(",\"warning_count\":");
  out.append(std::to_string(report.warning_count));
  out.append(",\"info_count\":");
  out.append(std::to_string(report.info_count));
  out.append(",\"alerts\":[");

  for (std::size_t i = 0; i < report.alerts.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const FleetAlertItem& item = report.alerts[i];
    out.append("{\"severity\":");
    AppendJsonEscaped(out, item.severity);
    out.append(",\"code\":");
    AppendJsonEscaped(out, item.code);
    out.append(",\"message\":");
    AppendJsonEscaped(out, item.message);
    out.append(",\"profile_id\":");
    AppendJsonEscaped(out, item.profile_id);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
