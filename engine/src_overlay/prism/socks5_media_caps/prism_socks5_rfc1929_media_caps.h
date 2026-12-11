// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Prism Browser Authors. All rights reserved.
// Prism Browser v16.0.0 (Wave 13) — RFC 1929 SOCKS5 Auth, MediaCapabilities
// OS x GPU Coherence, and Headless Multi-Display Geometry Normalization.

#ifndef PRISM_SOCKS5_MEDIA_CAPS_PRISM_SOCKS5_RFC1929_MEDIA_CAPS_H_
#define PRISM_SOCKS5_MEDIA_CAPS_PRISM_SOCKS5_RFC1929_MEDIA_CAPS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prism::socks5_media_caps {

inline constexpr std::uint8_t kSocks5Version = 0x05;
inline constexpr std::uint8_t kSocks5MethodNoAuth = 0x00;
inline constexpr std::uint8_t kSocks5MethodUserPass = 0x02;
inline constexpr std::uint8_t kSocks5MethodNoAcceptable = 0xFF;

inline constexpr std::uint8_t kRfc1929SubnegotiationVersion = 0x01;
inline constexpr std::uint8_t kRfc1929StatusSuccess = 0x00;
inline constexpr std::size_t kRfc1929MinFieldLength = 1;
inline constexpr std::size_t kRfc1929MaxFieldLength = 255;
inline constexpr std::size_t kRfc1929ResponseLength = 2;

enum class Socks5AuthError : std::uint8_t {
  kNone = 0,
  kEmptyUsername,
  kEmptyPassword,
  kUsernameTooLong,
  kPasswordTooLong,
  kTruncatedFrame,
  kTrailingBytes,
  kInvalidSocksVersion,
  kInvalidGreetingSelection,
  kInvalidSubnegotiationVersion,
  kAuthenticationRejected,
};

[[nodiscard]] const char* ToString(Socks5AuthError error) noexcept;

struct Socks5Credentials {
  std::string username;
  std::string password;

  [[nodiscard]] Socks5AuthError Validate(
      bool allow_empty_password = false) const noexcept;
  [[nodiscard]] bool IsValid(bool allow_empty_password = false) const noexcept;
  void SecureWipe() noexcept;
};

struct DecodedRfc1929Request {
  std::uint8_t version = 0;
  std::string username;
  std::string password;
  void SecureWipe() noexcept;
};

struct Rfc1929ValidationResult {
  bool authenticated = false;
  Socks5AuthError error = Socks5AuthError::kNone;
  std::uint8_t observed_version = 0;
  std::uint8_t observed_status = 0;
};

struct Socks5SafeAuditEvent {
  const char* event_name = "SOCKS5_AUTH_UNKNOWN";
  Socks5AuthError error = Socks5AuthError::kNone;
  std::uint8_t wire_version = 0;
  std::uint8_t wire_status = 0;
  std::size_t frame_bytes = 0;
};

[[nodiscard]] std::vector<std::uint8_t> EncodeSocks5Greeting(
    bool offer_userpass_auth);
[[nodiscard]] Socks5AuthError ValidateSocks5GreetingSelection(
    std::span<const std::uint8_t> reply,
    bool userpass_offered,
    std::uint8_t& selected_method) noexcept;
[[nodiscard]] Socks5AuthError EncodeRfc1929AuthRequest(
    const Socks5Credentials& credentials,
    std::vector<std::uint8_t>& out_frame,
    bool allow_empty_password = false);
[[nodiscard]] Socks5AuthError DecodeRfc1929AuthRequest(
    std::span<const std::uint8_t> frame,
    DecodedRfc1929Request& out_request,
    bool allow_empty_password = false);
[[nodiscard]] std::array<std::uint8_t, kRfc1929ResponseLength>
EncodeRfc1929AuthResponse(std::uint8_t status) noexcept;
[[nodiscard]] Rfc1929ValidationResult ValidateRfc1929AuthResponse(
    std::span<const std::uint8_t> frame) noexcept;
[[nodiscard]] Socks5SafeAuditEvent BuildSafeAuditEvent(
    const Rfc1929ValidationResult& result,
    std::size_t frame_bytes) noexcept;
