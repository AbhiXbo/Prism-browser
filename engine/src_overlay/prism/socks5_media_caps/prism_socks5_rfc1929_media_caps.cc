// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Prism Browser Authors. All rights reserved.
// Prism Browser v16.0.0 (Wave 13)

#include "prism_socks5_rfc1929_media_caps.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace prism::socks5_media_caps {

namespace {

void SecureWipeString(std::string& value) noexcept {
  if (!value.empty()) {
    volatile std::uint8_t* ptr = reinterpret_cast<volatile std::uint8_t*>(value.data());
    for (std::size_t i = 0; i < value.size(); ++i) ptr[i] = 0;
  }
  value.clear();
  value.shrink_to_fit();
}

void SecureWipeBytes(std::vector<std::uint8_t>& value) noexcept {
  if (!value.empty()) {
    volatile std::uint8_t* ptr = value.data();
    for (std::size_t i = 0; i < value.size(); ++i) ptr[i] = 0;
  }
  value.clear();
}

[[nodiscard]] bool ContainsCI(std::string_view hay, std::string_view needle) noexcept {
  if (needle.empty() || needle.size() > hay.size()) return false;
  for (std::size_t i = 0; i + needle.size() <= hay.size(); ++i) {
    bool ok = true;
    for (std::size_t j = 0; j < needle.size(); ++j) {
      if (std::tolower(static_cast<unsigned char>(hay[i + j])) !=
          std::tolower(static_cast<unsigned char>(needle[j]))) {
        ok = false;
        break;
      }
    }
    if (ok) return true;
  }
  return false;
}

[[nodiscard]] bool DefaultTierSupportsHwCodec(DeclaredOs os, GpuTier tier, VideoCodec codec) noexcept {
  if (tier == GpuTier::kSoftwareOrVirtual || codec == VideoCodec::kUnknown) return false;
  if (tier == GpuTier::kAppleSilicon) {
    return os == DeclaredOs::kMacOS &&
           (codec == VideoCodec::kH264 || codec == VideoCodec::kHEVC ||
            codec == VideoCodec::kVP9 || codec == VideoCodec::kAV1);
  }
  if (tier == GpuTier::kIntegratedLegacy) {
    return codec == VideoCodec::kH264 || codec == VideoCodec::kVP9 ||
           (codec == VideoCodec::kHEVC && os != DeclaredOs::kLinux);
  }
  return codec == VideoCodec::kH264 || codec == VideoCodec::kVP9 ||
         codec == VideoCodec::kHEVC || codec == VideoCodec::kAV1;
}

[[nodiscard]] bool DisplaysOverlap(const NormalizedDisplay& a, const NormalizedDisplay& b) noexcept {
  const std::int64_t ar = static_cast<std::int64_t>(a.left) + a.width;
  const std::int64_t ab = static_cast<std::int64_t>(a.top) + a.height;
  const std::int64_t br = static_cast<std::int64_t>(b.left) + b.width;
  const std::int64_t bb = static_cast<std::int64_t>(b.top) + b.height;
  return a.left < br && b.left < ar && a.top < bb && b.top < ab;
}

}  // namespace

const char* ToString(Socks5AuthError error) noexcept {
  switch (error) {
    case Socks5AuthError::kNone: return "OK";
    case Socks5AuthError::kEmptyUsername: return "EMPTY_USERNAME";
    case Socks5AuthError::kEmptyPassword: return "EMPTY_PASSWORD";
    case Socks5AuthError::kUsernameTooLong: return "USERNAME_TOO_LONG";
    case Socks5AuthError::kPasswordTooLong: return "PASSWORD_TOO_LONG";
    case Socks5AuthError::kTruncatedFrame: return "TRUNCATED_FRAME";
    case Socks5AuthError::kTrailingBytes: return "TRAILING_BYTES";
    case Socks5AuthError::kInvalidSocksVersion: return "INVALID_SOCKS_VERSION";
    case Socks5AuthError::kInvalidGreetingSelection: return "INVALID_GREETING_SELECTION";
    case Socks5AuthError::kInvalidSubnegotiationVersion: return "INVALID_SUBNEGOTIATION_VERSION";
    case Socks5AuthError::kAuthenticationRejected: return "AUTHENTICATION_REJECTED";
  }
  return "UNKNOWN";
}

Socks5AuthError Socks5Credentials::Validate(bool allow_empty_password) const noexcept {
  if (username.empty()) return Socks5AuthError::kEmptyUsername;
  if (username.size() > kRfc1929MaxFieldLength) return Socks5AuthError::kUsernameTooLong;
  if (!allow_empty_password && password.empty()) return Socks5AuthError::kEmptyPassword;
  if (password.size() > kRfc1929MaxFieldLength) return Socks5AuthError::kPasswordTooLong;
  return Socks5AuthError::kNone;
}

