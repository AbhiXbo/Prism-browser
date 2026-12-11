// SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WEBGPU_WGSL_PRISM_WEBGPU_WGSL_LIMITS_H_
#define PRISM_WEBGPU_WGSL_PRISM_WEBGPU_WGSL_LIMITS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::webgpu_wgsl {

inline constexpr std::string_view kPrismWebGpuModuleVersion = "14.0.0-wave11";

enum class OsPlatform : uint8_t {
  kWindows10 = 0,
  kWindows11 = 1,
  kMacOS = 2,
  kLinux = 3,
};

enum class GpuHardwareTier : uint8_t {
  kNvidiaRtx = 0,
  kNvidiaGtx = 1,
  kAmdRadeonRx = 2,
  kAppleM1 = 3,
  kAppleM2 = 4,
  kAppleM3 = 5,
  kAppleM4 = 6,
  kIntelIrisXe = 7,
};

enum class PrivacyPolicy : uint8_t {
  kStrictPrivacy = 0,
  kBalancedCompatibility = 1,
};

enum class GpuFeatureName : uint8_t {
  kCoreFeaturesAndLimits = 0,
  kDepthClipControl,
  kDepth32FloatStencil8,
  kTextureCompressionBc,
  kTextureCompressionBcSliced3d,
  kTextureCompressionEtc2,
  kTextureCompressionAstc,
  kTextureCompressionAstcSliced3d,
  kTimestampQuery,
  kIndirectFirstInstance,
  kShaderF16,
  kRg11b10ufloatRenderable,
  kBgra8unormStorage,
  kFloat32Filterable,
  kFloat32Blendable,
  kClipDistances,
  kDualSourceBlending,
  kSubgroups,
  kCount,
};

inline constexpr std::size_t kGpuFeatureCount =
    static_cast<std::size_t>(GpuFeatureName::kCount);
static_assert(kGpuFeatureCount <= 32,
              "GpuSupportedFeatures 32-bit mask cannot hold more than 32 features");

struct GpuAdapterInfo {
  std::string vendor;
  std::string architecture;
  std::string device;
  std::string description;
  uint32_t subgroup_min_size = 0;
  uint32_t subgroup_max_size = 0;
  bool is_fallback_adapter = false;

  bool operator==(const GpuAdapterInfo&) const = default;
};

struct GpuSupportedLimits {
  uint32_t max_texture_dimension_1d = 8192;
  uint32_t max_texture_dimension_2d = 8192;
  uint32_t max_texture_dimension_3d = 2048;
  uint32_t max_texture_array_layers = 256;
  uint32_t max_bind_groups = 4;
  uint32_t max_bind_groups_plus_vertex_buffers = 24;
  uint32_t max_bindings_per_bind_group = 1000;
  uint32_t max_dynamic_uniform_buffers_per_pipeline_layout = 8;
  uint32_t max_dynamic_storage_buffers_per_pipeline_layout = 4;
  uint32_t max_sampled_textures_per_shader_stage = 16;
  uint32_t max_samplers_per_shader_stage = 16;
  uint32_t max_storage_buffers_per_shader_stage = 8;
  uint32_t max_storage_textures_per_shader_stage = 4;
  uint32_t max_uniform_buffers_per_shader_stage = 12;
  uint64_t max_uniform_buffer_binding_size = 65536;
  uint64_t max_storage_buffer_binding_size = 134217728;
  uint32_t min_uniform_buffer_offset_alignment = 256;
  uint32_t min_storage_buffer_offset_alignment = 256;
  uint32_t max_vertex_buffers = 8;
  uint64_t max_buffer_size = 268435456;
  uint32_t max_vertex_attributes = 16;
  uint32_t max_vertex_buffer_array_stride = 2048;
  uint32_t max_inter_stage_shader_variables = 16;
  uint32_t max_color_attachments = 8;
  uint32_t max_color_attachment_bytes_per_sample = 32;
  uint32_t max_compute_workgroup_storage_size = 16384;
  uint32_t max_compute_invocations_per_workgroup = 256;
  uint32_t max_compute_workgroup_size_x = 256;
  uint32_t max_compute_workgroup_size_y = 256;
  uint32_t max_compute_workgroup_size_z = 64;
  uint32_t max_compute_workgroups_per_dimension = 65535;
  uint32_t max_storage_buffers_in_vertex_stage = 0;
  uint32_t max_storage_textures_in_vertex_stage = 0;
  uint32_t max_storage_buffers_in_fragment_stage = 8;
  uint32_t max_storage_textures_in_fragment_stage = 4;

  bool operator==(const GpuSupportedLimits&) const = default;
};

class GpuSupportedFeatures {
 public:
  constexpr GpuSupportedFeatures() = default;

  constexpr void Enable(GpuFeatureName feature) noexcept {
    const auto idx = static_cast<std::size_t>(feature);
    if (idx < kGpuFeatureCount) bits_ |= (uint32_t{1} << idx);
  }

  constexpr void Disable(GpuFeatureName feature) noexcept {
    const auto idx = static_cast<std::size_t>(feature);
    if (idx < kGpuFeatureCount) bits_ &= ~(uint32_t{1} << idx);
  }

  [[nodiscard]] constexpr bool Has(GpuFeatureName feature) const noexcept {
    const auto idx = static_cast<std::size_t>(feature);
    return idx < kGpuFeatureCount && ((bits_ & (uint32_t{1} << idx)) != 0u);
  }

  [[nodiscard]] constexpr uint32_t RawMask() const noexcept { return bits_; }
  [[nodiscard]] std::size_t Count() const noexcept;
  [[nodiscard]] std::vector<std::string_view> ToSpecNames() const;

  bool operator==(const GpuSupportedFeatures&) const = default;

