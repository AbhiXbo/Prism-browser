// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_webcodecs_hardware.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace prism::webcodecs {

namespace {

[[nodiscard]] std::string_view TrimAsciiWhitespace(std::string_view s) noexcept {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' ||
                        s.front() == '\r' || s.front() == '\n')) {
    s.remove_prefix(1);
  }
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' ||
                        s.back() == '\r' || s.back() == '\n')) {
    s.remove_suffix(1);
  }
  return s;
}

[[nodiscard]] std::optional<uint32_t> ParseUnsignedDecimal(
    std::string_view token) noexcept {
  if (token.empty() || token.data() == nullptr) return std::nullopt;
  for (char c : token) {
    if (c < '0' || c > '9') return std::nullopt;
  }
  uint32_t value = 0;
  const char* begin = token.data();
  const char* end = token.data() + token.size();
  const auto res = std::from_chars(begin, end, value, 10);
  if (res.ec != std::errc{} || res.ptr != end) return std::nullopt;
  return value;
}

[[nodiscard]] std::optional<uint32_t> ParseHexByte(
    std::string_view token) noexcept {
  if (token.size() != 2) return std::nullopt;
  uint32_t value = 0;
  for (char c : token) {
    value <<= 4U;
    if (c >= '0' && c <= '9') {
      value |= static_cast<uint32_t>(c - '0');
    } else if (c >= 'a' && c <= 'f') {
      value |= static_cast<uint32_t>(10 + (c - 'a'));
    } else if (c >= 'A' && c <= 'F') {
      value |= static_cast<uint32_t>(10 + (c - 'A'));
    } else {
      return std::nullopt;
    }
  }
  return value;
}

constexpr std::size_t kMaxCodecStringBytes = 256U;
constexpr std::size_t kMaxCodecDotParts = 11U;

[[nodiscard]] std::vector<std::string_view> SplitByDot(std::string_view input) {
  std::vector<std::string_view> parts;
  std::size_t start = 0;
  while (start <= input.size()) {
    if (parts.size() >= kMaxCodecDotParts) {
      parts.push_back(input.substr(start));
      break;
    }
    const std::size_t dot = input.find('.', start);
    if (dot == std::string_view::npos) {
      parts.push_back(input.substr(start));
      break;
    }
    parts.push_back(input.substr(start, dot - start));
    start = dot + 1;
  }
  return parts;
}

[[nodiscard]] std::string HexByteLower(uint8_t value) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out(2, '0');
  out[0] = kHex[(value >> 4U) & 0x0FU];
  out[1] = kHex[value & 0x0FU];
  return out;
}

[[nodiscard]] std::string TwoDigitDecimal(uint32_t value) {
  std::string out;
  if (value < 10U) out.push_back('0');
  out += std::to_string(value);
  return out;
}

[[nodiscard]] std::optional<ParsedVideoCodec> ParseH264Codec(
    const std::vector<std::string_view>& parts) {
  if (parts.size() != 2 || parts[1].size() != 6) return std::nullopt;
  const auto profile_idc = ParseHexByte(parts[1].substr(0, 2));
  const auto constraint_flags = ParseHexByte(parts[1].substr(2, 2));
  const auto level_idc = ParseHexByte(parts[1].substr(4, 2));
  if (!profile_idc || !constraint_flags || !level_idc) return std::nullopt;
  if (*level_idc < 9U || *level_idc > 62U) return std::nullopt;

  ParsedVideoCodec out;
  out.family = VideoCodecFamily::kH264;
  out.level = static_cast<uint16_t>(*level_idc);
  out.bit_depth = 8;
  out.chroma_subsampling = 420;
  switch (*profile_idc) {
    case 0x42U: out.profile = VideoProfile::kH264Baseline; break;
    case 0x4DU: out.profile = VideoProfile::kH264Main; break;
    case 0x58U: out.profile = VideoProfile::kH264Extended; break;
    case 0x64U: out.profile = VideoProfile::kH264High; break;
    case 0x6EU: out.profile = VideoProfile::kH264High10; out.bit_depth = 10; break;
    case 0x7AU: out.profile = VideoProfile::kH264High422; out.bit_depth = 10; out.chroma_subsampling = 422; break;
    case 0xF4U: out.profile = VideoProfile::kH264High444; out.bit_depth = 10; out.chroma_subsampling = 444; break;
    default: return std::nullopt;
  }
  out.canonical_codec = std::string(parts[0]) + "." +
                        HexByteLower(static_cast<uint8_t>(*profile_idc)) +
                        HexByteLower(static_cast<uint8_t>(*constraint_flags)) +
                        HexByteLower(static_cast<uint8_t>(*level_idc));
  return out;
}