bool Socks5Credentials::IsValid(bool allow_empty_password) const noexcept {
  return Validate(allow_empty_password) == Socks5AuthError::kNone;
}

void Socks5Credentials::SecureWipe() noexcept {
  SecureWipeString(username);
  SecureWipeString(password);
}

void DecodedRfc1929Request::SecureWipe() noexcept {
  version = 0;
  SecureWipeString(username);
  SecureWipeString(password);
}

std::vector<std::uint8_t> EncodeSocks5Greeting(bool offer_userpass_auth) {
  if (offer_userpass_auth) {
    return {kSocks5Version, 0x02, kSocks5MethodNoAuth, kSocks5MethodUserPass};
  }
  return {kSocks5Version, 0x01, kSocks5MethodNoAuth};
}

Socks5AuthError ValidateSocks5GreetingSelection(std::span<const std::uint8_t> reply,
                                                bool userpass_offered,
                                                std::uint8_t& selected_method) noexcept {
  selected_method = kSocks5MethodNoAcceptable;
  if (reply.size() < 2) return Socks5AuthError::kTruncatedFrame;
  if (reply.size() > 2) return Socks5AuthError::kTrailingBytes;
  if (reply[0] != kSocks5Version) return Socks5AuthError::kInvalidSocksVersion;
  if (reply[1] == kSocks5MethodNoAuth || (reply[1] == kSocks5MethodUserPass && userpass_offered)) {
    selected_method = reply[1];
    return Socks5AuthError::kNone;
  }
  return Socks5AuthError::kInvalidGreetingSelection;
}

Socks5AuthError EncodeRfc1929AuthRequest(const Socks5Credentials& credentials,
                                         std::vector<std::uint8_t>& out_frame,
                                         bool allow_empty_password) {
  SecureWipeBytes(out_frame);
  const auto err = credentials.Validate(allow_empty_password);
  if (err != Socks5AuthError::kNone) return err;
  out_frame.reserve(3U + credentials.username.size() + credentials.password.size());
  out_frame.push_back(kRfc1929SubnegotiationVersion);
  out_frame.push_back(static_cast<std::uint8_t>(credentials.username.size()));
  out_frame.insert(out_frame.end(), credentials.username.begin(), credentials.username.end());
  out_frame.push_back(static_cast<std::uint8_t>(credentials.password.size()));
  out_frame.insert(out_frame.end(), credentials.password.begin(), credentials.password.end());
  return Socks5AuthError::kNone;
}

Socks5AuthError DecodeRfc1929AuthRequest(std::span<const std::uint8_t> frame,
                                         DecodedRfc1929Request& out_request,
                                         bool allow_empty_password) {
  out_request.SecureWipe();
  if (frame.size() < 3) return Socks5AuthError::kTruncatedFrame;
  if (frame[0] != kRfc1929SubnegotiationVersion) return Socks5AuthError::kInvalidSubnegotiationVersion;
  const std::size_t ulen = frame[1];
  if (ulen < kRfc1929MinFieldLength) return Socks5AuthError::kEmptyUsername;
  if (frame.size() < 2U + ulen + 1U) return Socks5AuthError::kTruncatedFrame;
  const std::size_t plen_off = 2U + ulen;
  const std::size_t plen = frame[plen_off];
  if (!allow_empty_password && plen < kRfc1929MinFieldLength) return Socks5AuthError::kEmptyPassword;
  const std::size_t expected = plen_off + 1U + plen;
  if (frame.size() < expected) return Socks5AuthError::kTruncatedFrame;
  if (frame.size() > expected) return Socks5AuthError::kTrailingBytes;
  out_request.version = frame[0];
  out_request.username.assign(reinterpret_cast<const char*>(frame.data() + 2U), ulen);
  if (plen > 0U) {
    out_request.password.assign(reinterpret_cast<const char*>(frame.data() + plen_off + 1U), plen);
  }
  return Socks5AuthError::kNone;
}

std::array<std::uint8_t, kRfc1929ResponseLength> EncodeRfc1929AuthResponse(
    std::uint8_t status) noexcept {
  return {kRfc1929SubnegotiationVersion, status};
}

