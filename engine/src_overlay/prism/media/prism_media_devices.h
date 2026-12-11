// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_MEDIA_DEVICES_H_
#define PRISM_MEDIA_DEVICES_H_

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace prism::media_devices {

enum class TargetOS : uint8_t {
  kWindows11 = 0,
  kMacOS15 = 1,
  kLinux = 2,
  kAndroid15 = 3,
};

enum class DeviceKind : uint8_t {
  kAudioInput = 0,
  kAudioOutput = 1,
  kVideoInput = 2,
};

[[nodiscard]] constexpr std::string_view ToString(DeviceKind kind) noexcept {
  switch (kind) {
    case DeviceKind::kAudioInput:
      return "audioinput";
    case DeviceKind::kAudioOutput:
      return "audiooutput";
    case DeviceKind::kVideoInput:
      return "videoinput";
  }
  return "";
}

[[nodiscard]] constexpr std::string_view ToString(TargetOS os) noexcept {
  switch (os) {
    case TargetOS::kWindows11:
      return "windows11";
    case TargetOS::kMacOS15:
      return "macos15";
    case TargetOS::kLinux:
      return "linux";
    case TargetOS::kAndroid15:
      return "android15";
  }
  return "";
}

struct PermissionState {
  bool microphone_granted = false;
  bool camera_granted = false;

  [[nodiscard]] constexpr bool AnyGranted() const noexcept {
    return microphone_granted || camera_granted;
  }

  [[nodiscard]] constexpr bool IsLabelAllowed(DeviceKind kind) const noexcept {
    switch (kind) {
      case DeviceKind::kAudioInput:
      case DeviceKind::kAudioOutput:
        return microphone_granted;
      case DeviceKind::kVideoInput:
        return camera_granted;
    }
    return false;
  }
};

struct HardwareSlot {
  DeviceKind kind = DeviceKind::kAudioInput;
  uint32_t hardware_slot = 0;
  uint32_t group_slot = 0;
  std::string label;
  std::string fixed_device_id;
};

struct MediaDeviceInfo {
  std::string device_id;
  DeviceKind kind = DeviceKind::kAudioInput;
  std::string label;
  std::string group_id;

  [[nodiscard]] std::string ToJson() const;
  [[nodiscard]] bool operator==(const MediaDeviceInfo& other) const = default;
};

struct ProfileConfig {
  TargetOS os = TargetOS::kWindows11;
  uint64_t profile_seed = 0;
  uint32_t hardware_variant = 0;
  std::vector<HardwareSlot> custom_slots;
};

namespace detail {

inline constexpr uint64_t kFnv1aOffsetBasis64 = 14695981039346656037ULL;
inline constexpr uint64_t kFnv1aPrime64 = 1099511628211ULL;

[[nodiscard]] constexpr uint64_t Fnv1aUpdateByte(uint64_t hash,
                                                 uint8_t byte) noexcept {
  hash ^= static_cast<uint64_t>(byte);
  hash *= kFnv1aPrime64;
  return hash;
}

[[nodiscard]] constexpr uint64_t Fnv1aUpdateBytes(
    uint64_t hash,
    std::string_view data) noexcept {
  for (const char ch : data) {
    hash = Fnv1aUpdateByte(hash, static_cast<uint8_t>(ch));
  }
  return hash;
}

[[nodiscard]] constexpr uint64_t Fnv1aUpdateUint64(uint64_t hash,
                                                   uint64_t value) noexcept {
  for (int i = 0; i < 8; ++i) {
    hash = Fnv1aUpdateByte(hash, static_cast<uint8_t>((value >> (i * 8)) & 0xFFU));
  }
  return hash;
}

[[nodiscard]] constexpr uint64_t SplitMix64Next(uint64_t& state) noexcept {
  state += 0x9E3779B97F4A7C15ULL;
  uint64_t z = state;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

}  // namespace detail

[[nodiscard]] std::string NormalizeOrigin(std::string_view origin);

[[nodiscard]] std::string GenerateDeviceId(uint64_t profile_seed,
                                           std::string_view origin,
                                           uint32_t hardware_slot,
                                           DeviceKind kind);

[[nodiscard]] std::string GenerateGroupId(uint64_t profile_seed,
                                          std::string_view origin,
                                          uint32_t group_slot);

[[nodiscard]] bool ShouldMaskMediaDeviceLabels(bool permission_granted) noexcept;

[[nodiscard]] std::string ComputeDeterministicMediaDeviceId(
    std::uint64_t profile_seed,
    const std::string& origin,
    std::uint32_t device_index);

[[nodiscard]] uint32_t GetPresetCount(TargetOS os) noexcept;

[[nodiscard]] std::vector<HardwareSlot> GetPresetSlots(TargetOS os,
                                                       uint32_t variant = 0);

[[nodiscard]] std::string SerializeDevicesToJson(
    const std::vector<MediaDeviceInfo>& devices);

[[nodiscard]] bool VerifyExternalVideoFrameColorSpace(
    const std::string& color_space) noexcept;

class MediaDevicesSynthesizer {
 public:
  explicit MediaDevicesSynthesizer(ProfileConfig config);

  [[nodiscard]] std::vector<MediaDeviceInfo> EnumerateDevices(
      std::string_view origin,
      PermissionState permissions) const;

  [[nodiscard]] std::string EnumerateDevicesJson(
      std::string_view origin,
      PermissionState permissions) const;

  [[nodiscard]] const ProfileConfig& config() const noexcept { return config_; }
  [[nodiscard]] const std::vector<HardwareSlot>& slots() const noexcept {
    return slots_;
  }

 private:
  ProfileConfig config_;
  std::vector<HardwareSlot> slots_;
};

}  // namespace prism::media_devices

#endif  // PRISM_MEDIA_DEVICES_H_