[[nodiscard]] std::optional<ParsedVideoCodec> ParseHevcCodec(
    const std::vector<std::string_view>& parts) {
  if (parts.size() < 4 || parts.size() > 10) return std::nullopt;
  std::string_view profile_token = parts[1];
  if (profile_token.empty()) return std::nullopt;
  if (profile_token.front() == 'A' || profile_token.front() == 'B' || profile_token.front() == 'C') {
    profile_token.remove_prefix(1);
  }
  const auto profile_idc = ParseUnsignedDecimal(profile_token);
  if (!profile_idc) return std::nullopt;
  if (parts[2].empty() || parts[2].size() > 8) return std::nullopt;
  for (char c : parts[2]) {
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
      return std::nullopt;
    }
  }
  if (parts[3].size() < 2) return std::nullopt;
  const char tier_char = parts[3].front();
  if (tier_char != 'L' && tier_char != 'H') return std::nullopt;
  const auto level_idc = ParseUnsignedDecimal(parts[3].substr(1));
  if (!level_idc || *level_idc < 30U || *level_idc > 186U) return std::nullopt;

  ParsedVideoCodec out;
  out.family = VideoCodecFamily::kHevc;
  out.level = static_cast<uint16_t>(*level_idc);
  out.high_tier = (tier_char == 'H');
  out.chroma_subsampling = 420;
  switch (*profile_idc) {
    case 1U: out.profile = VideoProfile::kHevcMain; out.bit_depth = 8; break;
    case 2U: out.profile = VideoProfile::kHevcMain10; out.bit_depth = 10; break;
    case 3U: out.profile = VideoProfile::kHevcMainStillPicture; out.bit_depth = 8; break;
    case 4U: out.profile = VideoProfile::kHevcRangeExtensions; out.bit_depth = 10; out.chroma_subsampling = 422; break;
    default: return std::nullopt;
  }
  out.canonical_codec = std::string(parts[0]) + "." + std::to_string(*profile_idc) +
                        "." + std::string(parts[2]) + "." + std::string(parts[3]);
  for (std::size_t i = 4; i < parts.size(); ++i) {
    out.canonical_codec.push_back('.');
    out.canonical_codec.append(parts[i]);
  }
  return out;
}

[[nodiscard]] std::optional<ParsedVideoCodec> ParseVp9Codec(
    const std::vector<std::string_view>& parts) {
  if (parts.size() < 4 || parts.size() > 9) return std::nullopt;
  if (parts[1].size() != 2 || parts[2].size() != 2 || parts[3].size() != 2) return std::nullopt;
  const auto profile_num = ParseUnsignedDecimal(parts[1]);
  const auto level_num = ParseUnsignedDecimal(parts[2]);
  const auto bit_depth = ParseUnsignedDecimal(parts[3]);
  if (!profile_num || !level_num || !bit_depth) return std::nullopt;
  if (*profile_num > 3U || *level_num < 10U || *level_num > 62U) return std::nullopt;
  if (*bit_depth != 8U && *bit_depth != 10U && *bit_depth != 12U) return std::nullopt;
  if ((*profile_num == 0U || *profile_num == 1U) && *bit_depth != 8U) return std::nullopt;
  if ((*profile_num == 2U || *profile_num == 3U) && *bit_depth == 8U) return std::nullopt;

  ParsedVideoCodec out;
  out.family = VideoCodecFamily::kVp9;
  out.bit_depth = static_cast<uint8_t>(*bit_depth);
  out.level = static_cast<uint16_t>(*level_num);
  switch (*profile_num) {
    case 0U: out.profile = VideoProfile::kVp9Profile0; out.chroma_subsampling = 420; break;
    case 1U: out.profile = VideoProfile::kVp9Profile1; out.chroma_subsampling = 444; break;
    case 2U: out.profile = VideoProfile::kVp9Profile2; out.chroma_subsampling = 420; break;
    case 3U: out.profile = VideoProfile::kVp9Profile3; out.chroma_subsampling = 444; break;
    default: return std::nullopt;
  }
  out.canonical_codec = "vp09." + TwoDigitDecimal(*profile_num) + "." +
                        TwoDigitDecimal(*level_num) + "." + TwoDigitDecimal(*bit_depth);
  for (std::size_t i = 4; i < parts.size(); ++i) {
    out.canonical_codec.push_back('.');
    out.canonical_codec.append(parts[i]);
  }
  return out;
}

[[nodiscard]] std::optional<ParsedVideoCodec> ParseAv1Codec(
    const std::vector<std::string_view>& parts) {
  if (parts.size() < 4 || parts.size() > 10) return std::nullopt;
  if (parts[1].size() != 1 || parts[2].size() != 3 || parts[3].size() != 2) return std::nullopt;
  const auto profile_num = ParseUnsignedDecimal(parts[1]);
  const auto level_idx = ParseUnsignedDecimal(parts[2].substr(0, 2));
  const char tier_char = parts[2][2];
  const auto bit_depth = ParseUnsignedDecimal(parts[3]);
  if (!profile_num || !level_idx || !bit_depth) return std::nullopt;
  if (*profile_num > 2U || *level_idx > 19U || (tier_char != 'M' && tier_char != 'H')) return std::nullopt;
  if (*bit_depth != 8U && *bit_depth != 10U && *bit_depth != 12U) return std::nullopt;
  if (*profile_num < 2U && *bit_depth == 12U) return std::nullopt;

  ParsedVideoCodec out;
  out.family = VideoCodecFamily::kAv1;
  out.bit_depth = static_cast<uint8_t>(*bit_depth);
  out.level = static_cast<uint16_t>(*level_idx);
  out.high_tier = (tier_char == 'H');
  switch (*profile_num) {
    case 0U: out.profile = VideoProfile::kAv1Main; out.chroma_subsampling = 420; break;
    case 1U: out.profile = VideoProfile::kAv1High; out.chroma_subsampling = 444; break;
    case 2U: out.profile = VideoProfile::kAv1Professional; out.chroma_subsampling = 422; break;
    default: return std::nullopt;
  }
  out.canonical_codec = "av01." + std::to_string(*profile_num) + "." +
                        TwoDigitDecimal(*level_idx) + tier_char + "." +
                        TwoDigitDecimal(*bit_depth);
  for (std::size_t i = 4; i < parts.size(); ++i) {
    out.canonical_codec.push_back('.');
    out.canonical_codec.append(parts[i]);
  }
  return out;
}

