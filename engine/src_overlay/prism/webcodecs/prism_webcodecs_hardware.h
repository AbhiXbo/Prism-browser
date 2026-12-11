// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WEBCODECS_PRISM_WEBCODECS_HARDWARE_H_
#define PRISM_WEBCODECS_PRISM_WEBCODECS_HARDWARE_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace prism::webcodecs {

enum class TargetOs : uint8_t {
  kWindows = 0,
  kMacOS = 1,
  kLinux = 2,
};

enum class GpuVendor : uint8_t {
  kNvidia = 0,
  kAmd = 1,
  kApple = 2,
  kIntel = 3,
};

enum class GpuTier : uint8_t {
  kEntry = 0,
  kMidrange = 1,
  kHighEnd = 2,
};

struct HardwareProfile {
  TargetOs os = TargetOs::kWindows;
  GpuVendor gpu_vendor = GpuVendor::kNvidia;
  GpuTier gpu_tier = GpuTier::kMidrange;
  uint64_t cohort_id = 0;

  [[nodiscard]] constexpr bool operator==(const HardwareProfile&) const = default;
};

[[nodiscard]] constexpr bool IsCoherentOsGpuPair(TargetOs os,
                                                 GpuVendor vendor) noexcept {
  const bool valid_os = (os == TargetOs::kWindows || os == TargetOs::kMacOS ||
                         os == TargetOs::kLinux);
  const bool valid_vendor =
      (vendor == GpuVendor::kNvidia || vendor == GpuVendor::kAmd ||
       vendor == GpuVendor::kApple || vendor == GpuVendor::kIntel);
  if (!valid_os || !valid_vendor) {
    return false;
  }
  if (vendor == GpuVendor::kApple) {
    return os == TargetOs::kMacOS;
  }
  if (os == TargetOs::kMacOS && vendor == GpuVendor::kNvidia) {
    return false;
  }
  return true;
}

[[nodiscard]] HardwareProfile NormalizeHardwareProfile(
    HardwareProfile profile) noexcept;

enum class HardwareAcceleration : uint8_t {
  kNoPreference = 0,
  kPreferHardware = 1,
  kPreferSoftware = 2,
};

enum class LatencyMode : uint8_t {
  kQuality = 0,
  kRealtime = 1,
};

enum class BitrateMode : uint8_t {
  kConstant = 0,
  kVariable = 1,
  kQuantizer = 2,
};

enum class AlphaOption : uint8_t {
  kDiscard = 0,
  kKeep = 1,
};

enum class ScalabilityMode : uint8_t {
  kNone = 0,
  kL1T1 = 1,
  kL1T2 = 2,
  kL1T3 = 3,
  kL2T1 = 4,
  kL2T2 = 5,
  kL2T3 = 6,
  kL3T1 = 7,
  kL3T2 = 8,
  kL3T3 = 9,
  kUnsupported = 255,
};

enum class VideoCodecFamily : uint8_t {
  kUnknown = 0,
  kH264 = 1,
  kHevc = 2,
  kVp9 = 3,
  kAv1 = 4,
};

enum class AudioCodecFamily : uint8_t {
  kUnknown = 0,
  kOpus = 1,
  kAac = 2,
};

enum class VideoProfile : uint8_t {
  kUnknown = 0,
  kH264Baseline = 1,
  kH264Main = 2,
  kH264Extended = 3,
  kH264High = 4,
  kH264High10 = 5,
  kH264High422 = 6,
  kH264High444 = 7,
  kHevcMain = 20,
  kHevcMain10 = 21,
  kHevcMainStillPicture = 22,
  kHevcRangeExtensions = 23,
  kVp9Profile0 = 40,
  kVp9Profile1 = 41,
  kVp9Profile2 = 42,
  kVp9Profile3 = 43,
  kAv1Main = 60,
  kAv1High = 61,
  kAv1Professional = 62,
};

enum class AudioProfile : uint8_t {
  kUnknown = 0,
  kOpus = 1,
  kAacLc = 2,
  kHeAac = 3,
  kHeAacV2 = 4,
};

struct ParsedVideoCodec {
  VideoCodecFamily family = VideoCodecFamily::kUnknown;
  VideoProfile profile = VideoProfile::kUnknown;
  uint8_t bit_depth = 8;
  uint16_t chroma_subsampling = 420;
  uint16_t level = 0;
  bool high_tier = false;
  std::string canonical_codec;
};

struct ParsedAudioCodec {
  AudioCodecFamily family = AudioCodecFamily::kUnknown;
  AudioProfile profile = AudioProfile::kUnknown;
  std::string canonical_codec;
};

[[nodiscard]] std::optional<ParsedVideoCodec> ParseVideoCodecString(
    std::string_view codec);
[[nodiscard]] std::optional<ParsedAudioCodec> ParseAudioCodecString(
    std::string_view codec);
[[nodiscard]] ScalabilityMode ParseScalabilityMode(
    std::string_view mode) noexcept;
[[nodiscard]] std::string_view ScalabilityModeToString(
    ScalabilityMode mode) noexcept;

struct VideoEncoderConfig {
  std::string codec;
  uint32_t width = 0;
  uint32_t height = 0;
  std::optional<uint64_t> bitrate;
  std::optional<double> framerate;
  HardwareAcceleration hardware_acceleration =
      HardwareAcceleration::kNoPreference;
  AlphaOption alpha = AlphaOption::kDiscard;
  std::optional<std::string> scalability_mode;
  BitrateMode bitrate_mode = BitrateMode::kVariable;
  LatencyMode latency_mode = LatencyMode::kQuality;
};

