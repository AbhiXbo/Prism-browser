// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_webgl2_shader_precision.h"

#include <array>
#include <cmath>
#include <cstddef>

namespace prism::webgl2 {

namespace {

enum class ShaderBackend : std::uint8_t {
  kD3D11 = 0,
  kMetal = 1,
  kVulkan = 2,
  kOpenGL = 3,
};

struct ShaderStagePrecisions {
  ShaderPrecisionFormat low_float;
  ShaderPrecisionFormat medium_float;
  ShaderPrecisionFormat high_float;
  ShaderPrecisionFormat low_int;
  ShaderPrecisionFormat medium_int;
  ShaderPrecisionFormat high_int;
};

struct ProfileDescriptor {
  std::string_view name;
  ShaderStagePrecisions vertex;
  ShaderStagePrecisions fragment;
  CapabilityLimits limits;
  std::span<const std::string_view> extensions;
};

inline constexpr ShaderPrecisionFormat kIeeeFloat32{127, 127, 23};
inline constexpr ShaderPrecisionFormat kIeeeFloat16{15, 15, 10};
inline constexpr ShaderPrecisionFormat kInt32{31, 30, 0};
inline constexpr ShaderPrecisionFormat kInt16{15, 14, 0};

inline constexpr ShaderStagePrecisions kDesktopStagePrecisions{
    kIeeeFloat32, kIeeeFloat32, kIeeeFloat32, kInt32, kInt32, kInt32,
};

inline constexpr ShaderStagePrecisions kAdrenoStagePrecisions{
    kIeeeFloat16, kIeeeFloat16, kIeeeFloat32, kInt16, kInt16, kInt32,
};

inline constexpr std::array<std::string_view, 18> kNvidiaD3D11WindowsExtensions = {
    "EXT_color_buffer_float",
    "EXT_color_buffer_half_float",
    "EXT_disjoint_timer_query_webgl2",
    "EXT_float_blend",
    "EXT_texture_compression_bptc",
    "EXT_texture_compression_rgtc",
    "EXT_texture_filter_anisotropic",
    "EXT_texture_norm16",
    "KHR_parallel_shader_compile",
    "OES_draw_buffers_indexed",
    "OES_texture_float_linear",
    "OVR_multiview2",
    "WEBGL_compressed_texture_s3tc",
    "WEBGL_compressed_texture_s3tc_srgb",
    "WEBGL_debug_renderer_info",
    "WEBGL_debug_shaders",
    "WEBGL_lose_context",
    "WEBGL_multi_draw",
};

inline constexpr std::array<std::string_view, 19> kAppleMetalMacOSExtensions = {
    "EXT_color_buffer_float",
    "EXT_color_buffer_half_float",
    "EXT_float_blend",
    "EXT_texture_compression_bptc",
    "EXT_texture_compression_rgtc",
    "EXT_texture_filter_anisotropic",
    "EXT_texture_norm16",
    "KHR_parallel_shader_compile",
    "OES_draw_buffers_indexed",
    "OES_texture_float_linear",
    "WEBGL_compressed_texture_astc",
    "WEBGL_compressed_texture_etc",
    "WEBGL_compressed_texture_etc1",
    "WEBGL_compressed_texture_s3tc",
    "WEBGL_compressed_texture_s3tc_srgb",
    "WEBGL_debug_renderer_info",
    "WEBGL_debug_shaders",
    "WEBGL_lose_context",
    "WEBGL_multi_draw",
};

inline constexpr std::array<std::string_view, 18> kAmdRadvLinuxExtensions = {
    "EXT_color_buffer_float",
    "EXT_color_buffer_half_float",
    "EXT_disjoint_timer_query_webgl2",
    "EXT_float_blend",
    "EXT_texture_compression_bptc",
    "EXT_texture_compression_rgtc",
    "EXT_texture_filter_anisotropic",
    "EXT_texture_norm16",
    "KHR_parallel_shader_compile",
    "OES_draw_buffers_indexed",
    "OES_texture_float_linear",
    "OVR_multiview2",
    "WEBGL_compressed_texture_s3tc",
    "WEBGL_compressed_texture_s3tc_srgb",
    "WEBGL_debug_renderer_info",
    "WEBGL_debug_shaders",
    "WEBGL_lose_context",
    "WEBGL_multi_draw",
};

inline constexpr std::array<std::string_view, 15> kQualcommAdrenoAndroidExtensions = {
    "EXT_color_buffer_float",
    "EXT_color_buffer_half_float",
    "EXT_float_blend",
    "EXT_texture_filter_anisotropic",
    "KHR_parallel_shader_compile",
    "OES_draw_buffers_indexed",
    "OES_texture_float_linear",
    "OVR_multiview2",
    "WEBGL_compressed_texture_astc",
    "WEBGL_compressed_texture_etc",
    "WEBGL_compressed_texture_etc1",
    "WEBGL_debug_renderer_info",
    "WEBGL_debug_shaders",
    "WEBGL_lose_context",
    "WEBGL_multi_draw",
};

inline constexpr ProfileDescriptor kNvidiaD3D11WindowsProfile{
    "NVIDIA D3D11 (Windows)", kDesktopStagePrecisions, kDesktopStagePrecisions,
    CapabilityLimits{8, 8, 8, 2048, 2048, 16.0f}, kNvidiaD3D11WindowsExtensions,
};

inline constexpr ProfileDescriptor kAppleMetalMacOSProfile{
    "Apple Metal (macOS)", kDesktopStagePrecisions, kDesktopStagePrecisions,
    CapabilityLimits{8, 8, 4, 2048, 2048, 16.0f}, kAppleMetalMacOSExtensions,
};

inline constexpr ProfileDescriptor kAmdRadvLinuxProfile{
    "AMD RADV (Linux)", kDesktopStagePrecisions, kDesktopStagePrecisions,
    CapabilityLimits{8, 8, 8, 2048, 2048, 16.0f}, kAmdRadvLinuxExtensions,
};

inline constexpr ProfileDescriptor kQualcommAdrenoAndroidProfile{
    "Qualcomm Adreno (Android)", kAdrenoStagePrecisions, kAdrenoStagePrecisions,
    CapabilityLimits{8, 8, 4, 2048, 2048, 16.0f}, kQualcommAdrenoAndroidExtensions,
};

[[nodiscard]] constexpr bool IsValidGpuProfile(GpuProfile profile) noexcept {
  switch (profile) {
    case GpuProfile::kNvidiaD3D11Windows:
    case GpuProfile::kAppleMetalMacOS:
    case GpuProfile::kAmdRadvLinux:
    case GpuProfile::kQualcommAdrenoAndroid:
      return true;
  }
  return false;
}

[[nodiscard]] const ProfileDescriptor& DescriptorFor(GpuProfile profile) noexcept {
  switch (profile) {
    case GpuProfile::kNvidiaD3D11Windows:
      return kNvidiaD3D11WindowsProfile;
    case GpuProfile::kAppleMetalMacOS:
      return kAppleMetalMacOSProfile;
    case GpuProfile::kAmdRadvLinux:
      return kAmdRadvLinuxProfile;
    case GpuProfile::kQualcommAdrenoAndroid:
      return kQualcommAdrenoAndroidProfile;
  }
  return kNvidiaD3D11WindowsProfile;
}

[[nodiscard]] constexpr char ToLowerAscii(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

[[nodiscard]] constexpr bool EqualsIgnoreCaseAscii(std::string_view lhs,
                                                   std::string_view rhs) noexcept {
  if (lhs.size() != rhs.size()) return false;
  for (std::size_t i = 0; i < lhs.size(); ++i) {
    if (ToLowerAscii(lhs[i]) != ToLowerAscii(rhs[i])) return false;
  }
  return true;
}

[[nodiscard]] constexpr std::optional<ShaderBackend> ParseShaderBackend(
    std::string_view backend) noexcept {
  if (EqualsIgnoreCaseAscii(backend, "d3d11")) {
    return ShaderBackend::kD3D11;
  }
  if (EqualsIgnoreCaseAscii(backend, "metal")) {
    return ShaderBackend::kMetal;
  }
  if (EqualsIgnoreCaseAscii(backend, "vulkan")) {
    return ShaderBackend::kVulkan;
  }
  if (EqualsIgnoreCaseAscii(backend, "opengl")) {
    return ShaderBackend::kOpenGL;
  }
  return std::nullopt;
}

[[nodiscard]] constexpr bool IsValidFloatPrecision(const ShaderPrecisionFormat& fmt,
                                                   std::int32_t min_range,
                                                   std::int32_t min_precision) noexcept {
  return fmt.range_min >= min_range && fmt.range_max >= min_range &&
         fmt.precision >= min_precision;
}

[[nodiscard]] constexpr bool IsValidIntPrecision(const ShaderPrecisionFormat& fmt,
                                                 std::int32_t min_range_min,
                                                 std::int32_t min_range_max) noexcept {
  return fmt.range_min >= min_range_min && fmt.range_max >= min_range_max &&
         fmt.precision == 0;
}

[[nodiscard]] constexpr bool ValidateStagePrecisions(
    const ShaderStagePrecisions& stage) noexcept {
  return IsValidFloatPrecision(stage.low_float, 1, 8) &&
         IsValidFloatPrecision(stage.medium_float, 14, 10) &&
         IsValidFloatPrecision(stage.high_float, 62, 16) &&
         IsValidIntPrecision(stage.low_int, 8, 7) &&
         IsValidIntPrecision(stage.medium_int, 15, 14) &&
         IsValidIntPrecision(stage.high_int, 31, 30);
}

}  // namespace

WebGL2ShaderPrecision::WebGL2ShaderPrecision(GpuProfile profile) noexcept
    : profile_(profile) {}

std::string_view WebGL2ShaderPrecision::profile_name() const noexcept {
  return DescriptorFor(profile_).name;
}

std::optional<ShaderPrecisionFormat> WebGL2ShaderPrecision::GetShaderPrecisionFormat(
    std::uint32_t shader_type,
    std::uint32_t precision_type) const noexcept {
  const ProfileDescriptor& desc = DescriptorFor(profile_);
  const ShaderStagePrecisions* stage = nullptr;
  if (shader_type == gl::kVertexShader) {
    stage = &desc.vertex;
  } else if (shader_type == gl::kFragmentShader) {
    stage = &desc.fragment;
  } else {
    return std::nullopt;
  }

  switch (precision_type) {
    case gl::kLowFloat:
      return stage->low_float;
    case gl::kMediumFloat:
      return stage->medium_float;
    case gl::kHighFloat:
      return stage->high_float;
    case gl::kLowInt:
      return stage->low_int;
    case gl::kMediumInt:
      return stage->medium_int;
    case gl::kHighInt:
      return stage->high_int;
    default:
      return std::nullopt;
  }
}

const CapabilityLimits& WebGL2ShaderPrecision::GetCapabilityLimits() const noexcept {
  return DescriptorFor(profile_).limits;
}

std::optional<std::int32_t> WebGL2ShaderPrecision::GetParameterInt(
    std::uint32_t pname) const noexcept {
  const CapabilityLimits& limits = DescriptorFor(profile_).limits;
  switch (pname) {
    case gl::kMaxDrawBuffers:
      return limits.max_draw_buffers;
    case gl::kMaxColorAttachments:
      return limits.max_color_attachments;
    case gl::kMaxSamples:
      return limits.max_samples;
    case gl::kMax3DTextureSize:
      return limits.max_3d_texture_size;
    case gl::kMaxArrayTextureLayers:
      return limits.max_array_texture_layers;
    default:
      return std::nullopt;
  }
}

std::optional<float> WebGL2ShaderPrecision::GetParameterFloat(
    std::uint32_t pname) const noexcept {
  if (pname == gl::kMaxTextureMaxAnisotropyExt &&
      IsExtensionSupported("EXT_texture_filter_anisotropic")) {
    return DescriptorFor(profile_).limits.max_texture_max_anisotropy;
  }
  return std::nullopt;
}

std::span<const std::string_view> WebGL2ShaderPrecision::GetSupportedExtensions()
    const noexcept {
  return DescriptorFor(profile_).extensions;
}

bool WebGL2ShaderPrecision::IsExtensionSupported(
    std::string_view extension_name) const noexcept {
  for (const std::string_view ext : DescriptorFor(profile_).extensions) {
    if (EqualsIgnoreCaseAscii(ext, extension_name)) return true;
  }
  return false;
}

bool WebGL2ShaderPrecision::ValidateCoherence() const noexcept {
  if (!IsValidGpuProfile(profile_)) {
    return false;
  }
  const ProfileDescriptor& desc = DescriptorFor(profile_);
  if (!ValidateStagePrecisions(desc.vertex) ||
      !ValidateStagePrecisions(desc.fragment)) {
    return false;
  }
  const CapabilityLimits& lim = desc.limits;
  if (lim.max_draw_buffers < 4 || lim.max_color_attachments < 4 ||
      lim.max_color_attachments < lim.max_draw_buffers || lim.max_samples < 4 ||
      lim.max_3d_texture_size < 256 || lim.max_array_texture_layers < 256 ||
      !std::isfinite(lim.max_texture_max_anisotropy) ||
      lim.max_texture_max_anisotropy < 1.0f) {
    return false;
  }
  if (!IsExtensionSupported("EXT_color_buffer_float") ||
      !IsExtensionSupported("EXT_texture_filter_anisotropic") ||
      !IsExtensionSupported("OES_texture_float_linear")) {
    return false;
  }
  for (std::size_t i = 1; i < desc.extensions.size(); ++i) {
    if (!(desc.extensions[i - 1] < desc.extensions[i])) return false;
  }
  if (profile_ == GpuProfile::kQualcommAdrenoAndroid &&
      IsExtensionSupported("WEBGL_compressed_texture_s3tc")) {
    return false;
  }
  if ((profile_ == GpuProfile::kNvidiaD3D11Windows ||
       profile_ == GpuProfile::kAmdRadvLinux) &&
      IsExtensionSupported("WEBGL_compressed_texture_astc")) {
    return false;
  }
  return true;
}

bool VerifyBackendShaderPrecisionCoherence(const std::string& backend,
                                           int high_float_precision,
                                           int medium_float_precision) {
  const std::optional<ShaderBackend> parsed = ParseShaderBackend(backend);
  if (!parsed.has_value()) {
    return false;
  }

  const int expected_high = DefaultHighFloatPrecisionForBackend(backend);
  if (high_float_precision != expected_high ||
      medium_float_precision > high_float_precision) {
    return false;
  }

  switch (*parsed) {
    case ShaderBackend::kD3D11:
      return medium_float_precision == static_cast<int>(kIeeeFloat32.precision);
    case ShaderBackend::kMetal:
    case ShaderBackend::kVulkan:
    case ShaderBackend::kOpenGL:
      return medium_float_precision == static_cast<int>(kIeeeFloat32.precision) ||
             medium_float_precision == static_cast<int>(kIeeeFloat16.precision);
  }
  return false;
}

int DefaultHighFloatPrecisionForBackend(const std::string& backend) {
  const std::optional<ShaderBackend> parsed = ParseShaderBackend(backend);
  if (!parsed.has_value()) {
    return 0;
  }

  switch (*parsed) {
    case ShaderBackend::kD3D11:
    case ShaderBackend::kMetal:
    case ShaderBackend::kVulkan:
    case ShaderBackend::kOpenGL:
      return static_cast<int>(kIeeeFloat32.precision);
  }
  return 0;
}

bool VerifyTransformFeedbackTimingCoherence(double raw_ms,
                                            double* out_clamped_ms) {
  if (out_clamped_ms == nullptr) {
    return false;
  }
  if (!std::isfinite(raw_ms) || raw_ms < 0.0) {
    *out_clamped_ms = 0.0;
    return false;
  }
  if (raw_ms == 0.0) {
    *out_clamped_ms = 0.0;
    return true;
  }

  double buckets = std::floor(raw_ms / kTransformFeedbackRfpGranularityMs);
  double clamped = buckets * kTransformFeedbackRfpGranularityMs;
  if (!std::isfinite(clamped)) {
    *out_clamped_ms = 0.0;
    return false;
  }
  if (clamped > raw_ms && buckets >= 1.0) {
    buckets -= 1.0;
    clamped = buckets * kTransformFeedbackRfpGranularityMs;
  }
  if (!std::isfinite(clamped) || clamped > raw_ms) {
    clamped = raw_ms;
  }
  if (clamped <= 0.0) {
    clamped = 0.0;
  }

  *out_clamped_ms = clamped;
  return true;
}

std::uint32_t ClampShaderUniformVec4Limit(
    std::uint32_t raw_limit,
    std::uint32_t tier_max_vectors) noexcept {
  constexpr std::array<std::uint32_t, 4> kCanonicalBuckets = {
      256U, 512U, 1024U, 4096U};
  const std::uint32_t effective_cap =
      tier_max_vectors < kCanonicalBuckets.front() ? kCanonicalBuckets.front()
                                                   : tier_max_vectors;
  const std::uint32_t bounded =
      raw_limit < effective_cap ? raw_limit : effective_cap;
  std::uint32_t clamped = kCanonicalBuckets.front();
  for (const std::uint32_t bucket : kCanonicalBuckets) {
    if (bucket <= bounded) {
      clamped = bucket;
    }
  }
  return clamped;
}

std::uint32_t ClampMaxColorAttachments(
    std::uint32_t raw_attachments) noexcept {
  return raw_attachments <= 4U ? 4U : 8U;
}

std::uint32_t ClampMaxUniformBlockSizeBytes(
    std::uint32_t raw_bytes,
    std::uint32_t tier_max) noexcept {
  constexpr std::uint32_t kMinUniformBlockSizeBytes = 16384U;
  constexpr std::uint32_t kMaxUniformBlockSizeBytes = 65536U;
  constexpr std::uint32_t kUniformBlockAlignmentMask = ~std::uint32_t{15U};

  std::uint32_t sanitized_tier_max =
      tier_max == 0U ? kMaxUniformBlockSizeBytes : tier_max;
  if (sanitized_tier_max < kMinUniformBlockSizeBytes) {
    sanitized_tier_max = kMinUniformBlockSizeBytes;
  } else if (sanitized_tier_max > kMaxUniformBlockSizeBytes) {
    sanitized_tier_max = kMaxUniformBlockSizeBytes;
  }
  sanitized_tier_max &= kUniformBlockAlignmentMask;

  std::uint32_t clamped = raw_bytes;
  if (clamped < kMinUniformBlockSizeBytes) {
    clamped = kMinUniformBlockSizeBytes;
  } else if (clamped > sanitized_tier_max) {
    clamped = sanitized_tier_max;
  }
  return clamped & kUniformBlockAlignmentMask;
}

}  // namespace prism::webgl2