constexpr uint64_t kPixels4K = 3840ULL * 2160ULL;
constexpr uint64_t kPixels4K2304 = 4096ULL * 2304ULL;
constexpr uint64_t kPixels4KSquare = 4096ULL * 4096ULL;
constexpr uint64_t kPixels8K = 8192ULL * 4320ULL;

[[nodiscard]] VideoCodecCapability MakeSwEncoderBaseline(VideoCodecFamily family) noexcept {
  VideoCodecCapability cap{};
  cap.min_width = 16;
  cap.min_height = 16;
  switch (family) {
    case VideoCodecFamily::kH264:
      cap.sw_supported = true;
      cap.sw_supports_10bit = false;
      cap.sw_max_width = 3840;
      cap.sw_max_height = 2160;
      cap.sw_max_pixels_per_frame = kPixels4K;
      cap.sw_max_framerate = 60.0;
      cap.sw_supports_temporal_svc = true;
      break;
    case VideoCodecFamily::kHevc:
      cap.sw_supported = false;
      break;
    case VideoCodecFamily::kVp9:
    case VideoCodecFamily::kAv1:
      cap.sw_supported = true;
      cap.sw_supports_10bit = true;
      cap.sw_max_width = 4096;
      cap.sw_max_height = 2160;
      cap.sw_max_pixels_per_frame = kPixels4K2304;
      cap.sw_max_framerate = 60.0;
      cap.sw_supports_temporal_svc = true;
      cap.sw_supports_spatial_svc = true;
      break;
    case VideoCodecFamily::kUnknown:
      break;
  }
  return cap;
}

[[nodiscard]] VideoCodecCapability MakeSwDecoderBaseline(VideoCodecFamily family) noexcept {
  VideoCodecCapability cap{};
  cap.min_width = 16;
  cap.min_height = 16;
  switch (family) {
    case VideoCodecFamily::kH264:
      cap.sw_supported = true;
      cap.sw_supports_10bit = true;
      cap.sw_max_width = 4096;
      cap.sw_max_height = 4096;
      cap.sw_max_pixels_per_frame = kPixels4KSquare;
      cap.sw_max_framerate = 120.0;
      break;
    case VideoCodecFamily::kHevc:
      cap.sw_supported = false;
      break;
    case VideoCodecFamily::kVp9:
    case VideoCodecFamily::kAv1:
      cap.sw_supported = true;
      cap.sw_supports_10bit = true;
      cap.sw_max_width = 8192;
      cap.sw_max_height = 4320;
      cap.sw_max_pixels_per_frame = kPixels8K;
      cap.sw_max_framerate = 120.0;
      break;
    case VideoCodecFamily::kUnknown:
      break;
  }
  return cap;
}

[[nodiscard]] bool FitsBounds(uint32_t w, uint32_t h, double fps,
                              uint32_t max_w, uint32_t max_h,
                              uint64_t max_px, double max_fps) noexcept {
  if (w > max_w || h > max_h) return false;
  if (static_cast<uint64_t>(w) * static_cast<uint64_t>(h) > max_px) return false;
  if (!std::isfinite(fps) || !std::isfinite(max_fps) || fps <= 0.0 || fps > max_fps) {
    return false;
  }
  return true;
}

constexpr uint64_t kFnvOffset = 14695981039346656037ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

void MixU64(uint64_t& h, uint64_t v) noexcept {
  for (int i = 0; i < 8; ++i) {
    h ^= (v >> (i * 8)) & 0xFFULL;
    h *= kFnvPrime;
  }
}

}  // namespace

HardwareProfile NormalizeHardwareProfile(HardwareProfile profile) noexcept {
  if (profile.os != TargetOs::kWindows && profile.os != TargetOs::kMacOS &&
      profile.os != TargetOs::kLinux) {
    profile.os = TargetOs::kWindows;
  }
  if (profile.gpu_tier != GpuTier::kEntry &&
      profile.gpu_tier != GpuTier::kMidrange &&
      profile.gpu_tier != GpuTier::kHighEnd) {
    profile.gpu_tier = GpuTier::kMidrange;
  }
  if (!IsCoherentOsGpuPair(profile.os, profile.gpu_vendor)) {
    if (profile.os == TargetOs::kMacOS) {
      profile.gpu_vendor = GpuVendor::kApple;
    } else {
      profile.gpu_vendor = GpuVendor::kIntel;
    }
  }
  return profile;
}

