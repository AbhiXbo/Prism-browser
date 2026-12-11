// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_webrtc_codec_caps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace prism::webrtc_codec {
namespace {

constexpr std::uint32_t kVideoClockRate = 90000;
constexpr std::uint32_t kOpusClockRate = 48000;
constexpr std::uint32_t kNarrowbandClockRate = 8000;
constexpr std::uint32_t kWidebandClockRate = 16000;

struct VideoProfileMatrix {
  bool h264_constrained_baseline = true;
  bool h264_baseline = true;
  bool h264_main = false;
  bool h264_high = false;
  bool h264_level_5_0 = false;
  bool h264_packetization_mode_0 = true;
  bool vp9_profile_0 = true;
  bool vp9_profile_2 = false;
  bool av1_profile_0 = false;
  bool av1_profile_1 = false;
  bool prefer_h264_before_vp9 = false;
};

[[nodiscard]] GpuVendor DefaultGpuForOs(TargetOs os) noexcept {
  switch (os) {
    case TargetOs::kWindows:
      return GpuVendor::kIntel;
    case TargetOs::kMacOS:
      return GpuVendor::kApple;
    case TargetOs::kLinux:
      return GpuVendor::kIntel;
    case TargetOs::kAndroid:
      return GpuVendor::kAdreno;
    case TargetOs::kIOS:
      return GpuVendor::kApple;
  }
  return GpuVendor::kIntel;
}

[[nodiscard]] VideoProfileMatrix ResolveVideoMatrix(
    TargetOs os,
    GpuVendor gpu,
    CapabilityDirection direction) noexcept {
  VideoProfileMatrix m{};
  const bool is_receiver = (direction == CapabilityDirection::kReceiver);

  switch (os) {
    case TargetOs::kWindows: {
      m.h264_constrained_baseline = true;
      m.h264_baseline = true;
      m.h264_main = true;
      m.h264_high = true;
      m.h264_level_5_0 =
          (gpu == GpuVendor::kNvidia || gpu == GpuVendor::kAmd ||
           gpu == GpuVendor::kIntel);
      m.h264_packetization_mode_0 = true;
      m.vp9_profile_0 = true;
      m.vp9_profile_2 = true;
      m.av1_profile_0 = true;
      m.av1_profile_1 = is_receiver && (gpu != GpuVendor::kAdreno);
      m.prefer_h264_before_vp9 = false;
      break;
    }
    case TargetOs::kMacOS: {
      m.h264_constrained_baseline = true;
      m.h264_baseline = true;
      m.h264_main = true;
      m.h264_high = true;
      m.h264_level_5_0 = (gpu == GpuVendor::kApple || gpu == GpuVendor::kAmd);
      m.h264_packetization_mode_0 = true;
      m.vp9_profile_0 = true;
      m.vp9_profile_2 = true;
      m.av1_profile_0 = true;
      m.av1_profile_1 = is_receiver && (gpu == GpuVendor::kApple);
      m.prefer_h264_before_vp9 = false;
      break;
    }
    case TargetOs::kLinux: {
      m.h264_constrained_baseline = true;
      m.h264_baseline = true;
      m.h264_main = is_receiver || (gpu == GpuVendor::kNvidia);
      m.h264_high = is_receiver;
      m.h264_level_5_0 = false;
      m.h264_packetization_mode_0 = true;
      m.vp9_profile_0 = true;
      m.vp9_profile_2 = is_receiver || (gpu != GpuVendor::kAdreno);
      m.av1_profile_0 = true;
      m.av1_profile_1 = is_receiver && (gpu == GpuVendor::kNvidia ||
                                        gpu == GpuVendor::kAmd ||
                                        gpu == GpuVendor::kIntel);
      m.prefer_h264_before_vp9 = false;
      break;
    }
    case TargetOs::kAndroid: {
      m.h264_constrained_baseline = true;
      m.h264_baseline = true;
      m.h264_main = is_receiver;
      m.h264_high = true;
      m.h264_level_5_0 = false;
      m.h264_packetization_mode_0 = false;
      m.vp9_profile_0 = true;
      m.vp9_profile_2 = is_receiver;
      m.av1_profile_0 = is_receiver;
      m.av1_profile_1 = false;
      m.prefer_h264_before_vp9 = true;
      break;
    }
    case TargetOs::kIOS: {
      m.h264_constrained_baseline = true;
      m.h264_baseline = true;
      m.h264_main = true;
      m.h264_high = true;
      m.h264_level_5_0 = false;
      m.h264_packetization_mode_0 = false;
      m.vp9_profile_0 = true;
      m.vp9_profile_2 = is_receiver;
      m.av1_profile_0 = is_receiver;
      m.av1_profile_1 = false;
      m.prefer_h264_before_vp9 = true;
      break;
    }
  }
  return m;
}

[[nodiscard]] std::string MakeH264Fmtp(std::string_view profile_level_id,
                                       int packetization_mode) {
  std::string out;
  out.reserve(64);
  out.append("level-asymmetry-allowed=1;packetization-mode=");
  out.push_back(packetization_mode == 0 ? '0' : '1');
  out.append(";profile-level-id=");
  out.append(profile_level_id);
  return out;
}

void AppendVideoCodec(std::vector<RtpCodecCapability>& codecs,
                      std::string_view mime_type,
                      std::optional<std::string> fmtp,
                      bool with_rtx) {
  codecs.push_back(RtpCodecCapability{
      .mime_type = std::string(mime_type),
      .clock_rate = kVideoClockRate,
      .channels = std::nullopt,
      .sdp_fmtp_line = std::move(fmtp),
  });
  if (with_rtx) {
    codecs.push_back(RtpCodecCapability{
        .mime_type = "video/rtx",
        .clock_rate = kVideoClockRate,
        .channels = std::nullopt,
        .sdp_fmtp_line = std::nullopt,
    });
  }
}

void AppendH264Profiles(std::vector<RtpCodecCapability>& codecs,
                        const VideoProfileMatrix& m,
                        bool with_rtx) {
  if (m.h264_constrained_baseline) {
    AppendVideoCodec(codecs, "video/H264", MakeH264Fmtp("42e01f", 1), with_rtx);
    if (m.h264_packetization_mode_0) {
      AppendVideoCodec(codecs, "video/H264", MakeH264Fmtp("42e01f", 0), with_rtx);
    }
  }
  if (m.h264_baseline) {
    AppendVideoCodec(codecs, "video/H264", MakeH264Fmtp("42001f", 1), with_rtx);
    if (m.h264_packetization_mode_0) {
      AppendVideoCodec(codecs, "video/H264", MakeH264Fmtp("42001f", 0), with_rtx);
    }
  }
  if (m.h264_main) {
    const std::string_view main_id = m.h264_level_5_0 ? "4d0032" : "4d001f";
    AppendVideoCodec(codecs, "video/H264", MakeH264Fmtp(main_id, 1), with_rtx);
  }
  if (m.h264_high) {
    const std::string_view high_id = m.h264_level_5_0 ? "640032" : "64001f";
    AppendVideoCodec(codecs, "video/H264", MakeH264Fmtp(high_id, 1), with_rtx);
  }
}

void AppendVp9Profiles(std::vector<RtpCodecCapability>& codecs,
                       const VideoProfileMatrix& m,
                       bool with_rtx) {
  if (m.vp9_profile_0) {
    AppendVideoCodec(codecs, "video/VP9", std::string("profile-id=0"), with_rtx);
  }
  if (m.vp9_profile_2) {
    AppendVideoCodec(codecs, "video/VP9", std::string("profile-id=2"), with_rtx);
  }
}

void AppendAv1Profiles(std::vector<RtpCodecCapability>& codecs,
                       const VideoProfileMatrix& m,
                       bool with_rtx) {
  if (m.av1_profile_0) {
    AppendVideoCodec(codecs, "video/AV1", std::string("level-idx=5;profile=0;tier=0"), with_rtx);
  }
  if (m.av1_profile_1) {
    AppendVideoCodec(codecs, "video/AV1", std::string("level-idx=5;profile=1;tier=0"), with_rtx);
  }
}

[[nodiscard]] std::vector<RtpHeaderExtensionCapability> BuildAudioHeaderExtensions() {
  static constexpr std::array<std::string_view, 4> kUris = {
      "urn:ietf:params:rtp-hdrext:ssrc-audio-level",
      "http://www.webrtc.org/experiments/rtp-hdrext/abs-send-time",
      "http://www.ietf.org/id/draft-holmer-rmcat-transport-wide-cc-extensions-01",
      "urn:ietf:params:rtp-hdrext:sdes:mid",
  };
  std::vector<RtpHeaderExtensionCapability> exts;
  exts.reserve(kUris.size());
  for (std::string_view uri : kUris) {
    exts.push_back(RtpHeaderExtensionCapability{.uri = std::string(uri)});
  }
  return exts;
}

[[nodiscard]] std::vector<RtpHeaderExtensionCapability> BuildVideoHeaderExtensions() {
  static constexpr std::array<std::string_view, 11> kUris = {
      "urn:ietf:params:rtp-hdrext:toffset",
      "http://www.webrtc.org/experiments/rtp-hdrext/abs-send-time",
      "urn:3gpp:video-orientation",
      "http://www.ietf.org/id/draft-holmer-rmcat-transport-wide-cc-extensions-01",
      "http://www.webrtc.org/experiments/rtp-hdrext/playout-delay",
      "http://www.webrtc.org/experiments/rtp-hdrext/video-content-type",
      "http://www.webrtc.org/experiments/rtp-hdrext/video-timing",
      "http://www.webrtc.org/experiments/rtp-hdrext/color-space",
      "urn:ietf:params:rtp-hdrext:sdes:mid",
      "urn:ietf:params:rtp-hdrext:sdes:rtp-stream-id",
      "urn:ietf:params:rtp-hdrext:sdes:repaired-rtp-stream-id",
  };
  std::vector<RtpHeaderExtensionCapability> exts;
  exts.reserve(kUris.size());
  for (std::string_view uri : kUris) {
    exts.push_back(RtpHeaderExtensionCapability{.uri = std::string(uri)});
  }
  return exts;
}

[[nodiscard]] RtpCapabilities BuildAudioCapabilities() {
  RtpCapabilities caps;
  caps.codecs.reserve(7);
  caps.codecs.push_back(RtpCodecCapability{"audio/opus", kOpusClockRate, static_cast<std::uint16_t>(2), std::string("minptime=10;useinbandfec=1")});
  caps.codecs.push_back(RtpCodecCapability{"audio/red", kOpusClockRate, static_cast<std::uint16_t>(2), std::nullopt});
  caps.codecs.push_back(RtpCodecCapability{"audio/G722", kNarrowbandClockRate, static_cast<std::uint16_t>(1), std::nullopt});
  caps.codecs.push_back(RtpCodecCapability{"audio/PCMU", kNarrowbandClockRate, static_cast<std::uint16_t>(1), std::nullopt});
  caps.codecs.push_back(RtpCodecCapability{"audio/PCMA", kNarrowbandClockRate, static_cast<std::uint16_t>(1), std::nullopt});
  caps.codecs.push_back(RtpCodecCapability{"audio/telephone-event", kOpusClockRate, static_cast<std::uint16_t>(1), std::nullopt});
  caps.codecs.push_back(RtpCodecCapability{"audio/telephone-event", kNarrowbandClockRate, static_cast<std::uint16_t>(1), std::nullopt});
  caps.header_extensions = BuildAudioHeaderExtensions();
  return caps;
}

[[nodiscard]] RtpCapabilities BuildVideoCapabilities(
    const ProfileConfig& config,
    CapabilityDirection direction) {
  const VideoProfileMatrix matrix = ResolveVideoMatrix(config.os, config.gpu, direction);
  const bool with_rtx = config.include_video_rtx_and_fec;
  RtpCapabilities caps;
  caps.codecs.reserve(24);
  AppendVideoCodec(caps.codecs, "video/VP8", std::nullopt, with_rtx);
  if (matrix.prefer_h264_before_vp9) {
    AppendH264Profiles(caps.codecs, matrix, with_rtx);
    AppendVp9Profiles(caps.codecs, matrix, with_rtx);
    AppendAv1Profiles(caps.codecs, matrix, with_rtx);
  } else {
    AppendVp9Profiles(caps.codecs, matrix, with_rtx);
    AppendAv1Profiles(caps.codecs, matrix, with_rtx);
    AppendH264Profiles(caps.codecs, matrix, with_rtx);
  }
  if (config.include_video_rtx_and_fec) {
    AppendVideoCodec(caps.codecs, "video/red", std::nullopt, true);
    AppendVideoCodec(caps.codecs, "video/ulpfec", std::nullopt, false);
  }
  caps.header_extensions = BuildVideoHeaderExtensions();
  return caps;
}

}  // namespace

