// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WEBRTC_CODEC_PRISM_WEBRTC_CODEC_CAPS_H_
#define PRISM_WEBRTC_CODEC_PRISM_WEBRTC_CODEC_CAPS_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::webrtc_codec {

enum class TargetOs : std::uint8_t {
  kWindows = 0,
  kMacOS = 1,
  kLinux = 2,
  kAndroid = 3,
  kIOS = 4,
};

enum class GpuVendor : std::uint8_t {
  kNvidia = 0,
  kAmd = 1,
  kIntel = 2,
  kApple = 3,
  kAdreno = 4,
};

enum class MediaKind : std::uint8_t {
  kAudio = 0,
  kVideo = 1,
};

enum class CapabilityDirection : std::uint8_t {
  kSender = 0,
  kReceiver = 1,
};

struct ProfileConfig {
  TargetOs os = TargetOs::kWindows;
  GpuVendor gpu = GpuVendor::kIntel;
  bool include_video_rtx_and_fec = true;
  bool enforce_profile_coherence = true;
};

struct RtpCodecCapability {
  std::string mime_type;
  std::uint32_t clock_rate = 0;
  std::optional<std::uint16_t> channels;
  std::optional<std::string> sdp_fmtp_line;

  [[nodiscard]] bool operator==(const RtpCodecCapability& other) const = default;
};

struct RtpHeaderExtensionCapability {
  std::string uri;

  [[nodiscard]] bool operator==(
      const RtpHeaderExtensionCapability& other) const = default;
};

struct RtpCapabilities {
  std::vector<RtpCodecCapability> codecs;
  std::vector<RtpHeaderExtensionCapability> header_extensions;

  [[nodiscard]] bool operator==(const RtpCapabilities& other) const = default;
};

[[nodiscard]] bool IsProfileCoherent(TargetOs os, GpuVendor gpu) noexcept;
[[nodiscard]] ProfileConfig NormalizeProfile(ProfileConfig config) noexcept;
[[nodiscard]] RtpCapabilities GetSenderCapabilities(MediaKind kind, const ProfileConfig& config);
[[nodiscard]] RtpCapabilities GetReceiverCapabilities(MediaKind kind, const ProfileConfig& config);
[[nodiscard]] RtpCapabilities GetCapabilities(MediaKind kind, CapabilityDirection direction, const ProfileConfig& config);
[[nodiscard]] bool IsCodecAllowedForProfile(const RtpCodecCapability& candidate, MediaKind kind, CapabilityDirection direction, const ProfileConfig& config);
[[nodiscard]] RtpCapabilities SanitizeCapabilities(MediaKind kind, CapabilityDirection direction, const ProfileConfig& config, const RtpCapabilities& host_capabilities);
[[nodiscard]] std::optional<MediaKind> ParseMediaKind(std::string_view kind) noexcept;
[[nodiscard]] std::string_view ToString(TargetOs os) noexcept;
[[nodiscard]] std::string_view ToString(GpuVendor gpu) noexcept;
[[nodiscard]] std::string_view ToString(MediaKind kind) noexcept;
[[nodiscard]] std::string_view ToString(CapabilityDirection direction) noexcept;

// RFC 8831 / RFC 8841 WebRTC SCTP DataChannel coherence bounds for real-device browsers.
inline constexpr std::int32_t kMinSctpMaxMessageSizeBytes = 16384;     // 16 KiB (RFC 8831 §6.6 floor)
inline constexpr std::int32_t kDefaultSctpMaxMessageSizeBytes = 262144; // 256 KiB (Chromium/Safari dcSCTP)
inline constexpr std::int32_t kMaxSctpMaxMessageSizeBytes = 16777216;   // 16 MiB real-device upper bound
inline constexpr std::int32_t kMinSctpMaxChannels = 1;
inline constexpr std::int32_t kMaxSctpMaxChannels = 65535;              // RFC 8831 §6.5 (stream IDs 0..65534)

[[nodiscard]] bool VerifySctpDataChannelCoherence(
    std::int32_t max_message_size,
    std::int32_t max_channels) noexcept;

// WebRTC ICE candidate-pair RTT coarsening (5 ms RFP bucket quantization).
inline constexpr double kIceCandidatePairRttBucketMs = 5.0;

[[nodiscard]] double CoarsenIceCandidatePairRttMs(double raw_ms) noexcept;

// Maps an arbitrary DSP clock rate (Hz) to the nearest canonical RTP clock
// rate (8000, 16000, 48000, or 90000 Hz).
[[nodiscard]] std::uint32_t ClampRtpClockRateHz(std::uint32_t raw_hz) noexcept;

}  // namespace prism::webrtc_codec

#endif  // PRISM_WEBRTC_CODEC_PRISM_WEBRTC_CODEC_CAPS_H_