std::optional<ParsedVideoCodec> ParseVideoCodecString(std::string_view codec) {
  const std::string_view trimmed = TrimAsciiWhitespace(codec);
  if (trimmed.empty() || trimmed.size() > kMaxCodecStringBytes) return std::nullopt;
  const auto parts = SplitByDot(trimmed);
  if (parts.empty()) return std::nullopt;
  if (parts[0] == "avc1" || parts[0] == "avc3") return ParseH264Codec(parts);
  if (parts[0] == "hvc1" || parts[0] == "hev1") return ParseHevcCodec(parts);
  if (parts[0] == "vp09") return ParseVp9Codec(parts);
  if (parts[0] == "av01") return ParseAv1Codec(parts);
  return std::nullopt;
}

std::optional<ParsedAudioCodec> ParseAudioCodecString(std::string_view codec) {
  const std::string_view trimmed = TrimAsciiWhitespace(codec);
  if (trimmed == "opus") {
    return ParsedAudioCodec{AudioCodecFamily::kOpus, AudioProfile::kOpus, "opus"};
  }
  if (trimmed == "mp4a.40.2" || trimmed == "mp4a.40.02") {
    return ParsedAudioCodec{AudioCodecFamily::kAac, AudioProfile::kAacLc, "mp4a.40.2"};
  }
  if (trimmed == "mp4a.40.5" || trimmed == "mp4a.40.05") {
    return ParsedAudioCodec{AudioCodecFamily::kAac, AudioProfile::kHeAac, "mp4a.40.5"};
  }
  if (trimmed == "mp4a.40.29") {
    return ParsedAudioCodec{AudioCodecFamily::kAac, AudioProfile::kHeAacV2, "mp4a.40.29"};
  }
  return std::nullopt;
}

ScalabilityMode ParseScalabilityMode(std::string_view mode) noexcept {
  if (mode.empty()) return ScalabilityMode::kNone;
  if (mode == "L1T1") return ScalabilityMode::kL1T1;
  if (mode == "L1T2") return ScalabilityMode::kL1T2;
  if (mode == "L1T3") return ScalabilityMode::kL1T3;
  if (mode == "L2T1") return ScalabilityMode::kL2T1;
  if (mode == "L2T2") return ScalabilityMode::kL2T2;
  if (mode == "L2T3") return ScalabilityMode::kL2T3;
  if (mode == "L3T1") return ScalabilityMode::kL3T1;
  if (mode == "L3T2") return ScalabilityMode::kL3T2;
  if (mode == "L3T3") return ScalabilityMode::kL3T3;
  return ScalabilityMode::kUnsupported;
}

std::string_view ScalabilityModeToString(ScalabilityMode mode) noexcept {
  switch (mode) {
    case ScalabilityMode::kNone: return "none";
    case ScalabilityMode::kL1T1: return "L1T1";
    case ScalabilityMode::kL1T2: return "L1T2";
    case ScalabilityMode::kL1T3: return "L1T3";
    case ScalabilityMode::kL2T1: return "L2T1";
    case ScalabilityMode::kL2T2: return "L2T2";
    case ScalabilityMode::kL2T3: return "L2T3";
    case ScalabilityMode::kL3T1: return "L3T1";
    case ScalabilityMode::kL3T2: return "L3T2";
    case ScalabilityMode::kL3T3: return "L3T3";
    case ScalabilityMode::kUnsupported: return "unsupported";
  }
  return "unsupported";
}

PrismWebCodecsHardwarePolicy::PrismWebCodecsHardwarePolicy(
    HardwareProfile profile) noexcept
    : profile_(NormalizeHardwareProfile(profile)) {}

VideoCodecCapability PrismWebCodecsHardwarePolicy::GetVideoEncoderCapability(
    VideoCodecFamily family) const noexcept {
  VideoCodecCapability cap = MakeSwEncoderBaseline(family);
  const bool is_linux = profile_.os == TargetOs::kLinux;
  const bool is_macos = profile_.os == TargetOs::kMacOS;
  const bool is_high = profile_.gpu_tier == GpuTier::kHighEnd;
  const bool is_mid = profile_.gpu_tier == GpuTier::kMidrange;

  switch (family) {
    case VideoCodecFamily::kH264:
      cap.hw_supported = !is_linux || profile_.gpu_vendor == GpuVendor::kIntel || is_high;
      if (cap.hw_supported) {
        cap.hw_max_width = is_high ? 4096 : 3840;
        cap.hw_max_height = is_high ? 2304 : 2160;
        cap.hw_max_pixels_per_frame = is_high ? kPixels4K2304 : kPixels4K;
        cap.hw_max_framerate = is_high ? 120.0 : 60.0;
        cap.hw_supports_temporal_svc = true;
      }
      break;
    case VideoCodecFamily::kHevc:
      cap.hw_supported = is_macos || (profile_.os == TargetOs::kWindows && (is_mid || is_high));
      if (cap.hw_supported) {
        cap.hw_supports_10bit = is_macos || is_high || profile_.gpu_vendor == GpuVendor::kNvidia;
        cap.hw_max_width = is_high ? 8192 : 4096;
        cap.hw_max_height = is_high ? 4320 : 2160;
        cap.hw_max_pixels_per_frame = is_high ? kPixels8K : kPixels4K2304;
        cap.hw_max_framerate = is_high ? 120.0 : 60.0;
        cap.hw_supports_temporal_svc = true;
      }
      break;
    case VideoCodecFamily::kVp9:
      cap.hw_supported = (!is_macos) && profile_.gpu_vendor == GpuVendor::kIntel && (is_mid || is_high);
      if (cap.hw_supported) {
        cap.hw_supports_10bit = is_high;
        cap.hw_max_width = 4096;
        cap.hw_max_height = 2160;
        cap.hw_max_pixels_per_frame = kPixels4K2304;
        cap.hw_max_framerate = 60.0;
        cap.hw_supports_temporal_svc = true;
      }
      break;
    case VideoCodecFamily::kAv1:
      // Deterministic AV1 HW encode: HighEnd discrete NVIDIA/AMD/Intel on Windows/Linux only.
      cap.hw_supported = (!is_macos) && is_high &&
                         (profile_.gpu_vendor == GpuVendor::kNvidia ||
                          profile_.gpu_vendor == GpuVendor::kAmd ||
                          profile_.gpu_vendor == GpuVendor::kIntel);
      if (cap.hw_supported) {
        cap.hw_supports_10bit = true;
        cap.hw_max_width = 4096;
        cap.hw_max_height = 2160;
        cap.hw_max_pixels_per_frame = kPixels4K2304;
        cap.hw_max_framerate = 60.0;
        cap.hw_supports_temporal_svc = true;
      }
      break;
    case VideoCodecFamily::kUnknown:
      break;
  }
  return cap;
}