bool IsProfileCoherent(TargetOs os, GpuVendor gpu) noexcept {
  switch (os) {
    case TargetOs::kWindows:
      return gpu == GpuVendor::kNvidia || gpu == GpuVendor::kAmd ||
             gpu == GpuVendor::kIntel || gpu == GpuVendor::kAdreno;
    case TargetOs::kMacOS:
      return gpu == GpuVendor::kApple || gpu == GpuVendor::kIntel ||
             gpu == GpuVendor::kAmd;
    case TargetOs::kLinux:
      return gpu == GpuVendor::kNvidia || gpu == GpuVendor::kAmd ||
             gpu == GpuVendor::kIntel || gpu == GpuVendor::kApple;
    case TargetOs::kAndroid:
      return gpu == GpuVendor::kAdreno;
    case TargetOs::kIOS:
      return gpu == GpuVendor::kApple;
  }
  return false;
}

ProfileConfig NormalizeProfile(ProfileConfig config) noexcept {
  switch (config.os) {
    case TargetOs::kWindows:
    case TargetOs::kMacOS:
    case TargetOs::kLinux:
    case TargetOs::kAndroid:
    case TargetOs::kIOS:
      break;
    default:
      config.os = TargetOs::kWindows;
      break;
  }
  if (!IsProfileCoherent(config.os, config.gpu)) {
    config.gpu = DefaultGpuForOs(config.os);
  }
  return config;
}