Rfc1929ValidationResult ValidateRfc1929AuthResponse(
    std::span<const std::uint8_t> frame) noexcept {
  Rfc1929ValidationResult r{};
  if (frame.size() < kRfc1929ResponseLength) {
    r.error = Socks5AuthError::kTruncatedFrame;
    return r;
  }
  if (frame.size() > kRfc1929ResponseLength) {
    r.error = Socks5AuthError::kTrailingBytes;
    return r;
  }
  r.observed_version = frame[0];
  r.observed_status = frame[1];
  if (frame[0] != kRfc1929SubnegotiationVersion) {
    r.error = Socks5AuthError::kInvalidSubnegotiationVersion;
    return r;
  }
  if (frame[1] != kRfc1929StatusSuccess) {
    r.error = Socks5AuthError::kAuthenticationRejected;
    return r;
  }
  r.authenticated = true;
  return r;
}

Socks5SafeAuditEvent BuildSafeAuditEvent(const Rfc1929ValidationResult& result,
                                         std::size_t frame_bytes) noexcept {
  Socks5SafeAuditEvent ev{};
  ev.error = result.error;
  ev.wire_version = result.observed_version;
  ev.wire_status = result.observed_status;
  ev.frame_bytes = frame_bytes;
  ev.event_name = result.authenticated ? "SOCKS5_AUTH_SUCCEEDED" : "SOCKS5_AUTH_FAILED";
  return ev;
}

std::string FormatSafeAuditEvent(const Socks5SafeAuditEvent& event) {
  const char* name =
      (event.event_name != nullptr) ? event.event_name : "SOCKS5_AUTH_UNKNOWN";
  std::ostringstream oss;
  oss << name << " err=" << ToString(event.error)
      << " ver=" << static_cast<unsigned>(event.wire_version)
      << " status=" << static_cast<unsigned>(event.wire_status)
      << " bytes=" << event.frame_bytes;
  return oss.str();
}

bool IsSoftwareOrVirtualRenderer(std::string_view renderer_string) noexcept {
  return ContainsCI(renderer_string, "swiftshader") ||
         ContainsCI(renderer_string, "llvmpipe") ||
         ContainsCI(renderer_string, "basic render driver") ||
         ContainsCI(renderer_string, "vmware") ||
         ContainsCI(renderer_string, "softpipe");
}

GpuTier ResolveEffectiveGpuTier(const HardwareDecodeProfile& profile) noexcept {
  if (IsSoftwareOrVirtualRenderer(profile.renderer_string)) {
    return GpuTier::kSoftwareOrVirtual;
  }
  if (profile.gpu_tier == GpuTier::kAppleSilicon && profile.os != DeclaredOs::kMacOS) {
    return GpuTier::kIntegratedModern;
  }
  return profile.gpu_tier;
}

VideoCodec ParseVideoCodecFromMime(std::string_view content_type) noexcept {
  if (ContainsCI(content_type, "avc1") || ContainsCI(content_type, "avc3")) return VideoCodec::kH264;
  if (ContainsCI(content_type, "vp09") || ContainsCI(content_type, "vp9")) return VideoCodec::kVP9;
  if (ContainsCI(content_type, "vp8")) return VideoCodec::kVP8;
  if (ContainsCI(content_type, "hvc1") || ContainsCI(content_type, "hev1")) return VideoCodec::kHEVC;
  if (ContainsCI(content_type, "av01")) return VideoCodec::kAV1;
  return VideoCodec::kUnknown;
}

MediaCapabilitiesDecodingInfo EvaluateDecodingInfo(
    const HardwareDecodeProfile& profile,
    const VideoDecodingConfig& config) noexcept {
  MediaCapabilitiesDecodingInfo info{};
  if (!config.host_decoder_supported || config.codec == VideoCodec::kUnknown ||
      config.width == 0 || config.height == 0 ||
      !std::isfinite(config.framerate) || config.framerate <= 0.0) {
    return info;
  }
  info.supported = true;
  const GpuTier tier = ResolveEffectiveGpuTier(profile);
  const bool hw = DefaultTierSupportsHwCodec(profile.os, tier, config.codec);
  if (tier == GpuTier::kSoftwareOrVirtual) {
    constexpr double kMaxSoftwarePixelsPerSec = 1920.0 * 1080.0 * 60.0;
    const double px_sec = static_cast<double>(config.width) *
                          static_cast<double>(config.height) * config.framerate;
    info.smooth = std::isfinite(px_sec) && (px_sec <= kMaxSoftwarePixelsPerSec);
    info.power_efficient = false;
    return info;
  }
  info.smooth = true;
  info.power_efficient = hw && config.width <= 7680U && config.height <= 4320U;
  return info;
}

bool ResolveScreenIsExtended(std::size_t display_count,
                             std::optional<bool> declared_is_extended) noexcept {
  if (display_count > 1U) return true;
  return declared_is_extended.value_or(false);
}