VideoCodecCapability PrismWebCodecsHardwarePolicy::GetVideoDecoderCapability(
    VideoCodecFamily family) const noexcept {
  VideoCodecCapability cap = MakeSwDecoderBaseline(family);
  const bool is_macos = profile_.os == TargetOs::kMacOS;
  const bool is_high = profile_.gpu_tier == GpuTier::kHighEnd;
  const bool is_mid = profile_.gpu_tier == GpuTier::kMidrange;

  switch (family) {
    case VideoCodecFamily::kH264:
      cap.hw_supported = true;
      cap.hw_max_width = 4096;
      cap.hw_max_height = 2304;
      cap.hw_max_pixels_per_frame = kPixels4K2304;
      cap.hw_max_framerate = is_high ? 120.0 : 60.0;
      break;
    case VideoCodecFamily::kHevc:
      cap.hw_supported = is_macos || profile_.os == TargetOs::kWindows;
      if (cap.hw_supported) {
        cap.hw_supports_10bit = true;
        cap.hw_max_width = is_high ? 8192 : 4096;
        cap.hw_max_height = is_high ? 4320 : 2160;
        cap.hw_max_pixels_per_frame = is_high ? kPixels8K : kPixels4K2304;
        cap.hw_max_framerate = is_high ? 120.0 : 60.0;
      }
      break;
    case VideoCodecFamily::kVp9:
      cap.hw_supported = !is_macos || is_high;
      if (cap.hw_supported) {
        cap.hw_supports_10bit = is_mid || is_high;
        cap.hw_max_width = is_high ? 8192 : 4096;
        cap.hw_max_height = is_high ? 4320 : 2160;
        cap.hw_max_pixels_per_frame = is_high ? kPixels8K : kPixels4K2304;
        cap.hw_max_framerate = 60.0;
      }
      break;
    case VideoCodecFamily::kAv1:
      cap.hw_supported = is_high || (is_mid && profile_.gpu_vendor != GpuVendor::kApple);
      if (cap.hw_supported) {
        cap.hw_supports_10bit = true;
        cap.hw_max_width = is_high ? 8192 : 4096;
        cap.hw_max_height = is_high ? 4320 : 2160;
        cap.hw_max_pixels_per_frame = is_high ? kPixels8K : kPixels4K2304;
        cap.hw_max_framerate = 60.0;
      }
      break;
    case VideoCodecFamily::kUnknown:
      break;
  }
  return cap;
}

