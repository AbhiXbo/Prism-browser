// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_media_devices.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::media_devices {

namespace {

constexpr char kHexDigits[] = "0123456789abcdef";

constexpr char AsciiToLower(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

constexpr bool AsciiEqualsIgnoreCase(std::string_view a,
                                     std::string_view b) noexcept {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (AsciiToLower(a[i]) != AsciiToLower(b[i])) return false;
  }
  return true;
}

constexpr std::string_view TrimAsciiWhitespace(std::string_view sv) noexcept {
  auto is_sp = [](char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
  };
  while (!sv.empty() && is_sp(sv.front())) sv.remove_prefix(1);
  while (!sv.empty() && is_sp(sv.back())) sv.remove_suffix(1);
  return sv;
}

[[nodiscard]] std::string WordsToHex64(const std::array<uint64_t, 4>& words) {
  std::string out(64, '0');
  std::size_t pos = 0;
  for (const uint64_t word : words) {
    for (int shift = 60; shift >= 0; shift -= 4) {
      out[pos++] = kHexDigits[(word >> shift) & 0x0FULL];
    }
  }
  return out;
}

[[nodiscard]] std::string DeriveHex64Id(std::string_view domain_tag,
                                        uint64_t profile_seed,
                                        std::string_view origin,
                                        uint32_t slot,
                                        uint8_t discriminator) {
  const std::string norm_origin = NormalizeOrigin(origin);

  uint64_t lane_a = detail::kFnv1aOffsetBasis64;
  lane_a = detail::Fnv1aUpdateBytes(lane_a, domain_tag);
  lane_a = detail::Fnv1aUpdateByte(lane_a, 0xFFU);
  lane_a = detail::Fnv1aUpdateUint64(lane_a, profile_seed);
  lane_a = detail::Fnv1aUpdateByte(lane_a, 0xFFU);
  lane_a = detail::Fnv1aUpdateUint64(lane_a, static_cast<uint64_t>(norm_origin.size()));
  lane_a = detail::Fnv1aUpdateBytes(lane_a, norm_origin);
  lane_a = detail::Fnv1aUpdateByte(lane_a, 0xFFU);
  lane_a = detail::Fnv1aUpdateUint64(lane_a, static_cast<uint64_t>(slot));
  lane_a = detail::Fnv1aUpdateByte(lane_a, discriminator);

  uint64_t seed_mix = profile_seed ^ 0xA0761D6478BD642FULL;
  uint64_t lane_b = detail::kFnv1aOffsetBasis64 ^ detail::SplitMix64Next(seed_mix);
  lane_b = detail::Fnv1aUpdateUint64(lane_b, static_cast<uint64_t>(slot));
  lane_b = detail::Fnv1aUpdateByte(lane_b, discriminator);
  lane_b = detail::Fnv1aUpdateBytes(lane_b, norm_origin);
  lane_b = detail::Fnv1aUpdateByte(lane_b, 0xFEU);
  lane_b = detail::Fnv1aUpdateBytes(lane_b, domain_tag);

  std::array<uint64_t, 4> words{};
  words[0] = detail::SplitMix64Next(lane_a);
  words[1] = detail::SplitMix64Next(lane_b);
  lane_a ^= words[1];
  lane_b ^= words[0];
  words[2] = detail::SplitMix64Next(lane_a);
  words[3] = detail::SplitMix64Next(lane_b);

  return WordsToHex64(words);
}

[[nodiscard]] std::string EscapeJsonString(std::string_view input) {
  std::string out;
  out.reserve(input.size() + 2);
  for (const char ch : input) {
    const auto u = static_cast<unsigned char>(ch);
    switch (ch) {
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
        if (u < 0x20U) {
          out += "\\u00";
          out += kHexDigits[(u >> 4) & 0x0FU];
          out += kHexDigits[u & 0x0FU];
        } else {
          out += ch;
        }
        break;
    }
  }
  return out;
}

[[nodiscard]] std::vector<HardwareSlot> MakeWindows11Preset(uint32_t variant) {
  switch (variant % 2U) {
    case 0:
      return {
          {DeviceKind::kAudioInput, 100, 1,
           "Default - Microphone Array (Realtek(R) Audio)", "default"},
          {DeviceKind::kAudioInput, 101, 1,
           "Communications - Microphone Array (Realtek(R) Audio)", "communications"},
          {DeviceKind::kAudioInput, 1, 1,
           "Microphone Array (Realtek(R) Audio)", ""},
          {DeviceKind::kVideoInput, 2, 2,
           "Integrated Camera (04f2:b725)", ""},
          {DeviceKind::kAudioOutput, 200, 1,
           "Default - Speakers (Realtek(R) Audio)", "default"},
          {DeviceKind::kAudioOutput, 201, 1,
           "Communications - Speakers (Realtek(R) Audio)", "communications"},
          {DeviceKind::kAudioOutput, 3, 1,
           "Speakers (Realtek(R) Audio)", ""},
      };
    default:
      return {
          {DeviceKind::kAudioInput, 100, 1,
           "Default - Microphone (Realtek High Definition Audio)", "default"},
          {DeviceKind::kAudioInput, 101, 1,
           "Communications - Microphone (Realtek High Definition Audio)", "communications"},
          {DeviceKind::kAudioInput, 1, 1,
           "Microphone (Realtek High Definition Audio)", ""},
          {DeviceKind::kVideoInput, 2, 2,
           "HD Webcam C270 (046d:0825)", ""},
          {DeviceKind::kAudioOutput, 200, 1,
           "Default - Speakers (Realtek High Definition Audio)", "default"},
          {DeviceKind::kAudioOutput, 201, 1,
           "Communications - Speakers (Realtek High Definition Audio)", "communications"},
          {DeviceKind::kAudioOutput, 3, 1,
           "Speakers (Realtek High Definition Audio)", ""},
      };
  }
}

[[nodiscard]] std::vector<HardwareSlot> MakeMacOS15Preset(uint32_t variant) {
  switch (variant % 2U) {
    case 0:
      return {
          {DeviceKind::kAudioInput, 100, 1,
           "Default - MacBook Pro Microphone (Built-in)", "default"},
          {DeviceKind::kAudioInput, 1, 1,
           "MacBook Pro Microphone (Built-in)", ""},
          {DeviceKind::kVideoInput, 2, 2,
           "FaceTime HD Camera (Built-in)", ""},
          {DeviceKind::kAudioOutput, 200, 1,
           "Default - MacBook Pro Speakers (Built-in)", "default"},
          {DeviceKind::kAudioOutput, 3, 1,
           "MacBook Pro Speakers (Built-in)", ""},
      };
    default:
      return {
          {DeviceKind::kAudioInput, 100, 1,
           "Default - MacBook Air Microphone (Built-in)", "default"},
          {DeviceKind::kAudioInput, 1, 1,
           "MacBook Air Microphone (Built-in)", ""},
          {DeviceKind::kVideoInput, 2, 2,
           "FaceTime HD Camera (Built-in)", ""},
          {DeviceKind::kAudioOutput, 200, 1,
           "Default - MacBook Air Speakers (Built-in)", "default"},
          {DeviceKind::kAudioOutput, 3, 1,
           "MacBook Air Speakers (Built-in)", ""},
      };
  }
}

[[nodiscard]] std::vector<HardwareSlot> MakeLinuxPreset(uint32_t variant) {
  switch (variant % 2U) {
    case 0:
      return {
          {DeviceKind::kAudioInput, 100, 1, "Default", "default"},
          {DeviceKind::kAudioInput, 1, 1, "Built-in Audio Analog Stereo", ""},
          {DeviceKind::kVideoInput, 2, 2,
           "Integrated_Webcam_HD: Integrate (0c45:6723)", ""},
          {DeviceKind::kAudioOutput, 200, 1, "Default", "default"},
          {DeviceKind::kAudioOutput, 3, 1, "Built-in Audio Analog Stereo", ""},
      };
    default:
      return {
          {DeviceKind::kAudioInput, 100, 1, "Default", "default"},
          {DeviceKind::kAudioInput, 1, 1, "HDA Intel PCH Analog Stereo", ""},
          {DeviceKind::kVideoInput, 2, 2, "HD Pro Webcam C920 (046d:082d)", ""},
          {DeviceKind::kAudioOutput, 200, 1, "Default", "default"},
          {DeviceKind::kAudioOutput, 3, 1, "HDA Intel PCH Analog Stereo", ""},
      };
  }
}

[[nodiscard]] std::vector<HardwareSlot> MakeAndroid15Preset(uint32_t variant) {
  switch (variant % 2U) {
    case 0:
      return {
          {DeviceKind::kAudioInput, 100, 1, "Default", "default"},
          {DeviceKind::kAudioInput, 1, 1, "Speakerphone", ""},
          {DeviceKind::kVideoInput, 2, 2, "Pixel Front Camera", ""},
          {DeviceKind::kVideoInput, 3, 3, "Pixel Back Camera", ""},
          {DeviceKind::kAudioOutput, 200, 1, "Default", "default"},
          {DeviceKind::kAudioOutput, 4, 1, "Speakerphone", ""},
      };
    default:
      return {
          {DeviceKind::kAudioInput, 100, 1, "Default", "default"},
          {DeviceKind::kAudioInput, 1, 1, "Speakerphone", ""},
          {DeviceKind::kVideoInput, 2, 2, "Galaxy Front Camera", ""},
          {DeviceKind::kVideoInput, 3, 3, "Galaxy Back Camera", ""},
          {DeviceKind::kAudioOutput, 200, 1, "Default", "default"},
          {DeviceKind::kAudioOutput, 4, 1, "Speakerphone", ""},
      };
  }
}

}  // namespace

