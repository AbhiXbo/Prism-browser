// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v18.0.0 (Wave 15) — Module #34: WebNFC / WebSerial / WebMIDI / WebXR Bus Isolation Guard

#include "prism_nfc_serial_midi_guard.h"

#include <algorithm>

namespace prism::hardware_bus {

namespace {

constexpr std::size_t kBusSurfaceCount = 4U;

std::size_t SurfaceIndex(BusSurface s) noexcept {
  return static_cast<std::size_t>(s);
}

bool IsValidPolicyMode(BusPolicyMode mode) noexcept {
  return mode == BusPolicyMode::kBlockAll ||
         mode == BusPolicyMode::kVirtualizeEmpty ||
         mode == BusPolicyMode::kAllowlistedOnly;
}

BusPolicyMode SanitizePolicyMode(BusPolicyMode mode) noexcept {
  return IsValidPolicyMode(mode) ? mode : BusPolicyMode::kBlockAll;
}

std::string NormalizeOrigin(std::string_view origin) {
  std::string out;
  out.reserve(origin.size());
  for (char c : origin) {
    if (c >= 'A' && c <= 'Z') {
      out.push_back(static_cast<char>(c - 'A' + 'a'));
    } else {
      out.push_back(c);
    }
  }
  return out;
}

}  // namespace

HardwareBusIsolationGuard::HardwareBusIsolationGuard(
    BusPolicyMode default_mode) noexcept {
  const BusPolicyMode safe_mode = SanitizePolicyMode(default_mode);
  for (auto& p : policies_) {
    p = safe_mode;
  }
}

void HardwareBusIsolationGuard::SetSurfacePolicy(BusSurface surface,
                                                 BusPolicyMode mode) noexcept {
  const std::size_t idx = SurfaceIndex(surface);
  if (idx >= kBusSurfaceCount) {
    return;
  }
  policies_[idx] = SanitizePolicyMode(mode);
}

BusPolicyMode HardwareBusIsolationGuard::GetSurfacePolicy(
    BusSurface surface) const noexcept {
  const std::size_t idx = SurfaceIndex(surface);
  if (idx >= kBusSurfaceCount) {
    return BusPolicyMode::kBlockAll;
  }
  return policies_[idx];
}

void HardwareBusIsolationGuard::AllowOriginForProfile(
    std::string_view profile_id, std::string_view origin, BusSurface surface) {
  if (profile_id.empty() || origin.empty() ||
      SurfaceIndex(surface) >= kBusSurfaceCount) {
    return;
  }
  const std::string norm = NormalizeOrigin(origin);
  for (const auto& e : allowlist_) {
    if (e.profile_id == profile_id && e.origin == norm && e.surface == surface) {
      return;
    }
  }
  allowlist_.push_back({std::string(profile_id), norm, surface});
}

void HardwareBusIsolationGuard::RevokeProfile(
    std::string_view profile_id) noexcept {
  allowlist_.erase(
      std::remove_if(allowlist_.begin(), allowlist_.end(),
                     [profile_id](const AllowEntry& e) {
                       return e.profile_id == profile_id;
                     }),
      allowlist_.end());
}

HardwareBusDecision HardwareBusIsolationGuard::EvaluateRequest(
    std::string_view profile_id, std::string_view origin, BusSurface surface,
    bool has_user_gesture, bool is_secure_context) const {
  if (!is_secure_context) {
    return {false, false, "denied_insecure_context"};
  }
  if (profile_id.empty() || origin.empty()) {
    return {false, false, "denied_invalid_scope"};
  }
  if (SurfaceIndex(surface) >= kBusSurfaceCount) {
    return {false, false, "blocked_by_anti_fingerprint_policy"};
  }

  const BusPolicyMode mode = GetSurfacePolicy(surface);
  if (mode == BusPolicyMode::kBlockAll) {
    return {false, false, "blocked_by_anti_fingerprint_policy"};
  }
  if (mode == BusPolicyMode::kVirtualizeEmpty) {
    return {true, true, "virtualized_empty_bus"};
  }
  if (mode != BusPolicyMode::kAllowlistedOnly) {
    return {false, false, "blocked_by_anti_fingerprint_policy"};
  }

  if (!has_user_gesture) {
    return {false, false, "denied_missing_user_gesture"};
  }
  const std::string norm = NormalizeOrigin(origin);
  for (const auto& e : allowlist_) {
    if (e.profile_id == profile_id && e.origin == norm && e.surface == surface) {
      return {true, false, "allowed_profile_origin_allowlist"};
    }
  }
  return {false, false, "denied_not_allowlisted"};
}

std::vector<VirtualDeviceDescriptor> HardwareBusIsolationGuard::EnumerateDevices(
    std::string_view profile_id, std::string_view origin,
    BusSurface surface) const {
  // Always return deterministic empty device list unless explicitly allowlisted,
  // preventing host serial/MIDI/NFC/XR hardware enumeration fingerprinting.
  if (profile_id.empty() || origin.empty() ||
      SurfaceIndex(surface) >= kBusSurfaceCount) {
    return {};
  }
  const BusPolicyMode mode = GetSurfacePolicy(surface);
  if (mode != BusPolicyMode::kAllowlistedOnly) {
    return {};
  }
  const std::string norm = NormalizeOrigin(origin);
  for (const auto& e : allowlist_) {
    if (e.profile_id == profile_id && e.origin == norm && e.surface == surface) {
      return {{surface, "prism-virtual-bus-0",
               std::string("Generic ") + SurfaceToString(surface) + " Port"}};
    }
  }
  return {};
}

const char* HardwareBusIsolationGuard::SurfaceToString(
    BusSurface surface) noexcept {
  switch (surface) {
    case BusSurface::kWebNfc: return "WebNFC";
    case BusSurface::kWebSerial: return "WebSerial";
    case BusSurface::kWebMidi: return "WebMIDI";
    case BusSurface::kWebXr: return "WebXR";
  }
  return "Unknown";
}

}  // namespace prism::hardware_bus