VideoEncoderSupport PrismWebCodecsHardwarePolicy::CheckVideoEncoderConfig(
    const VideoEncoderConfig& config) const {
  VideoEncoderSupport out{};
  out.config = config;

  const auto parsed = ParseVideoCodecString(config.codec);
  if (!parsed) {
    out.rejection_reason = RejectionReason::kInvalidCodecString;
    return out;
  }
  out.config.codec = parsed->canonical_codec;

  if (config.width < 16U || config.height < 16U || (config.width % 2U) != 0U ||
      (config.height % 2U) != 0U) {
    out.rejection_reason = RejectionReason::kInvalidDimensions;
    return out;
  }
  if (config.alpha == AlphaOption::kKeep && parsed->family != VideoCodecFamily::kVp9) {
    out.rejection_reason = RejectionReason::kUnsupportedAlphaMode;
    return out;
  }
  if (config.bitrate.has_value() && (*config.bitrate < 10000ULL || *config.bitrate > 500000000ULL)) {
    out.rejection_reason = RejectionReason::kBitrateOutOfRange;
    return out;
  }

  const double fps = config.framerate.value_or(30.0);
  if (!(fps > 0.0) || !std::isfinite(fps)) {
    out.rejection_reason = RejectionReason::kFramerateExceedsProfileLimit;
    return out;
  }

  ScalabilityMode svc = ScalabilityMode::kNone;
  if (config.scalability_mode.has_value()) {
    svc = ParseScalabilityMode(*config.scalability_mode);
    if (svc == ScalabilityMode::kUnsupported) {
      out.rejection_reason = RejectionReason::kUnsupportedScalabilityMode;
      return out;
    }
  }
  const bool needs_spatial = (svc >= ScalabilityMode::kL2T1 && svc <= ScalabilityMode::kL3T3);
  const bool needs_10bit = (parsed->bit_depth >= 10U);

  const VideoCodecCapability cap = GetVideoEncoderCapability(parsed->family);
  const bool hw_ok = cap.hw_supported && (!needs_10bit || cap.hw_supports_10bit) &&
                     !needs_spatial &&
                     FitsBounds(config.width, config.height, fps,
                                cap.hw_max_width, cap.hw_max_height,
                                cap.hw_max_pixels_per_frame, cap.hw_max_framerate);
  const bool sw_ok = cap.sw_supported && (!needs_10bit || cap.sw_supports_10bit) &&
                     (!needs_spatial || cap.sw_supports_spatial_svc) &&
                     FitsBounds(config.width, config.height, fps,
                                cap.sw_max_width, cap.sw_max_height,
                                cap.sw_max_pixels_per_frame, cap.sw_max_framerate);

  if (config.hardware_acceleration == HardwareAcceleration::kPreferHardware) {
    if (hw_ok) {
      out.supported = true;
      out.execution_path = ExecutionPath::kSyntheticHardware;
      return out;
    }
    out.rejection_reason = RejectionReason::kHardwareAccelerationUnavailable;
    return out;
  }
  if (config.hardware_acceleration == HardwareAcceleration::kPreferSoftware) {
    if (sw_ok) {
      out.supported = true;
      out.execution_path = ExecutionPath::kSyntheticSoftware;
      return out;
    }
    out.rejection_reason = RejectionReason::kSoftwareCodecUnavailable;
    return out;
  }
  if (hw_ok) {
    out.supported = true;
    out.execution_path = ExecutionPath::kSyntheticHardware;
    return out;
  }
  if (sw_ok) {
    out.supported = true;
    out.execution_path = ExecutionPath::kSyntheticSoftware;
    return out;
  }
  out.rejection_reason = RejectionReason::kDimensionsExceedProfileLimit;
  return out;
}

VideoDecoderSupport PrismWebCodecsHardwarePolicy::CheckVideoDecoderConfig(
    const VideoDecoderConfig& config) const {
  VideoDecoderSupport out{};
  out.config = config;

  const auto parsed = ParseVideoCodecString(config.codec);
  if (!parsed) {
    out.rejection_reason = RejectionReason::kInvalidCodecString;
    return out;
  }
  out.config.codec = parsed->canonical_codec;

  const uint32_t w = config.coded_width.value_or(1920U);
  const uint32_t h = config.coded_height.value_or(1080U);
  if (w < 16U || h < 16U) {
    out.rejection_reason = RejectionReason::kInvalidDimensions;
    return out;
  }
  const bool needs_10bit = (parsed->bit_depth >= 10U);
  const VideoCodecCapability cap = GetVideoDecoderCapability(parsed->family);
  const bool hw_ok = cap.hw_supported && (!needs_10bit || cap.hw_supports_10bit) &&
                     FitsBounds(w, h, 60.0, cap.hw_max_width, cap.hw_max_height,
                                cap.hw_max_pixels_per_frame, cap.hw_max_framerate);
  const bool sw_ok = cap.sw_supported && (!needs_10bit || cap.sw_supports_10bit) &&
                     FitsBounds(w, h, 60.0, cap.sw_max_width, cap.sw_max_height,
                                cap.sw_max_pixels_per_frame, cap.sw_max_framerate);

  if (config.hardware_acceleration == HardwareAcceleration::kPreferHardware) {
    if (hw_ok) {
      out.supported = true;
      out.execution_path = ExecutionPath::kSyntheticHardware;
      return out;
    }
    out.rejection_reason = RejectionReason::kHardwareAccelerationUnavailable;
    return out;
  }
  if (config.hardware_acceleration == HardwareAcceleration::kPreferSoftware) {
    if (sw_ok) {
      out.supported = true;
      out.execution_path = ExecutionPath::kSyntheticSoftware;
      return out;
    }
    out.rejection_reason = RejectionReason::kSoftwareCodecUnavailable;
    return out;
  }
  if (hw_ok) {
    out.supported = true;
    out.execution_path = ExecutionPath::kSyntheticHardware;
    return out;
  }
  if (sw_ok) {
    out.supported = true;
    out.execution_path = ExecutionPath::kSyntheticSoftware;
    return out;
  }
  out.rejection_reason = RejectionReason::kUnsupportedProfileOrBitDepth;
  return out;
}