std::string MediaDeviceInfo::ToJson() const {
  std::string out;
  const std::size_t max_sz = std::numeric_limits<std::size_t>::max();
  if (device_id.size() <= max_sz - 128U &&
      label.size() <= max_sz - 128U - device_id.size() &&
      group_id.size() <= max_sz - 128U - device_id.size() - label.size()) {
    out.reserve(128U + device_id.size() + label.size() + group_id.size());
  }
  out += "{\"deviceId\":\"";
  out += EscapeJsonString(device_id);
  out += "\",\"kind\":\"";
  out += ToString(kind);
  out += "\",\"label\":\"";
  out += EscapeJsonString(label);
  out += "\",\"groupId\":\"";
  out += EscapeJsonString(group_id);
  out += "\"}";
  return out;
}

std::string NormalizeOrigin(std::string_view origin) {
  while (!origin.empty() && origin.back() == '/') {
    origin.remove_suffix(1);
  }
  std::string out;
  out.reserve(origin.size());
  for (const char ch : origin) {
    if (ch >= 'A' && ch <= 'Z') {
      out += static_cast<char>(ch - 'A' + 'a');
    } else {
      out += ch;
    }
  }
  return out;
}

std::string GenerateDeviceId(uint64_t profile_seed,
                             std::string_view origin,
                             uint32_t hardware_slot,
                             DeviceKind kind) {
  return DeriveHex64Id("prism.v7.media_devices.device_id",
                       profile_seed,
                       origin,
                       hardware_slot,
                       static_cast<uint8_t>(kind));
}