[[nodiscard]] std::string FormatSafeAuditEvent(
    const Socks5SafeAuditEvent& event);

enum class DeclaredOs : std::uint8_t {
  kWindows = 0,
  kMacOS,
  kLinux,
  kAndroid,
};

enum class GpuTier : std::uint8_t {
  kSoftwareOrVirtual = 0,
  kIntegratedLegacy,
  kIntegratedModern,
  kDiscreteMidrange,
  kDiscreteHighEnd,
  kAppleSilicon,
};

enum class VideoCodec : std::uint8_t {
  kUnknown = 0,
  kH264,
  kVP8,
  kVP9,
  kHEVC,
  kAV1,
};

struct VideoDecodingConfig {
  VideoCodec codec = VideoCodec::kUnknown;
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::uint64_t bitrate_bps = 0;
  double framerate = 0.0;
  bool hdr = false;
  bool host_decoder_supported = true;
};

struct HardwareDecodeProfile {
  DeclaredOs os = DeclaredOs::kWindows;
  GpuTier gpu_tier = GpuTier::kIntegratedModern;
  std::string renderer_string;
  std::vector<VideoCodec> explicit_hw_codecs;
};

struct MediaCapabilitiesDecodingInfo {
  bool supported = false;
  bool smooth = false;
  bool power_efficient = false;
};

[[nodiscard]] bool IsSoftwareOrVirtualRenderer(
    std::string_view renderer_string) noexcept;
[[nodiscard]] GpuTier ResolveEffectiveGpuTier(
    const HardwareDecodeProfile& profile) noexcept;
[[nodiscard]] VideoCodec ParseVideoCodecFromMime(
    std::string_view content_type) noexcept;
[[nodiscard]] MediaCapabilitiesDecodingInfo EvaluateDecodingInfo(
    const HardwareDecodeProfile& profile,
    const VideoDecodingConfig& config) noexcept;

inline constexpr std::size_t kMaxHeadlessDisplays = 16;
inline constexpr std::int32_t kMinDisplayCoord = -1000000;
inline constexpr std::int32_t kMaxDisplayCoord = 1000000;

enum class DisplayLayoutError : std::uint8_t {
  kNone = 0,
  kEmptyDisplayList,
  kTooManyDisplays,
  kInvalidCoordinates,
  kInvalidDimensions,
  kInvalidWorkArea,
  kInvalidScaleFactor,
  kInvalidColorDepth,
  kPrimaryCountMismatch,
  kExtendedFlagContradiction,
  kOverlappingDisplays,
};

struct RawDisplaySpec {
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::int32_t avail_width = 0;
  std::int32_t avail_height = 0;
  std::optional<std::int32_t> avail_left;
  std::optional<std::int32_t> avail_top;
  double device_pixel_ratio = 1.0;
  std::int32_t color_depth = 24;
  bool is_primary = false;
  bool is_internal = false;
  std::string label;
};

struct NormalizedDisplay {
  std::uint32_t display_id = 0;
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::int32_t avail_left = 0;
  std::int32_t avail_top = 0;
  std::int32_t avail_width = 0;
  std::int32_t avail_height = 0;
  double device_pixel_ratio = 1.0;
  std::int32_t color_depth = 24;
  bool is_primary = false;
  bool is_extended = false;
  std::string label;
};

struct NormalizedDisplayLayout {
  std::vector<NormalizedDisplay> displays;
  bool screen_is_extended = false;
};

[[nodiscard]] bool ResolveScreenIsExtended(
    std::size_t display_count,
    std::optional<bool> declared_is_extended = std::nullopt) noexcept;

[[nodiscard]] DisplayLayoutError NormalizeHeadlessDisplayLayout(
    std::span<const RawDisplaySpec> raw_displays,
    std::optional<bool> declared_is_extended,
    NormalizedDisplayLayout& out_layout,
    bool normalize_primary_to_origin = true,
    bool reject_overlaps = true);

}  // namespace prism::socks5_media_caps

#endif  // PRISM_SOCKS5_MEDIA_CAPS_PRISM_SOCKS5_RFC1929_MEDIA_CAPS_H_