RtpCapabilities GetSenderCapabilities(MediaKind kind, const ProfileConfig& config) {
  return GetCapabilities(kind, CapabilityDirection::kSender, config);
}

RtpCapabilities GetReceiverCapabilities(MediaKind kind, const ProfileConfig& config) {
  return GetCapabilities(kind, CapabilityDirection::kReceiver, config);
}

RtpCapabilities GetCapabilities(MediaKind kind, CapabilityDirection direction, const ProfileConfig& config) {
  const ProfileConfig effective = config.enforce_profile_coherence ? NormalizeProfile(config) : config;
  switch (kind) {
    case MediaKind::kAudio:
      return BuildAudioCapabilities();
    case MediaKind::kVideo:
      return BuildVideoCapabilities(effective, direction);
  }
  return {};
}

bool IsCodecAllowedForProfile(const RtpCodecCapability& candidate, MediaKind kind, CapabilityDirection direction, const ProfileConfig& config) {
  const RtpCapabilities caps = GetCapabilities(kind, direction, config);
  return std::find(caps.codecs.begin(), caps.codecs.end(), candidate) != caps.codecs.end();
}

RtpCapabilities SanitizeCapabilities(MediaKind kind, CapabilityDirection direction, const ProfileConfig& config, const RtpCapabilities& /*host_capabilities*/) {
  return GetCapabilities(kind, direction, config);
}