std::string GenerateGroupId(uint64_t profile_seed,
                            std::string_view origin,
                            uint32_t group_slot) {
  return DeriveHex64Id("prism.v7.media_devices.group_id",
                       profile_seed,
                       origin,
                       group_slot,
                       0U);
}

bool ShouldMaskMediaDeviceLabels(bool permission_granted) noexcept {
  return !permission_granted;
}

std::string ComputeDeterministicMediaDeviceId(std::uint64_t profile_seed,
                                              const std::string& origin,
                                              std::uint32_t device_index) {
  const std::string norm_origin = NormalizeOrigin(origin);

  std::uint64_t hash = detail::kFnv1aOffsetBasis64;
  hash = detail::Fnv1aUpdateBytes(hash, "prism.media_devices.id");
  hash = detail::Fnv1aUpdateByte(hash, 0xFFU);
  hash = detail::Fnv1aUpdateUint64(hash, profile_seed);
  hash = detail::Fnv1aUpdateByte(hash, 0xFFU);
  hash = detail::Fnv1aUpdateUint64(
      hash, static_cast<std::uint64_t>(norm_origin.size()));
  hash = detail::Fnv1aUpdateBytes(hash, norm_origin);
  hash = detail::Fnv1aUpdateByte(hash, 0xFFU);
  hash = detail::Fnv1aUpdateUint64(
      hash, static_cast<std::uint64_t>(device_index));

  std::string out(16, '0');
  for (std::size_t i = 0; i < 16; ++i) {
    const int shift = static_cast<int>((15U - i) * 4U);
    out[i] = kHexDigits[(hash >> shift) & 0x0FULL];
  }
  return out;
}