 private:
  uint32_t bits_ = 0;
};

enum class SubnormalMode : uint8_t {
  kFlushToZero = 0,
  kPreserve = 1,
};

struct WgslPrecisionProfile {
  uint32_t canonical_subgroup_size = 32;
  uint32_t subgroup_min_size = 32;
  uint32_t subgroup_max_size = 32;
  bool subgroups_enabled = false;
  bool f16_supported = false;
  SubnormalMode f32_subnormals = SubnormalMode::kFlushToZero;
  SubnormalMode f16_subnormals = SubnormalMode::kFlushToZero;
  uint8_t transcendental_quantize_bits = 2;
  uint8_t max_transcendental_ulp = 3;
  bool disable_fma_contraction = true;
  bool canonicalize_nan_payloads = true;
  bool normalize_negative_zero = false;
  bool mask_subgroup_ballot_upper_lanes = true;

  bool operator==(const WgslPrecisionProfile&) const = default;
};

struct ProfileConfig {
  uint64_t session_seed = 0;
  OsPlatform os = OsPlatform::kWindows11;
  GpuHardwareTier tier = GpuHardwareTier::kNvidiaRtx;
  PrivacyPolicy privacy = PrivacyPolicy::kStrictPrivacy;
};

struct NormalizedWebGpuProfile {
  OsPlatform os = OsPlatform::kWindows11;
  GpuHardwareTier tier = GpuHardwareTier::kNvidiaRtx;
  PrivacyPolicy privacy = PrivacyPolicy::kStrictPrivacy;
  bool os_gpu_was_coerced = false;
  GpuAdapterInfo adapter_info;
  GpuSupportedLimits limits;
  GpuSupportedFeatures features;
  WgslPrecisionProfile wgsl_precision;

  bool operator==(const NormalizedWebGpuProfile&) const = default;
};

struct RequiredLimitsRequest {
  std::optional<uint32_t> max_texture_dimension_2d;
  std::optional<uint64_t> max_buffer_size;
  std::optional<uint32_t> min_uniform_buffer_offset_alignment;
};

struct DeviceNegotiationResult {
  bool accepted = false;
  std::string error_message;
  GpuSupportedLimits granted_limits;
  GpuSupportedFeatures granted_features;
};

struct ValidationResult {
  bool ok = true;
  std::string error_message;
};

enum class F32DeterminismTier : uint8_t {
  kStrictDeterministic = 0,
  kBalancedDeterministic = 1,
  kUnconstrained = 2,
};

struct ShaderSubgroupCoherenceResult {
  bool coherent = false;
  F32DeterminismTier f32_tier = F32DeterminismTier::kUnconstrained;
  uint32_t expected_min_subgroup_size = 0;
  uint32_t expected_max_subgroup_size = 0;
  std::string reason;

  bool operator==(const ShaderSubgroupCoherenceResult&) const = default;
};

[[nodiscard]] std::string_view ToString(OsPlatform os) noexcept;
[[nodiscard]] std::string_view ToString(GpuHardwareTier tier) noexcept;
[[nodiscard]] std::string_view ToSpecFeatureName(GpuFeatureName feature) noexcept;
[[nodiscard]] bool IsCoherentOsGpuPair(OsPlatform os, GpuHardwareTier tier) noexcept;
[[nodiscard]] GpuHardwareTier SelectDeterministicTierForOs(OsPlatform os, uint64_t session_seed) noexcept;
[[nodiscard]] GpuHardwareTier ResolveCoherentTier(OsPlatform os, GpuHardwareTier requested, uint64_t session_seed) noexcept;
[[nodiscard]] GpuSupportedLimits GetWebGpuDefaultLimits() noexcept;
[[nodiscard]] NormalizedWebGpuProfile SynthesizeProfile(const ProfileConfig& config);
[[nodiscard]] DeviceNegotiationResult NegotiateDevice(
    const NormalizedWebGpuProfile& adapter_profile,
    const RequiredLimitsRequest& required_limits,
    const GpuSupportedFeatures& required_features);
[[nodiscard]] float NormalizeWgslF32(float value, const WgslPrecisionProfile& precision) noexcept;
[[nodiscard]] std::array<uint32_t, 4> NormalizeSubgroupBallot(
    std::array<uint32_t, 4> ballot, const WgslPrecisionProfile& precision) noexcept;
[[nodiscard]] ValidationResult ValidateProfile(const NormalizedWebGpuProfile& profile);
[[nodiscard]] uint64_t ComputeProfileFingerprint(const NormalizedWebGpuProfile& profile) noexcept;
[[nodiscard]] F32DeterminismTier ClassifyF32DeterminismTier(
    const WgslPrecisionProfile& precision) noexcept;
[[nodiscard]] ShaderSubgroupCoherenceResult VerifyShaderSubgroupCoherence(
    std::string_view gpu_vendor,
    uint32_t subgroup_size,
    std::optional<OsPlatform> os = std::nullopt,
    const WgslPrecisionProfile* precision = nullptr);
[[nodiscard]] ShaderSubgroupCoherenceResult VerifyShaderSubgroupCoherence(
    const NormalizedWebGpuProfile& profile);
[[nodiscard]] bool VerifyStorageTextureFormatAnchor(
    const std::string& gpu_backend,
    const std::string& texture_format);
[[nodiscard]] std::uint32_t ClampComputeWorkgroupInvocations(
    std::uint32_t raw_invocations) noexcept;
[[nodiscard]] uint32_t ClampWorkgroupStorageBytes(
    uint32_t raw_bytes,
    uint32_t tier_max_bytes) noexcept;

}  // namespace prism::webgpu_wgsl

#endif  // PRISM_WEBGPU_WGSL_PRISM_WEBGPU_WGSL_LIMITS_H_
