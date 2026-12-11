// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_webgpu_adapter.h"

#include <algorithm>
#include <bit>
#include <string>
#include <utility>

namespace prism::webgpu {
namespace {

constexpr std::uint64_t kMiB = 1024ULL * 1024ULL;
constexpr std::uint64_t kGiB = 1024ULL * kMiB;

constexpr std::string_view kFeatDepthClipControl = "depth-clip-control";
constexpr std::string_view kFeatDepth32FloatStencil8 = "depth32float-stencil8";
constexpr std::string_view kFeatTextureCompressionBc = "texture-compression-bc";
constexpr std::string_view kFeatTextureCompressionBcSliced3d = "texture-compression-bc-sliced-3d";
constexpr std::string_view kFeatTextureCompressionEtc2 = "texture-compression-etc2";
constexpr std::string_view kFeatTextureCompressionAstc = "texture-compression-astc";
constexpr std::string_view kFeatTextureCompressionAstcSliced3d = "texture-compression-astc-sliced-3d";
constexpr std::string_view kFeatTimestampQuery = "timestamp-query";
constexpr std::string_view kFeatIndirectFirstInstance = "indirect-first-instance";
constexpr std::string_view kFeatShaderF16 = "shader-f16";
constexpr std::string_view kFeatRg11b10ufloatRenderable = "rg11b10ufloat-renderable";
constexpr std::string_view kFeatBgra8unormStorage = "bgra8unorm-storage";
constexpr std::string_view kFeatFloat32Filterable = "float32-filterable";
constexpr std::string_view kFeatFloat32Blendable = "float32-blendable";
constexpr std::string_view kFeatClipDistances = "clip-distances";
constexpr std::string_view kFeatDualSourceBlending = "dual-source-blending";
constexpr std::string_view kFeatSubgroups = "subgroups";

[[nodiscard]] std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (unsigned char ch : input) {
    out.push_back(
        (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : static_cast<char>(ch));
  }
  return out;
}

[[nodiscard]] bool ContainsSubstring(std::string_view haystack,
                                     std::string_view needle) noexcept {
  return haystack.find(needle) != std::string_view::npos;
}

[[nodiscard]] bool IsPowerOfTwo(std::uint32_t value) noexcept {
  return value != 0 && std::has_single_bit(value);
}

[[nodiscard]] GraphicsBackend DefaultBackendForOs(OperatingSystem os) noexcept {
  switch (os) {
    case OperatingSystem::kWindows:
      return GraphicsBackend::kD3D12;
    case OperatingSystem::kLinux:
    case OperatingSystem::kAndroid:
      return GraphicsBackend::kVulkan;
    case OperatingSystem::kMacOS:
      return GraphicsBackend::kMetal;
  }
  return GraphicsBackend::kVulkan;
}

void AddCommonDesktopFeatures(GPUSupportedFeatures& features) {
  features.Insert(std::string(kFeatDepthClipControl));
  features.Insert(std::string(kFeatDepth32FloatStencil8));
  features.Insert(std::string(kFeatTextureCompressionBc));
  features.Insert(std::string(kFeatTextureCompressionBcSliced3d));
  features.Insert(std::string(kFeatTimestampQuery));
  features.Insert(std::string(kFeatIndirectFirstInstance));
  features.Insert(std::string(kFeatShaderF16));
  features.Insert(std::string(kFeatRg11b10ufloatRenderable));
  features.Insert(std::string(kFeatBgra8unormStorage));
  features.Insert(std::string(kFeatFloat32Filterable));
  features.Insert(std::string(kFeatFloat32Blendable));
  features.Insert(std::string(kFeatClipDistances));
  features.Insert(std::string(kFeatDualSourceBlending));
  features.Insert(std::string(kFeatSubgroups));
}

[[nodiscard]] GPUSupportedLimits BuildDesktopBaseLimits(
    GraphicsBackend backend) noexcept {
  GPUSupportedLimits limits{};
  limits.max_texture_dimension_1d = 16384;
  limits.max_texture_dimension_2d = 16384;
  limits.max_texture_dimension_3d = 2048;
  limits.max_texture_array_layers = 2048;
  limits.max_bind_groups = 4;
  limits.max_bind_groups_plus_vertex_buffers = 24;
  limits.max_bindings_per_bind_group = 1000;
  limits.max_dynamic_uniform_buffers_per_pipeline_layout = 10;
  limits.max_dynamic_storage_buffers_per_pipeline_layout = 8;
  limits.max_sampled_textures_per_shader_stage = 16;
  limits.max_samplers_per_shader_stage = 16;
  limits.max_storage_buffers_per_shader_stage = 10;
  limits.max_storage_textures_per_shader_stage = 8;
  limits.max_uniform_buffers_per_shader_stage = 12;
  limits.max_uniform_buffer_binding_size = 65536;
  limits.min_uniform_buffer_offset_alignment = 256;
  limits.min_storage_buffer_offset_alignment = 32;
  limits.max_vertex_buffers = 8;
  limits.max_vertex_attributes = 30;
  limits.max_vertex_buffer_array_stride = 2048;
  limits.max_inter_stage_shader_variables = 28;
  limits.max_color_attachments = 8;
  limits.max_color_attachment_bytes_per_sample = 64;
  limits.max_compute_workgroup_storage_size = 32768;
  limits.max_compute_invocations_per_workgroup = 1024;
  limits.max_compute_workgroup_size_x = 1024;
  limits.max_compute_workgroup_size_y = 1024;
  limits.max_compute_workgroup_size_z = 64;
  limits.max_compute_workgroups_per_dimension = 65535;
  limits.max_buffer_size = 4ULL * kGiB;
  limits.max_storage_buffer_binding_size =
      (backend == GraphicsBackend::kD3D12) ? (2ULL * kGiB - 4ULL)
                                           : (4ULL * kGiB - 4ULL);
  return limits;
}

void ValidateLimitsInvariants(const GPUSupportedLimits& limits,
                              const GPUAdapterInfo& info,
                              std::vector<std::string>& mismatches) {
  if (limits.max_texture_dimension_2d < 8192) {
    mismatches.emplace_back("maxTextureDimension2D below WebGPU minimum (8192)");
  }
  if (limits.max_buffer_size < 256ULL * kMiB) {
    mismatches.emplace_back("maxBufferSize below WebGPU minimum (256 MiB)");
  }
  if (limits.max_storage_buffer_binding_size > limits.max_buffer_size) {
    mismatches.emplace_back("maxStorageBufferBindingSize exceeds maxBufferSize");
  }
  if (limits.max_uniform_buffer_binding_size > limits.max_buffer_size) {
    mismatches.emplace_back("maxUniformBufferBindingSize exceeds maxBufferSize");
  }
  if (!IsPowerOfTwo(limits.min_uniform_buffer_offset_alignment) ||
      !IsPowerOfTwo(limits.min_storage_buffer_offset_alignment)) {
    mismatches.emplace_back("Buffer offset alignments must be powers of two");
  }
  if (!IsPowerOfTwo(info.subgroup_min_size) ||
      !IsPowerOfTwo(info.subgroup_max_size) ||
      info.subgroup_min_size < 4U ||
      info.subgroup_max_size > 128U ||
      info.subgroup_min_size > info.subgroup_max_size) {
    mismatches.emplace_back("Invalid subgroup size bounds");
  }
}

void ValidateFeatureCoherence(const WebGpuProfile& profile,
                              std::vector<std::string>& mismatches) {
  const bool has_bc = profile.features.Has(kFeatTextureCompressionBc);
  const bool has_etc2 = profile.features.Has(kFeatTextureCompressionEtc2);
  const bool has_astc = profile.features.Has(kFeatTextureCompressionAstc);

  switch (profile.os) {
    case OperatingSystem::kWindows:
    case OperatingSystem::kLinux:
      if (!has_bc) {
        mismatches.emplace_back("Desktop profile must expose texture-compression-bc");
      }
      if (has_astc || has_etc2) {
        mismatches.emplace_back("Windows/Linux x86 GPU must not expose ASTC/ETC2");
      }
      break;
    case OperatingSystem::kMacOS:
      if (!has_bc || !has_etc2 || !has_astc) {
        mismatches.emplace_back("Apple Silicon macOS must expose BC, ETC2, and ASTC");
      }
      break;
    case OperatingSystem::kAndroid:
      if (has_bc) {
        mismatches.emplace_back("Android Adreno must not expose texture-compression-bc");
      }
      if (!has_etc2 || !has_astc) {
        mismatches.emplace_back("Android Adreno must expose ETC2 and ASTC");
      }
      break;
    default:
      mismatches.emplace_back("Unsupported operating system");
      break;
  }
}

[[nodiscard]] std::string DetectWebGlVendor(std::string_view lower_renderer) {
  if (ContainsSubstring(lower_renderer, "nvidia") ||
      ContainsSubstring(lower_renderer, "geforce") ||
      ContainsSubstring(lower_renderer, "rtx")) {
    return "nvidia";
  }
  if (ContainsSubstring(lower_renderer, "amd") ||
      ContainsSubstring(lower_renderer, "radeon")) {
    return "amd";
  }
  if (ContainsSubstring(lower_renderer, "apple")) {
    return "apple";
  }
  if (ContainsSubstring(lower_renderer, "intel") ||
      ContainsSubstring(lower_renderer, "iris")) {
    return "intel";
  }
  if (ContainsSubstring(lower_renderer, "qualcomm") ||
      ContainsSubstring(lower_renderer, "adreno")) {
    return "qualcomm";
  }
  return "";
}

[[nodiscard]] bool IsSoftwareWebGlRenderer(std::string_view lower_renderer) {
  return ContainsSubstring(lower_renderer, "swiftshader") ||
         ContainsSubstring(lower_renderer, "llvmpipe") ||
         ContainsSubstring(lower_renderer, "microsoft basic render");
}

}  // namespace

bool GPUSupportedFeatures::Has(std::string_view feature_name) const {
  return features.find(std::string(feature_name)) != features.end();
}

void GPUSupportedFeatures::Insert(std::string feature_name) {
  features.insert(std::move(feature_name));
}

bool IsSupportedPresetForOs(GpuPreset preset, OperatingSystem os) noexcept {
  switch (preset) {
    case GpuPreset::kNvidiaRtx4090:
    case GpuPreset::kNvidiaRtx4070:
    case GpuPreset::kAmdRx7800Xt:
    case GpuPreset::kIntelIrisXe:
      return os == OperatingSystem::kWindows || os == OperatingSystem::kLinux;
    case GpuPreset::kAppleM3:
    case GpuPreset::kAppleM4:
      return os == OperatingSystem::kMacOS;
    case GpuPreset::kQualcommAdreno750:
      return os == OperatingSystem::kAndroid;
  }
  return false;
}

std::optional<WebGpuProfile> SynthesizeWebGpuProfile(
    GpuPreset preset,
    OperatingSystem os,
    bool expose_detailed_adapter_strings) {
  if (!IsSupportedPresetForOs(preset, os)) {
    return std::nullopt;
  }

  WebGpuProfile profile{};
  profile.preset = preset;
  profile.os = os;
  profile.backend = DefaultBackendForOs(os);
  profile.adapter_info.is_fallback_adapter = false;

  switch (preset) {
    case GpuPreset::kNvidiaRtx4090:
      profile.adapter_info.vendor = "nvidia";
      profile.adapter_info.architecture = "ada-lovelace";
      if (expose_detailed_adapter_strings) {
        profile.adapter_info.device = "0x2684";
        profile.adapter_info.description = "NVIDIA GeForce RTX 4090";
      }
      profile.adapter_info.subgroup_min_size = 32;
      profile.adapter_info.subgroup_max_size = 32;
      profile.limits = BuildDesktopBaseLimits(profile.backend);
      AddCommonDesktopFeatures(profile.features);
      break;
    case GpuPreset::kNvidiaRtx4070:
      profile.adapter_info.vendor = "nvidia";
      profile.adapter_info.architecture = "ada-lovelace";
      if (expose_detailed_adapter_strings) {
        profile.adapter_info.device = "0x2786";
        profile.adapter_info.description = "NVIDIA GeForce RTX 4070";
      }
      profile.adapter_info.subgroup_min_size = 32;
      profile.adapter_info.subgroup_max_size = 32;
      profile.limits = BuildDesktopBaseLimits(profile.backend);
      AddCommonDesktopFeatures(profile.features);
      break;
    case GpuPreset::kAmdRx7800Xt:
      profile.adapter_info.vendor = "amd";
      profile.adapter_info.architecture = "rdna-3";
      if (expose_detailed_adapter_strings) {
        profile.adapter_info.device = "0x747e";
        profile.adapter_info.description = "AMD Radeon RX 7800 XT";
      }
      profile.adapter_info.subgroup_min_size = 32;
      profile.adapter_info.subgroup_max_size = 64;
      profile.limits = BuildDesktopBaseLimits(profile.backend);
      AddCommonDesktopFeatures(profile.features);
      break;
    case GpuPreset::kAppleM3:
    case GpuPreset::kAppleM4:
      profile.adapter_info.vendor = "apple";
      profile.adapter_info.architecture = "metal-3";
      if (expose_detailed_adapter_strings) {
        profile.adapter_info.device = (preset == GpuPreset::kAppleM4) ? "apple-m4" : "apple-m3";
        profile.adapter_info.description = (preset == GpuPreset::kAppleM4) ? "Apple M4" : "Apple M3";
      }
      profile.adapter_info.subgroup_min_size = 32;
      profile.adapter_info.subgroup_max_size = 32;
      profile.limits = BuildDesktopBaseLimits(GraphicsBackend::kMetal);
      AddCommonDesktopFeatures(profile.features);
      profile.features.Insert(std::string(kFeatTextureCompressionEtc2));
      profile.features.Insert(std::string(kFeatTextureCompressionAstc));
      profile.features.Insert(std::string(kFeatTextureCompressionAstcSliced3d));
      break;
    case GpuPreset::kIntelIrisXe:
      profile.adapter_info.vendor = "intel";
      profile.adapter_info.architecture = "gen-12lp";
      if (expose_detailed_adapter_strings) {
        profile.adapter_info.device = "0x9a49";
        profile.adapter_info.description = "Intel(R) Iris(R) Xe Graphics";
      }
      profile.adapter_info.subgroup_min_size = 8;
      profile.adapter_info.subgroup_max_size = 32;
      profile.limits = BuildDesktopBaseLimits(profile.backend);
      profile.limits.max_buffer_size = 2ULL * kGiB;
      profile.limits.max_storage_buffer_binding_size = 1ULL * kGiB;
      AddCommonDesktopFeatures(profile.features);
      break;
    case GpuPreset::kQualcommAdreno750:
      profile.adapter_info.vendor = "qualcomm";
      profile.adapter_info.architecture = "adreno-7xx";
      if (expose_detailed_adapter_strings) {
        profile.adapter_info.device = "adreno-750";
        profile.adapter_info.description = "Qualcomm Adreno (TM) 750";
      }
      profile.adapter_info.subgroup_min_size = 64;
      profile.adapter_info.subgroup_max_size = 64;
      profile.limits = BuildDesktopBaseLimits(GraphicsBackend::kVulkan);
      profile.limits.max_buffer_size = 1ULL * kGiB;
      profile.limits.max_storage_buffer_binding_size = 512ULL * kMiB;
      profile.features.Insert(std::string(kFeatDepthClipControl));
      profile.features.Insert(std::string(kFeatDepth32FloatStencil8));
      profile.features.Insert(std::string(kFeatTextureCompressionEtc2));
      profile.features.Insert(std::string(kFeatTextureCompressionAstc));
      profile.features.Insert(std::string(kFeatTextureCompressionAstcSliced3d));
      profile.features.Insert(std::string(kFeatShaderF16));
      profile.features.Insert(std::string(kFeatSubgroups));
      break;
  }

  return profile;
}

ParityResult VerifyWebGpuWebGlParity(OperatingSystem os,
                                     const WebGpuProfile& webgpu_profile,
                                     std::string_view webgl_renderer_str) {
  ParityResult result{};

  if (webgpu_profile.os != os) {
    result.mismatches.emplace_back("WebGPU profile OS mismatch");
  }
  if (!IsSupportedPresetForOs(webgpu_profile.preset, os)) {
    result.mismatches.emplace_back("GPU preset invalid for target OS");
  }
  ValidateLimitsInvariants(webgpu_profile.limits, webgpu_profile.adapter_info,
                           result.mismatches);
  ValidateFeatureCoherence(webgpu_profile, result.mismatches);

  if (webgl_renderer_str.empty()) {
    result.mismatches.emplace_back("WebGL UNMASKED_RENDERER_WEBGL is empty");
    result.is_valid = false;
    return result;
  }

  const std::string lower_renderer = ToLowerAscii(webgl_renderer_str);
  if (!webgpu_profile.adapter_info.is_fallback_adapter &&
      IsSoftwareWebGlRenderer(lower_renderer)) {
    result.mismatches.emplace_back(
        "WebGL software renderer contradicts hardware WebGPU adapter");
  }

  const std::string gl_vendor = DetectWebGlVendor(lower_renderer);
  if (gl_vendor.empty() || gl_vendor != webgpu_profile.adapter_info.vendor) {
    result.mismatches.emplace_back(
        "WebGL vendor '" + gl_vendor + "' does not match WebGPU vendor '" +
        webgpu_profile.adapter_info.vendor + "'");
  }

  result.is_valid = result.mismatches.empty();
  return result;
}

std::string_view ToString(OperatingSystem os) noexcept {
  switch (os) {
    case OperatingSystem::kWindows: return "windows";
    case OperatingSystem::kLinux: return "linux";
    case OperatingSystem::kMacOS: return "macos";
    case OperatingSystem::kAndroid: return "android";
  }
  return "unknown";
}

std::string_view ToString(GraphicsBackend backend) noexcept {
  switch (backend) {
    case GraphicsBackend::kD3D12: return "d3d12";
    case GraphicsBackend::kVulkan: return "vulkan";
    case GraphicsBackend::kMetal: return "metal";
  }
  return "unknown";
}

std::string_view ToString(GpuPreset preset) noexcept {
  switch (preset) {
    case GpuPreset::kNvidiaRtx4090: return "nvidia-rtx-4090";
    case GpuPreset::kNvidiaRtx4070: return "nvidia-rtx-4070";
    case GpuPreset::kAmdRx7800Xt: return "amd-rx-7800-xt";
    case GpuPreset::kAppleM3: return "apple-m3";
    case GpuPreset::kAppleM4: return "apple-m4";
    case GpuPreset::kIntelIrisXe: return "intel-iris-xe";
    case GpuPreset::kQualcommAdreno750: return "qualcomm-adreno-750";
  }
  return "unknown";
}

std::uint64_t QuantizeWebGpuTimestampNs(std::uint64_t raw_ns) noexcept {
  constexpr std::uint64_t kTimestampBucketNs = 100'000ULL;
  return (raw_ns / kTimestampBucketNs) * kTimestampBucketNs;
}

bool IsWebGpuBackendAllowedForOs(const std::string& os_family,
                                 const std::string& backend) {
  const std::string lower_os = ToLowerAscii(os_family);
  const std::string lower_backend = ToLowerAscii(backend);

  if (lower_os == "windows") {
    return lower_backend == "d3d11" || lower_backend == "vulkan";
  }
  if (lower_os == "macos") {
    return lower_backend == "metal";
  }
  if (lower_os == "linux" || lower_os == "android") {
    return lower_backend == "vulkan" || lower_backend == "opengl";
  }
  return false;
}

bool VerifyComputeWorkgroupLimitsAnchor(std::int32_t max_x,
                                        std::int32_t max_invocations) noexcept {
  return max_x >= 256 && max_x <= 1024 && max_invocations >= 256 &&
         max_invocations <= 1024;
}

std::uint32_t ClampAdapterFeatureTierMask(
    std::uint32_t raw_mask,
    std::uint32_t tier_allowed_mask) noexcept {
  return raw_mask & tier_allowed_mask;
}

std::uint32_t ClampStorageBufferOffsetAlignment(
    std::uint32_t raw_alignment,
    std::uint32_t tier_min_alignment) noexcept {
  constexpr auto clamp_to_tier = [](std::uint32_t value) noexcept -> std::uint32_t {
    if (value <= 64U) {
      return 64U;
    }
    if (value <= 128U) {
      return 128U;
    }
    return 256U;
  };
  return (std::max)(clamp_to_tier(raw_alignment), clamp_to_tier(tier_min_alignment));
}

std::uint32_t ClampMaxBindGroupsPlusVertexBuffers(
    std::uint32_t raw_limit,
    std::uint32_t tier_max) noexcept {
  constexpr auto clamp_to_tier = [](std::uint32_t value) noexcept -> std::uint32_t {
    return (value >= 32U) ? 32U : 24U;
  };
  return (std::min)(clamp_to_tier(raw_limit), clamp_to_tier(tier_max));
}

std::uint32_t ClampSamplerMaxAnisotropy(
    std::uint32_t raw_anisotropy,
    std::uint32_t tier_max) noexcept {
  constexpr auto canonicalize = [](std::uint32_t value) noexcept -> std::uint32_t {
    if (value <= 1U) {
      return 1U;
    }
    if (value <= 3U) {
      return 2U;
    }
    return 4U;
  };
  return (std::min)(canonicalize(raw_anisotropy), canonicalize(tier_max));
}

std::uint32_t ClampVertexBufferArrayStride(
    std::uint32_t raw_stride,
    std::uint32_t tier_max) noexcept {
  constexpr std::uint32_t kMinStride = 4U;
  constexpr std::uint32_t kMinTierMax = 256U;
  constexpr std::uint32_t kMaxTierMax = 2048U;

  const std::uint32_t clamped_tier_max =
      (tier_max == 0U) ? kMaxTierMax
                       : std::clamp(tier_max, kMinTierMax, kMaxTierMax);
  const std::uint32_t sanitized_tier_max = clamped_tier_max & ~3U;

  const std::uint32_t clamped_stride =
      std::clamp(raw_stride, kMinStride, sanitized_tier_max);
  return clamped_stride & ~3U;
}

}  // namespace prism::webgpu