uint32_t GetPresetCount(TargetOS os) noexcept {
  switch (os) {
    case TargetOS::kWindows11:
    case TargetOS::kMacOS15:
    case TargetOS::kLinux:
    case TargetOS::kAndroid15:
      return 2U;
  }
  return 1U;
}

std::vector<HardwareSlot> GetPresetSlots(TargetOS os, uint32_t variant) {
  switch (os) {
    case TargetOS::kWindows11:
      return MakeWindows11Preset(variant);
    case TargetOS::kMacOS15:
      return MakeMacOS15Preset(variant);
    case TargetOS::kLinux:
      return MakeLinuxPreset(variant);
    case TargetOS::kAndroid15:
      return MakeAndroid15Preset(variant);
  }
  return MakeWindows11Preset(variant);
}

std::string SerializeDevicesToJson(const std::vector<MediaDeviceInfo>& devices) {
  std::string out;
  if (devices.size() <=
      (std::numeric_limits<std::size_t>::max() - 2U) / 192U) {
    out.reserve(devices.size() * 192U + 2U);
  }
  out += '[';
  for (std::size_t i = 0; i < devices.size(); ++i) {
    if (i > 0) {
      out += ',';
    }
    out += devices[i].ToJson();
  }
  out += ']';
  return out;
}

bool VerifyExternalVideoFrameColorSpace(
    const std::string& color_space) noexcept {
  const std::string_view cs = TrimAsciiWhitespace(color_space);
  return AsciiEqualsIgnoreCase(cs, "bt709") ||
         AsciiEqualsIgnoreCase(cs, "bt2020") ||
         AsciiEqualsIgnoreCase(cs, "srgb") ||
         AsciiEqualsIgnoreCase(cs, "display-p3");
}

MediaDevicesSynthesizer::MediaDevicesSynthesizer(ProfileConfig config)
    : config_(std::move(config)) {
  if (!config_.custom_slots.empty()) {
    slots_ = config_.custom_slots;
  } else {
    slots_ = GetPresetSlots(config_.os, config_.hardware_variant);
  }
}

std::vector<MediaDeviceInfo> MediaDevicesSynthesizer::EnumerateDevices(
    std::string_view origin,
    PermissionState permissions) const {
  std::vector<MediaDeviceInfo> result;

  if (!permissions.AnyGranted()) {
    bool has_audio_input = false;
    bool has_video_input = false;
    bool has_audio_output = false;
    for (const HardwareSlot& slot : slots_) {
      switch (slot.kind) {
        case DeviceKind::kAudioInput:
          has_audio_input = true;
          break;
        case DeviceKind::kVideoInput:
          has_video_input = true;
          break;
        case DeviceKind::kAudioOutput:
          has_audio_output = true;
          break;
      }
    }

    if (has_audio_input) {
      result.push_back(MediaDeviceInfo{"", DeviceKind::kAudioInput, "", ""});
    }
    if (has_video_input) {
      result.push_back(MediaDeviceInfo{"", DeviceKind::kVideoInput, "", ""});
    }
    if (has_audio_output) {
      result.push_back(MediaDeviceInfo{"", DeviceKind::kAudioOutput, "", ""});
    }
    return result;
  }

  result.reserve(slots_.size());
  for (const HardwareSlot& slot : slots_) {
    MediaDeviceInfo info;
    info.kind = slot.kind;
    info.device_id = slot.fixed_device_id.empty()
                         ? GenerateDeviceId(config_.profile_seed,
                                            origin,
                                            slot.hardware_slot,
                                            slot.kind)
                         : slot.fixed_device_id;
    info.group_id = GenerateGroupId(config_.profile_seed, origin, slot.group_slot);
    info.label = permissions.IsLabelAllowed(slot.kind) ? slot.label : std::string{};
    result.push_back(std::move(info));
  }
  return result;
}

std::string MediaDevicesSynthesizer::EnumerateDevicesJson(
    std::string_view origin,
    PermissionState permissions) const {
  return SerializeDevicesToJson(EnumerateDevices(origin, permissions));
}

}  // namespace prism::media_devices
