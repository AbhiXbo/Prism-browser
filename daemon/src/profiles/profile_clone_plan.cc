// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Clone Planner

#include "profile_clone_plan.h"

#include <algorithm>
#include <cstdio>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMinCloneCount = 1;
constexpr std::size_t kMaxCloneCount = 20;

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

ProfileClonePlan BuildProfileClonePlan(
    const ProfileRecord& source,
    const std::vector<ProfileRecord>& existing_profiles,
    const std::vector<AnchorSummary>& anchors,
    std::size_t count) {
  const bool source_had_control_bytes =
      ContainsControlBytes(source.id) || ContainsControlBytes(source.name) ||
      ContainsControlBytes(source.anchor_id) ||
      ContainsControlBytes(source.engine_flavor);

  const std::string source_id = StripControlBytes(source.id);
  const std::string source_name = StripControlBytes(source.name);
  const std::string source_anchor_id = StripControlBytes(source.anchor_id);
  const std::string source_engine_flavor = StripControlBytes(source.engine_flavor);

  ProfileClonePlan plan{};
  plan.source_profile_id = source_id;
  plan.source_name = source_name;
  plan.source_anchor_id = source_anchor_id;
  plan.requested_count = count;
  plan.clamped_count = std::clamp(count, kMinCloneCount, kMaxCloneCount);

  if (count != plan.clamped_count) {
    plan.warnings.push_back(
        "Requested clone count was clamped to the supported range [1, 20].");
  }
  if (source_id.empty()) {
    plan.warnings.push_back("Source profile ID is missing or empty.");
  }
  if (source_had_control_bytes) {
    plan.warnings.push_back(
        "Control bytes were stripped from source profile metadata.");
  }
  if (existing_profiles.empty()) {
    plan.warnings.push_back(
        "Existing profile store is empty; clone collision checks are limited to the source profile.");
  }

  // Look up source OS family from the anchor catalog.
  bool source_anchor_found = false;
  if (!source_anchor_id.empty()) {
    for (const auto& anchor : anchors) {
      const std::string anchor_id = StripControlBytes(anchor.anchor_id);
      if (anchor_id == source_anchor_id) {
        plan.source_os_family = StripControlBytes(anchor.os_family);
        source_anchor_found = true;
        break;
      }
    }
  }
  if (!source_anchor_found) {
    plan.warnings.push_back("Source profile anchor not found in catalog.");
  }

  // Collect names and anchors currently used by active profiles.
  std::unordered_set<std::string> used_names;
  std::unordered_set<std::string> used_anchors;
  used_names.reserve(existing_profiles.size() + plan.clamped_count + 1);
  used_anchors.reserve(existing_profiles.size() + 1);

  for (const auto& profile : existing_profiles) {
    if (profile.deleted) {
      continue;
    }
    const std::string existing_id = StripControlBytes(profile.id);
    if (existing_id.empty()) {
      continue;
    }
    const std::string existing_name = StripControlBytes(profile.name);
    const std::string existing_anchor = StripControlBytes(profile.anchor_id);
    if (!existing_name.empty()) {
      used_names.insert(existing_name);
    }
    if (!existing_anchor.empty()) {
      used_anchors.insert(existing_anchor);
    }
  }
  if (!source_name.empty()) {
    used_names.insert(source_name);
  }
  if (!source_anchor_id.empty()) {
    used_anchors.insert(source_anchor_id);
  }

  // Partition unique same-OS anchors into unused first, then used (with source last).
  std::vector<std::string> unused_same_os;
  std::vector<std::string> used_same_os;
  bool source_in_same_os = false;

  if (!plan.source_os_family.empty()) {
    std::unordered_set<std::string> seen_anchors;
    seen_anchors.reserve(anchors.size());
    for (const auto& anchor : anchors) {
      const std::string anchor_id = StripControlBytes(anchor.anchor_id);
      const std::string os_family = StripControlBytes(anchor.os_family);
      if (anchor_id.empty() || os_family != plan.source_os_family) {
        continue;
      }
      if (!seen_anchors.insert(anchor_id).second) {
        continue;
      }
      if (anchor_id == source_anchor_id) {
        source_in_same_os = true;
      } else if (!used_anchors.contains(anchor_id)) {
        unused_same_os.push_back(anchor_id);
      } else {
        used_same_os.push_back(anchor_id);
      }
    }
    std::sort(unused_same_os.begin(), unused_same_os.end());
    std::sort(used_same_os.begin(), used_same_os.end());
  }

  std::vector<std::string> candidate_anchors;
  candidate_anchors.reserve(
      unused_same_os.size() + used_same_os.size() + (source_in_same_os ? 1U : 0U));
  candidate_anchors.insert(
      candidate_anchors.end(), unused_same_os.begin(), unused_same_os.end());
  candidate_anchors.insert(
      candidate_anchors.end(), used_same_os.begin(), used_same_os.end());
  if (source_in_same_os) {
    candidate_anchors.push_back(source_anchor_id);
  }

  const std::string base_name = source_name.empty() ? "Profile" : source_name;
  const std::string engine_flavor =
      source_engine_flavor.empty() ? "chromium" : source_engine_flavor;

  plan.slots.reserve(plan.clamped_count);
  std::size_t name_suffix = 1;
  bool cycled_same_os = false;
  bool fell_back_to_source = false;

  for (std::size_t i = 0; i < plan.clamped_count; ++i) {
    std::string suggested_name;
    for (;;) {
      suggested_name = base_name + " Clone " + std::to_string(name_suffix);
      ++name_suffix;
      if (!used_names.contains(suggested_name)) {
        used_names.insert(suggested_name);
        break;
      }
    }

    std::string recommended_anchor_id;
    if (!candidate_anchors.empty()) {
      if (i >= candidate_anchors.size()) {
        cycled_same_os = true;
      }
      recommended_anchor_id = candidate_anchors[i % candidate_anchors.size()];
    } else {
      fell_back_to_source = true;
      recommended_anchor_id = source_anchor_id;
    }

    CloneSlotPlan slot{};
    slot.index = i;
    slot.suggested_name = std::move(suggested_name);
    slot.recommended_anchor_id = std::move(recommended_anchor_id);
    slot.engine_flavor = engine_flavor;
    plan.slots.push_back(std::move(slot));
  }

  if (fell_back_to_source) {
    plan.warnings.push_back(
        "No same-OS anchors available in catalog; falling back to source profile anchor.");
  } else if (cycled_same_os) {
    plan.warnings.push_back(
        "Insufficient distinct same-OS anchors in catalog; cycling available same-OS anchors.");
  } else if (plan.clamped_count > unused_same_os.size()) {
    plan.warnings.push_back(
        "Insufficient unused same-OS anchors; reusing anchors already assigned to active profiles.");
  }

  return plan;
}

std::string ProfileClonePlanToJson(const ProfileClonePlan& plan) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"source_profile_id\":\"" << JsonEscape(plan.source_profile_id)
      << "\",\"source_name\":\"" << JsonEscape(plan.source_name)
      << "\",\"source_anchor_id\":\"" << JsonEscape(plan.source_anchor_id)
      << "\",\"source_os_family\":\"" << JsonEscape(plan.source_os_family)
      << "\",\"requested_count\":" << plan.requested_count
      << ",\"clamped_count\":" << plan.clamped_count
      << ",\"slots\":[";

  for (std::size_t i = 0; i < plan.slots.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& slot = plan.slots[i];
    out << "{\"index\":" << slot.index
        << ",\"suggested_name\":\"" << JsonEscape(slot.suggested_name)
        << "\",\"recommended_anchor_id\":\"" << JsonEscape(slot.recommended_anchor_id)
        << "\",\"engine_flavor\":\"" << JsonEscape(slot.engine_flavor)
        << "\"}";
  }

  out << "],\"warnings\":[";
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