AudioEncoderSupport PrismWebCodecsHardwarePolicy::CheckAudioEncoderConfig(
    const AudioEncoderConfig& config) const {
  AudioEncoderSupport out{};
  out.config = config;
  const auto parsed = ParseAudioCodecString(config.codec);
  if (!parsed) {
    out.rejection_reason = RejectionReason::kInvalidCodecString;
    return out;
  }
  out.config.codec = parsed->canonical_codec;
  if (config.number_of_channels == 0U || config.number_of_channels > 8U) {
    out.rejection_reason = RejectionReason::kInvalidChannelCount;
    return out;
  }
  if (parsed->family == AudioCodecFamily::kOpus) {
    static constexpr std::array<uint32_t, 5> kOpusRates = {8000, 12000, 16000, 24000, 48000};
    if (std::find(kOpusRates.begin(), kOpusRates.end(), config.sample_rate) == kOpusRates.end()) {
      out.rejection_reason = RejectionReason::kInvalidSampleRate;
      return out;
    }
    out.supported = true;
    out.execution_path = ExecutionPath::kSyntheticSoftware;
    return out;
  }
  // AAC encoder: supported via OS media foundation on Windows/macOS, not on Linux.
  if (parsed->family != AudioCodecFamily::kAac || profile_.os == TargetOs::kLinux) {
    out.rejection_reason = RejectionReason::kUnsupportedCodecFamily;
    return out;
  }
  if (config.sample_rate != 44100U && config.sample_rate != 48000U) {
    out.rejection_reason = RejectionReason::kInvalidSampleRate;
    return out;
  }
  out.supported = true;
  out.execution_path = ExecutionPath::kSyntheticHardware;
  return out;
}

AudioDecoderSupport PrismWebCodecsHardwarePolicy::CheckAudioDecoderConfig(
    const AudioDecoderConfig& config) const {
  AudioDecoderSupport out{};
  out.config = config;
  const auto parsed = ParseAudioCodecString(config.codec);
  if (!parsed) {
    out.rejection_reason = RejectionReason::kInvalidCodecString;
    return out;
  }
  out.config.codec = parsed->canonical_codec;
  if (config.number_of_channels == 0U || config.number_of_channels > 8U) {
    out.rejection_reason = RejectionReason::kInvalidChannelCount;
    return out;
  }
  if (config.sample_rate < 8000U || config.sample_rate > 96000U) {
    out.rejection_reason = RejectionReason::kInvalidSampleRate;
    return out;
  }
  out.supported = true;
  out.execution_path = ExecutionPath::kSyntheticSoftware;
  return out;
}

uint64_t PrismWebCodecsHardwarePolicy::CapabilityDigest() const noexcept {
  uint64_t h = kFnvOffset;
  MixU64(h, static_cast<uint64_t>(profile_.os));
  MixU64(h, static_cast<uint64_t>(profile_.gpu_vendor));
  MixU64(h, static_cast<uint64_t>(profile_.gpu_tier));
  for (VideoCodecFamily fam : {VideoCodecFamily::kH264, VideoCodecFamily::kHevc,
                               VideoCodecFamily::kVp9, VideoCodecFamily::kAv1}) {
    const auto enc = GetVideoEncoderCapability(fam);
    const auto dec = GetVideoDecoderCapability(fam);
    MixU64(h, (enc.hw_supported ? 1ULL : 0ULL) | (enc.sw_supported ? 2ULL : 0ULL) |
                  (enc.hw_supports_10bit ? 4ULL : 0ULL));
    MixU64(h, enc.hw_max_pixels_per_frame);
    MixU64(h, (dec.hw_supported ? 1ULL : 0ULL) | (dec.sw_supported ? 2ULL : 0ULL));
    MixU64(h, dec.hw_max_pixels_per_frame);
  }
  return h;
}

std::string_view ToString(TargetOs os) noexcept {
  switch (os) {
    case TargetOs::kWindows: return "windows";
    case TargetOs::kMacOS: return "macos";
    case TargetOs::kLinux: return "linux";
  }
  return "unknown";
}

std::string_view ToString(GpuVendor vendor) noexcept {
  switch (vendor) {
    case GpuVendor::kNvidia: return "nvidia";
    case GpuVendor::kAmd: return "amd";
    case GpuVendor::kApple: return "apple";
    case GpuVendor::kIntel: return "intel";
  }
  return "unknown";
}

std::string_view ToString(GpuTier tier) noexcept {
  switch (tier) {
    case GpuTier::kEntry: return "entry";
    case GpuTier::kMidrange: return "midrange";
    case GpuTier::kHighEnd: return "highend";
  }
  return "unknown";
}

std::string_view ToString(ExecutionPath path) noexcept {
  switch (path) {
    case ExecutionPath::kUnsupported: return "unsupported";
    case ExecutionPath::kSyntheticHardware: return "synthetic_hardware";
    case ExecutionPath::kSyntheticSoftware: return "synthetic_software";
  }
  return "unsupported";
}