std::optional<MediaKind> ParseMediaKind(std::string_view kind) noexcept {
  if (kind == "audio") return MediaKind::kAudio;
  if (kind == "video") return MediaKind::kVideo;
  return std::nullopt;
}

std::string_view ToString(TargetOs os) noexcept {
  switch (os) {
    case TargetOs::kWindows: return "Windows";
    case TargetOs::kMacOS: return "macOS";
    case TargetOs::kLinux: return "Linux";
    case TargetOs::kAndroid: return "Android";
    case TargetOs::kIOS: return "iOS";
  }
  return "Unknown";
}

std::string_view ToString(GpuVendor gpu) noexcept {
  switch (gpu) {
    case GpuVendor::kNvidia: return "NVIDIA";
    case GpuVendor::kAmd: return "AMD";
    case GpuVendor::kIntel: return "Intel";
    case GpuVendor::kApple: return "Apple";
    case GpuVendor::kAdreno: return "Adreno";
  }
  return "Unknown";
}

std::string_view ToString(MediaKind kind) noexcept {
  switch (kind) {
    case MediaKind::kAudio: return "audio";
    case MediaKind::kVideo: return "video";
  }
  return "unknown";
}

std::string_view ToString(CapabilityDirection direction) noexcept {
  switch (direction) {
    case CapabilityDirection::kSender: return "sender";
    case CapabilityDirection::kReceiver: return "receiver";
  }
  return "unknown";
}


bool VerifySctpDataChannelCoherence(std::int32_t max_message_size,
                                    std::int32_t max_channels) noexcept {
  if (max_message_size < kMinSctpMaxMessageSizeBytes ||
      max_message_size > kMaxSctpMaxMessageSizeBytes) {
    return false;
  }
  if (max_channels < kMinSctpMaxChannels ||
      max_channels > kMaxSctpMaxChannels) {
    return false;
  }
  return true;
}

double CoarsenIceCandidatePairRttMs(double raw_ms) noexcept {
  if (!std::isfinite(raw_ms) || raw_ms <= 0.0) {
    return 0.0;
  }
  const double coarsened = std::round(raw_ms / kIceCandidatePairRttBucketMs) *
                           kIceCandidatePairRttBucketMs;
  if (!std::isfinite(coarsened)) {
    const double floored = std::floor(raw_ms / kIceCandidatePairRttBucketMs) *
                           kIceCandidatePairRttBucketMs;
    return std::isfinite(floored) ? floored : std::numeric_limits<double>::max();
  }
  return coarsened;
}

std::uint32_t ClampRtpClockRateHz(std::uint32_t raw_hz) noexcept {
  constexpr std::array<std::uint32_t, 4> kCanonicalRates = {
      kNarrowbandClockRate, kWidebandClockRate, kOpusClockRate, kVideoClockRate};
  std::uint32_t best = kCanonicalRates.front();
  std::uint32_t best_diff = raw_hz > best ? (raw_hz - best) : (best - raw_hz);
  for (const std::uint32_t candidate : kCanonicalRates) {
    const std::uint32_t diff =
        raw_hz > candidate ? (raw_hz - candidate) : (candidate - raw_hz);
    if (diff < best_diff) {
      best = candidate;
      best_diff = diff;
    }
  }
  return best;
}

}  // namespace prism::webrtc_codec