DisplayLayoutError NormalizeHeadlessDisplayLayout(
    std::span<const RawDisplaySpec> raw_displays,
    std::optional<bool> declared_is_extended,
    NormalizedDisplayLayout& out_layout,
    bool normalize_primary_to_origin,
    bool reject_overlaps) {
  out_layout = NormalizedDisplayLayout{};
  if (raw_displays.empty()) return DisplayLayoutError::kEmptyDisplayList;
  if (raw_displays.size() > kMaxHeadlessDisplays) return DisplayLayoutError::kTooManyDisplays;

  std::size_t primary_idx = raw_displays.size();
  std::size_t primary_count = 0;
  for (std::size_t i = 0; i < raw_displays.size(); ++i) {
    const auto& d = raw_displays[i];
    if (d.width <= 0 || d.height <= 0 ||
        d.width > kMaxDisplayCoord || d.height > kMaxDisplayCoord) {
      return DisplayLayoutError::kInvalidDimensions;
    }
    if (d.left < kMinDisplayCoord || d.left > kMaxDisplayCoord ||
        d.top < kMinDisplayCoord || d.top > kMaxDisplayCoord) {
      return DisplayLayoutError::kInvalidCoordinates;
    }
    if (d.avail_width < 0 || d.avail_height < 0) {
      return DisplayLayoutError::kInvalidWorkArea;
    }
    const std::int64_t eff_avail_w = (d.avail_width > 0) ? d.avail_width : d.width;
    const std::int64_t eff_avail_h = (d.avail_height > 0) ? d.avail_height : d.height;
    const std::int64_t eff_avail_l = d.avail_left.value_or(d.left);
    const std::int64_t eff_avail_t = d.avail_top.value_or(d.top);
    if (eff_avail_w > d.width || eff_avail_h > d.height ||
        eff_avail_l < d.left || eff_avail_t < d.top ||
        eff_avail_l + eff_avail_w > static_cast<std::int64_t>(d.left) + d.width ||
        eff_avail_t + eff_avail_h > static_cast<std::int64_t>(d.top) + d.height) {
      return DisplayLayoutError::kInvalidWorkArea;
    }
    if (!std::isfinite(d.device_pixel_ratio) ||
        d.device_pixel_ratio < 1.0 || d.device_pixel_ratio > 8.0) {
      return DisplayLayoutError::kInvalidScaleFactor;
    }
    if (d.color_depth != 24 && d.color_depth != 30) {
      return DisplayLayoutError::kInvalidColorDepth;
    }
    if (d.is_primary) {
      primary_idx = i;
      ++primary_count;
    }
  }
  if (primary_count != 1U) return DisplayLayoutError::kPrimaryCountMismatch;
  if (declared_is_extended.has_value() && *declared_is_extended == false &&
      raw_displays.size() > 1U) {
    return DisplayLayoutError::kExtendedFlagContradiction;
  }

  const bool is_ext = ResolveScreenIsExtended(raw_displays.size(), declared_is_extended);
  const std::int32_t dx = normalize_primary_to_origin ? raw_displays[primary_idx].left : 0;
  const std::int32_t dy = normalize_primary_to_origin ? raw_displays[primary_idx].top : 0;

  auto make_norm = [&](std::size_t idx, std::uint32_t id) {
    const auto& r = raw_displays[idx];
    NormalizedDisplay n{};
    n.display_id = id;
    n.left = r.left - dx;
    n.top = r.top - dy;
    n.width = r.width;
    n.height = r.height;
    n.avail_left = r.avail_left.value_or(r.left) - dx;
    n.avail_top = r.avail_top.value_or(r.top) - dy;
    n.avail_width = r.avail_width > 0 ? r.avail_width : r.width;
    n.avail_height = r.avail_height > 0 ? r.avail_height : r.height;
    n.device_pixel_ratio = r.device_pixel_ratio;
    n.color_depth = r.color_depth;
    n.is_primary = r.is_primary;
    n.is_extended = is_ext;
    n.label = r.label;
    return n;
  };

  out_layout.displays.push_back(make_norm(primary_idx, 1U));
  std::uint32_t next_id = 2U;
  for (std::size_t i = 0; i < raw_displays.size(); ++i) {
    if (i != primary_idx) out_layout.displays.push_back(make_norm(i, next_id++));
  }

  if (reject_overlaps) {
    for (std::size_t i = 0; i < out_layout.displays.size(); ++i) {
      for (std::size_t j = i + 1; j < out_layout.displays.size(); ++j) {
        if (DisplaysOverlap(out_layout.displays[i], out_layout.displays[j])) {
          out_layout = NormalizedDisplayLayout{};
          return DisplayLayoutError::kOverlappingDisplays;
        }
      }
    }
  }
  out_layout.screen_is_extended = is_ext;
  return DisplayLayoutError::kNone;
}

}  // namespace prism::socks5_media_caps
