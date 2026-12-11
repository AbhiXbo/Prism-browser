// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Export Planner

#include "profile_export_plan.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

constexpr std::uint64_t kBaseProfileMetadataBytes = 512ULL;
constexpr std::uint64_t kSnapshotEstimateBytes = 1024ULL;

bool IsControlByte(char c) noexcept {
  const unsigned char uc = static_cast<unsigned char>(c);
  return uc < 0x20U || uc == 0x7FU;
}

bool ContainsControlBytes(std::string_view s) noexcept {
  for (char c : s) {
    if (IsControlByte(c)) {
      return true;
    }
  }
  return false;
}

std::string StripControlBytes(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (!IsControlByte(c)) {
      out.push_back(c);
    }
  }
  return out;
}

std::uint64_t SaturatingAdd(std::uint64_t a, std::uint64_t b) noexcept {
  const std::uint64_t max_val = std::numeric_limits<std::uint64_t>::max();
  if (a > max_val - b) {
    return max_val;
  }
  return a + b;
}

std::uint64_t SaturatingMul(std::uint64_t a, std::uint64_t b) noexcept {
  if (a == 0 || b == 0) {
    return 0;
  }
  const std::uint64_t max_val = std::numeric_limits<std::uint64_t>::max();
  if (a > max_val / b) {
    return max_val;
  }
  return a * b;
}

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char c : s) {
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
      default: {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x20U || uc == 0x7FU) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(uc));
          out += buf;
        } else {
          out.push_back(c);
        }
        break;
      }
    }
  }
  return out;
}

}  // namespace

ProfileExportPlan BuildProfileExportPlan(
    const ProfileRecord& profile,
    const std::vector<SnapshotRecord>& snapshots,
    const std::vector<std::string>& tags,
    bool has_active_relay,
    bool include_snapshots) {
  bool had_control_bytes =
      ContainsControlBytes(profile.id) || ContainsControlBytes(profile.name) ||
      ContainsControlBytes(profile.anchor_id) ||
      ContainsControlBytes(profile.engine_flavor);

  const std::string profile_id = StripControlBytes(profile.id);
  const std::string profile_name = StripControlBytes(profile.name);
  const std::string anchor_id = StripControlBytes(profile.anchor_id);
  const std::string engine_flavor = StripControlBytes(profile.engine_flavor);

  ProfileExportPlan plan{};
  plan.profile_id = profile_id;
  plan.profile_name = profile_name;
  plan.anchor_id = anchor_id;
  plan.engine_flavor = engine_flavor;
  plan.include_snapshots = include_snapshots;
  plan.snapshot_count = include_snapshots ? snapshots.size() : 0;
  plan.tag_count = tags.size();
  plan.has_active_relay = has_active_relay;

  std::uint64_t estimated_bytes = kBaseProfileMetadataBytes;
  for (const auto& tag : tags) {
    if (ContainsControlBytes(tag)) {
      had_control_bytes = true;
      const std::string sanitized_tag = StripControlBytes(tag);
      estimated_bytes =
          SaturatingAdd(estimated_bytes, static_cast<std::uint64_t>(sanitized_tag.size()));
    } else {
      estimated_bytes =
          SaturatingAdd(estimated_bytes, static_cast<std::uint64_t>(tag.size()));
    }
  }
  if (include_snapshots) {
    const std::uint64_t snapshot_bytes = SaturatingMul(
        static_cast<std::uint64_t>(snapshots.size()), kSnapshotEstimateBytes);
    estimated_bytes = SaturatingAdd(estimated_bytes, snapshot_bytes);
  }
  plan.estimated_payload_bytes = estimated_bytes;

  if (profile.deleted) {
    plan.warnings.push_back("Profile is marked deleted.");
  }
  if (has_active_relay) {
    plan.warnings.push_back(
        "Active proxy relay credentials are excluded from encrypted profile bundles.");
  }
  if (!include_snapshots && !snapshots.empty()) {
    plan.warnings.push_back("Existing snapshots excluded by export options.");
  }
  if (profile_id.empty()) {
    plan.warnings.push_back("Profile ID is missing or empty.");
  }
  if (had_control_bytes) {
    plan.warnings.push_back(
        "Control bytes were stripped from profile export metadata.");
  }

  return plan;
}

std::string ProfileExportPlanToJson(const ProfileExportPlan& plan) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"profile_id\":\"" << JsonEscape(plan.profile_id)
      << "\",\"profile_name\":\"" << JsonEscape(plan.profile_name)
      << "\",\"anchor_id\":\"" << JsonEscape(plan.anchor_id)
      << "\",\"engine_flavor\":\"" << JsonEscape(plan.engine_flavor)
      << "\",\"include_snapshots\":" << (plan.include_snapshots ? "true" : "false")
      << ",\"snapshot_count\":" << plan.snapshot_count
      << ",\"tag_count\":" << plan.tag_count
      << ",\"has_active_relay\":" << (plan.has_active_relay ? "true" : "false")
      << ",\"estimated_payload_bytes\":" << plan.estimated_payload_bytes
      << ",\"encryption_cipher\":\"" << JsonEscape(plan.encryption_cipher)
      << "\",\"kdf\":\"" << JsonEscape(plan.kdf)
      << "\",\"warnings\":[";

  for (std::size_t i = 0; i < plan.warnings.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    out << "\"" << JsonEscape(plan.warnings[i]) << "\"";
  }
  out << "]}";
  return out.str();
}

}  // namespace prismd
