// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v18.0.0 (Wave 15) — Module #34: WebNFC / WebSerial / WebMIDI / WebXR Bus Isolation Guard
// Copyright (c) 2026 Prism Browser Project. MIT/Apache-2.0 clean-room C++20.

#ifndef PRISM_HARDWARE_BUS_PRISM_NFC_SERIAL_MIDI_GUARD_H_
#define PRISM_HARDWARE_BUS_PRISM_NFC_SERIAL_MIDI_GUARD_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace prism::hardware_bus {

enum class BusSurface : std::uint8_t {
  kWebNfc = 0,
  kWebSerial = 1,
  kWebMidi = 2,
  kWebXr = 3,
};

enum class BusPolicyMode : std::uint8_t {
  kBlockAll = 0,          // Deny requests & return empty enumeration (strict anti-fingerprint default)
  kVirtualizeEmpty = 1,   // Return benign empty device list without throwing SecurityError
  kAllowlistedOnly = 2,   // Permit only explicitly allowlisted (profile_id, origin, surface) tuples
};

struct HardwareBusDecision {
  bool allowed = false;
  bool expose_virtual_empty = false;
  std::string reason;
};

struct VirtualDeviceDescriptor {
  BusSurface surface = BusSurface::kWebMidi;
  std::string opaque_id;
  std::string generic_label;
};

class HardwareBusIsolationGuard {
 public:
  explicit HardwareBusIsolationGuard(BusPolicyMode default_mode = BusPolicyMode::kBlockAll) noexcept;

  void SetSurfacePolicy(BusSurface surface, BusPolicyMode mode) noexcept;
  [[nodiscard]] BusPolicyMode GetSurfacePolicy(BusSurface surface) const noexcept;

  void AllowOriginForProfile(std::string_view profile_id,
                             std::string_view origin,
                             BusSurface surface);
  void RevokeProfile(std::string_view profile_id) noexcept;

  [[nodiscard]] HardwareBusDecision EvaluateRequest(std::string_view profile_id,
                                                    std::string_view origin,
                                                    BusSurface surface,
                                                    bool has_user_gesture,
                                                    bool is_secure_context) const;

  [[nodiscard]] std::vector<VirtualDeviceDescriptor> EnumerateDevices(
      std::string_view profile_id,
      std::string_view origin,
      BusSurface surface) const;

  [[nodiscard]] static const char* SurfaceToString(BusSurface surface) noexcept;

 private:
  struct AllowEntry {
    std::string profile_id;
    std::string origin;
    BusSurface surface;
  };

  BusPolicyMode policies_[4];
  std::vector<AllowEntry> allowlist_;
};

}  // namespace prism::hardware_bus

#endif  // PRISM_HARDWARE_BUS_PRISM_NFC_SERIAL_MIDI_GUARD_H_
