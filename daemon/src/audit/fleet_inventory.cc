// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Inventory Report Builder & JSON Serializer

#include "fleet_inventory.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool HasControlBytes(std::string_view value) noexcept {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::size_t SaturatingAdd(std::size_t lhs, std::size_t rhs) noexcept {
  const std::size_t max_val = std::numeric_limits<std::size_t>::max();
  if (rhs > max_val - lhs) {
    return max_val;
  }
  return lhs + rhs;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHex[] = "0123456789abcdef";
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

void AppendJsonBool(std::string& out, bool value) {
  out.append(value ? "true" : "false");
}

}  // namespace

FleetInventoryReport BuildFleetInventory(
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const ProfileMetaStore& meta_store,
    const std::vector<AnchorSummary>& anchors) {
  FleetInventoryReport report;
  report.total_anchors = anchors.size();

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    return report;
  }

  std::unordered_set<std::string_view> known_anchor_ids;
  known_anchor_ids.reserve(anchors.size());
  for (const AnchorSummary& anchor : anchors) {
    if (!anchor.anchor_id.empty() && !HasControlBytes(anchor.anchor_id)) {
      known_anchor_ids.insert(anchor.anchor_id);
    }
  }

  const std::vector<ProxyRelayInfo> active_relays = relays.ListRelays();
  std::unordered_set<std::string_view> active_relay_profile_ids;
  active_relay_profile_ids.reserve(active_relays.size());
  for (const ProxyRelayInfo& relay : active_relays) {
    if (!relay.profile_id.empty() && !HasControlBytes(relay.profile_id)) {
      active_relay_profile_ids.insert(relay.profile_id);
    }
  }

  report.items.reserve(profiles.size());

  for (const ProfileRecord& profile : profiles) {
    if (profile.deleted) {
      continue;
    }

    const bool safe_profile_id =
        !profile.id.empty() && !HasControlBytes(profile.id);
    const bool safe_anchor_id =
        !profile.anchor_id.empty() && !HasControlBytes(profile.anchor_id);

    FleetInventoryItem item;
    item.profile_id = profile.id;
    item.name = profile.name;
    item.anchor_id = profile.anchor_id;
    item.anchor_valid =
        safe_anchor_id &&
        known_anchor_ids.find(profile.anchor_id) != known_anchor_ids.end();
    item.engine_flavor = profile.engine_flavor;

    if (safe_profile_id) {
      if (const std::optional<ProfileMeta> meta = meta_store.GetMeta(profile.id);
          meta.has_value()) {
        item.group_name = meta->group_name;
      }

      item.snapshot_count = snapshots.ListSnapshots(profile.id).size();
      item.relay_active =
          active_relay_profile_ids.find(profile.id) !=
          active_relay_profile_ids.end();
    }

    report.total_active_profiles =
        SaturatingAdd(report.total_active_profiles, 1);
    report.total_snapshots =
        SaturatingAdd(report.total_snapshots, item.snapshot_count);
    if (item.relay_active) {
      report.total_active_relays =
          SaturatingAdd(report.total_active_relays, 1);
    }

    report.items.push_back(std::move(item));
  }

  std::sort(report.items.begin(), report.items.end(),
            [](const FleetInventoryItem& lhs, const FleetInventoryItem& rhs) {
              if (lhs.profile_id != rhs.profile_id) {
                return lhs.profile_id < rhs.profile_id;
              }
              if (lhs.name != rhs.name) {
                return lhs.name < rhs.name;
              }
              return lhs.anchor_id < rhs.anchor_id;
            });

  return report;
}

std::string FleetInventoryToJson(const FleetInventoryReport& report) {
  std::string out;
  constexpr std::size_t kBaseReserve = 160;
  constexpr std::size_t kPerItemReserve = 192;
  constexpr std::size_t kMaxReserve = 16U * 1024U * 1024U;
  if (report.items.size() <= (kMaxReserve - kBaseReserve) / kPerItemReserve) {
    out.reserve(kBaseReserve + report.items.size() * kPerItemReserve);
  } else {
    out.reserve(kMaxReserve);
  }

  out.append("{\"total_active_profiles\":");
  out.append(std::to_string(report.total_active_profiles));
  out.append(",\"total_snapshots\":");
  out.append(std::to_string(report.total_snapshots));
  out.append(",\"total_active_relays\":");
  out.append(std::to_string(report.total_active_relays));
  out.append(",\"total_anchors\":");
  out.append(std::to_string(report.total_anchors));
  out.append(",\"items\":[");

  for (std::size_t i = 0; i < report.items.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const FleetInventoryItem& item = report.items[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, item.profile_id);
    out.append(",\"name\":");
    AppendJsonEscaped(out, item.name);
    out.append(",\"anchor_id\":");
    AppendJsonEscaped(out, item.anchor_id);
    out.append(",\"anchor_valid\":");
    AppendJsonBool(out, item.anchor_valid);
    out.append(",\"engine_flavor\":");
    AppendJsonEscaped(out, item.engine_flavor);
    out.append(",\"group_name\":");
    AppendJsonEscaped(out, item.group_name);
    out.append(",\"snapshot_count\":");
    out.append(std::to_string(item.snapshot_count));
    out.append(",\"relay_active\":");
    AppendJsonBool(out, item.relay_active);
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