struct VideoDecoderConfig {
  std::string codec;
  std::optional<uint32_t> coded_width;
  std::optional<uint32_t> coded_height;
  HardwareAcceleration hardware_acceleration =
      HardwareAcceleration::kNoPreference;
  std::optional<bool> optimize_for_latency;
  bool has_description = false;
};

struct AudioEncoderConfig {
  std::string codec;
  uint32_t sample_rate = 0;
  uint32_t number_of_channels = 0;
  std::optional<uint64_t> bitrate;
  BitrateMode bitrate_mode = BitrateMode::kVariable;
};

struct AudioDecoderConfig {
  std::string codec;
  uint32_t sample_rate = 0;
  uint32_t number_of_channels = 0;
  bool has_description = false;
};

enum class ExecutionPath : uint8_t {
  kUnsupported = 0,
  kSyntheticHardware = 1,
  kSyntheticSoftware = 2,
};

enum class RejectionReason : uint8_t {
  kNone = 0,
  kInvalidCodecString = 1,
  kUnsupportedCodecFamily = 2,
  kUnsupportedProfileOrBitDepth = 3,
  kInvalidDimensions = 4,
  kDimensionsExceedProfileLimit = 5,
  kFramerateExceedsProfileLimit = 6,
  kBitrateOutOfRange = 7,
  kHardwareAccelerationUnavailable = 8,
  kSoftwareCodecUnavailable = 9,
  kUnsupportedAlphaMode = 10,
  kUnsupportedScalabilityMode = 11,
  kInvalidSampleRate = 12,
  kInvalidChannelCount = 13,
};

struct VideoEncoderSupport {
  bool supported = false;
  VideoEncoderConfig config;
  ExecutionPath execution_path = ExecutionPath::kUnsupported;
  RejectionReason rejection_reason = RejectionReason::kNone;
};

struct VideoDecoderSupport {
  bool supported = false;
  VideoDecoderConfig config;
  ExecutionPath execution_path = ExecutionPath::kUnsupported;
  RejectionReason rejection_reason = RejectionReason::kNone;
};

struct AudioEncoderSupport {
  bool supported = false;
  AudioEncoderConfig config;
  ExecutionPath execution_path = ExecutionPath::kUnsupported;
  RejectionReason rejection_reason = RejectionReason::kNone;
};

struct AudioDecoderSupport {
  bool supported = false;
  AudioDecoderConfig config;
  ExecutionPath execution_path = ExecutionPath::kUnsupported;
  RejectionReason rejection_reason = RejectionReason::kNone;
};

struct VideoCodecCapability {
  bool hw_supported = false;
  bool sw_supported = false;
  bool hw_supports_10bit = false;
  bool sw_supports_10bit = false;
  uint32_t min_width = 16;
  uint32_t min_height = 16;
  uint32_t hw_max_width = 0;
  uint32_t hw_max_height = 0;
  uint64_t hw_max_pixels_per_frame = 0;
  double hw_max_framerate = 0.0;
  uint32_t sw_max_width = 0;
  uint32_t sw_max_height = 0;
  uint64_t sw_max_pixels_per_frame = 0;
  double sw_max_framerate = 0.0;
  bool hw_supports_temporal_svc = false;
  bool sw_supports_temporal_svc = false;
  bool sw_supports_spatial_svc = false;
};

class PrismWebCodecsHardwarePolicy {
 public:
  explicit PrismWebCodecsHardwarePolicy(HardwareProfile profile) noexcept;

  [[nodiscard]] const HardwareProfile& profile() const noexcept {
    return profile_;
  }

  [[nodiscard]] VideoEncoderSupport CheckVideoEncoderConfig(
      const VideoEncoderConfig& config) const;

  [[nodiscard]] VideoDecoderSupport CheckVideoDecoderConfig(
      const VideoDecoderConfig& config) const;

  [[nodiscard]] AudioEncoderSupport CheckAudioEncoderConfig(
      const AudioEncoderConfig& config) const;

  [[nodiscard]] AudioDecoderSupport CheckAudioDecoderConfig(
      const AudioDecoderConfig& config) const;

  [[nodiscard]] VideoCodecCapability GetVideoEncoderCapability(
      VideoCodecFamily family) const noexcept;
  [[nodiscard]] VideoCodecCapability GetVideoDecoderCapability(
      VideoCodecFamily family) const noexcept;

  [[nodiscard]] uint64_t CapabilityDigest() const noexcept;

 private:
  HardwareProfile profile_;
};

[[nodiscard]] std::string_view ToString(TargetOs os) noexcept;
[[nodiscard]] std::string_view ToString(GpuVendor vendor) noexcept;
[[nodiscard]] std::string_view ToString(GpuTier tier) noexcept;
[[nodiscard]] std::string_view ToString(ExecutionPath path) noexcept;
[[nodiscard]] std::string_view ToString(RejectionReason reason) noexcept;

[[nodiscard]] bool IsHardwareVideoCodecAllowedForOs(
    const std::string& os_family,
    const std::string& codec);
[[nodiscard]] int ClampMaxConcurrentDecoders(int raw_count) noexcept;
[[nodiscard]] uint64_t ClampVideoBitrateBps(uint64_t raw_bps) noexcept;

}  // namespace prism::webcodecs

#endif  // PRISM_WEBCODECS_PRISM_WEBCODECS_HARDWARE_H_