std::string_view ToString(RejectionReason reason) noexcept {
  switch (reason) {
    case RejectionReason::kNone: return "none";
    case RejectionReason::kInvalidCodecString: return "invalid_codec_string";
    case RejectionReason::kUnsupportedCodecFamily: return "unsupported_codec_family";
    case RejectionReason::kUnsupportedProfileOrBitDepth: return "unsupported_profile_or_bit_depth";
    case RejectionReason::kInvalidDimensions: return "invalid_dimensions";
    case RejectionReason::kDimensionsExceedProfileLimit: return "dimensions_exceed_profile_limit";
    case RejectionReason::kFramerateExceedsProfileLimit: return "framerate_exceeds_profile_limit";
    case RejectionReason::kBitrateOutOfRange: return "bitrate_out_of_range";
    case RejectionReason::kHardwareAccelerationUnavailable: return "hardware_acceleration_unavailable";
    case RejectionReason::kSoftwareCodecUnavailable: return "software_codec_unavailable";
    case RejectionReason::kUnsupportedAlphaMode: return "unsupported_alpha_mode";
    case RejectionReason::kUnsupportedScalabilityMode: return "unsupported_scalability_mode";
    case RejectionReason::kInvalidSampleRate: return "invalid_sample_rate";
    case RejectionReason::kInvalidChannelCount: return "invalid_channel_count";
  }
  return "unknown";
}

namespace {

[[nodiscard]] std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (char c : input) {
    if (c >= 'A' && c <= 'Z') {
      out.push_back(static_cast<char>(c - 'A' + 'a'));
    } else {
      out.push_back(c);
    }
  }
  return out;
}

[[nodiscard]] std::optional<TargetOs> ParseOsFamily(std::string_view os_family) {
  const std::string_view trimmed = TrimAsciiWhitespace(os_family);
  if (trimmed.empty() || trimmed.size() > 16U) return std::nullopt;
  const std::string normalized = ToLowerAscii(trimmed);
  if (normalized == "windows" || normalized == "win" ||
      normalized == "win32" || normalized == "win64") {
    return TargetOs::kWindows;
  }
  if (normalized == "macos" || normalized == "darwin" ||
      normalized == "mac" || normalized == "osx") {
    return TargetOs::kMacOS;
  }
  if (normalized == "linux") {
    return TargetOs::kLinux;
  }
  return std::nullopt;
}

enum class NormalizedVideoCodec : uint8_t {
  kUnknown = 0,
  kVp8 = 1,
  kVp9 = 2,
  kAv1 = 3,
  kH264 = 4,
  kHevc = 5,
};

[[nodiscard]] NormalizedVideoCodec ParseHardwareVideoCodecName(
    std::string_view codec) {
  const std::string_view trimmed = TrimAsciiWhitespace(codec);
  if (trimmed.empty() || trimmed.size() > kMaxCodecStringBytes) {
    return NormalizedVideoCodec::kUnknown;
  }
  const std::string lower = ToLowerAscii(trimmed);
  if (lower == "vp8") {
    return NormalizedVideoCodec::kVp8;
  }
  if (lower == "vp9" || lower == "vp09") {
    return NormalizedVideoCodec::kVp9;
  }
  if (lower == "av1" || lower == "av01") {
    return NormalizedVideoCodec::kAv1;
  }
  if (lower == "h264" || lower == "h.264" || lower == "avc" ||
      lower == "avc1" || lower == "avc3") {
    return NormalizedVideoCodec::kH264;
  }
  if (lower == "hevc" || lower == "h265" || lower == "h.265" ||
      lower == "hvc1" || lower == "hev1") {
    return NormalizedVideoCodec::kHevc;
  }
  if (const auto parsed = ParseVideoCodecString(trimmed)) {
    switch (parsed->family) {
      case VideoCodecFamily::kH264:
        return NormalizedVideoCodec::kH264;
      case VideoCodecFamily::kHevc:
        return NormalizedVideoCodec::kHevc;
      case VideoCodecFamily::kVp9:
        return NormalizedVideoCodec::kVp9;
      case VideoCodecFamily::kAv1:
        return NormalizedVideoCodec::kAv1;
      case VideoCodecFamily::kUnknown:
        return NormalizedVideoCodec::kUnknown;
    }
  }
  return NormalizedVideoCodec::kUnknown;
}

}  // namespace

bool IsHardwareVideoCodecAllowedForOs(const std::string& os_family,
                                      const std::string& codec) {
  const auto target_os = ParseOsFamily(os_family);
  if (!target_os) {
    return false;
  }
  const NormalizedVideoCodec normalized_codec =
      ParseHardwareVideoCodecName(codec);
  if (normalized_codec == NormalizedVideoCodec::kUnknown) {
    return false;
  }
  switch (*target_os) {
    case TargetOs::kWindows:
      return true;
    case TargetOs::kMacOS:
      return normalized_codec != NormalizedVideoCodec::kVp8;
    case TargetOs::kLinux:
      return normalized_codec != NormalizedVideoCodec::kHevc;
  }
  return false;
}

int ClampMaxConcurrentDecoders(int raw_count) noexcept {
  return std::clamp(raw_count, 1, 4);
}

uint64_t ClampVideoBitrateBps(uint64_t raw_bps) noexcept {
  if (raw_bps < 8000000ULL) {
    return 2000000ULL;
  }
  if (raw_bps < 25000000ULL) {
    return 8000000ULL;
  }
  if (raw_bps < 50000000ULL) {
    return 25000000ULL;
  }
  return 50000000ULL;
}

}  // namespace prism::webcodecs
