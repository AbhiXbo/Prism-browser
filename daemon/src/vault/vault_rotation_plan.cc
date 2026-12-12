// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Zero-Downtime Vault Key Rotation Planner

#include "vault_rotation_plan.h"

#include <cstdio>
#include <locale>
#include <sstream>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char raw_c : s) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (c < 0x20) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
          out += buf;
        } else {
          out.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  return out;
}

}  // namespace

VaultRotationPlan BuildVaultRotationPlan(const ProfileStore& store,
                                         const SnapshotStore& snapshots) {
  VaultRotationPlan plan;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  plan.total_profiles = profiles.size();

  std::size_t snapshot_count = 0;
  for (const auto& profile : profiles) {
    snapshot_count += snapshots.ListSnapshots(profile.id).size();
  }
  plan.total_snapshots = snapshot_count;

  const std::size_t total_items = plan.total_profiles + plan.total_snapshots;
  const std::size_t batch_size =
      plan.recommended_batch_size == 0 ? 1 : plan.recommended_batch_size;
  plan.estimated_batches =
      total_items == 0 ? 0 : ((total_items - 1) / batch_size) + 1;

  plan.zero_downtime_supported = true;
  return plan;
}

std::string VaultRotationPlanToJson(const VaultRotationPlan& plan) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"active_cipher\":\"" << JsonEscape(plan.active_cipher)
      << "\",\"active_kdf\":\"" << JsonEscape(plan.active_kdf)
      << "\",\"zero_downtime_supported\":"
      << (plan.zero_downtime_supported ? "true" : "false")
      << ",\"total_profiles\":" << plan.total_profiles
      << ",\"total_snapshots\":" << plan.total_snapshots
      << ",\"recommended_batch_size\":" << plan.recommended_batch_size
      << ",\"estimated_batches\":" << plan.estimated_batches << "}";
  return out.str();
}

}  // namespace prismd
