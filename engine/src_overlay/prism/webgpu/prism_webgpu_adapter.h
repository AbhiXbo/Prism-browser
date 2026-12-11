// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WEBGPU_ADAPTER_H_
#define PRISM_WEBGPU_ADAPTER_H_

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace prism::webgpu {

enum class OperatingSystem {
  kWindows,
  kLinux,
  kMacOS,
  kAndroid,
};

enum class GraphicsBackend {
  kD3D12,
  kVulkan,
  kMetal,
};

enum class GpuPreset {
  kNvidiaRtx4090,
  kNvidiaRtx4070,
  kAmdRx7800Xt,
  kAppleM3,
  kAppleM4,
  kIntelIrisXe,
  kQualcommAdreno750,
};

struct GPUAdapterInfo {
  std::string vendor;
  std::string architecture;
  std::string device;
  std::string description;
  std::uint32_t subgroup_min_size = 4;
  std::uint32_t subgroup_max_size = 128;
  bool is_fallback_adapter = false;
};

struct GPUSupportedLimits {
  std::uint32_t max_texture_dimension_1d = 8192;
  std::uint32_t max_texture_dimension_2d = 8192;
  std::uint32_t max_texture_dimension_3d = 2048;
  std::uint32_t max_texture_array_layers = 256;
  std::uint32_t max_bind_groups = 4;
  std::uint32_t max_bind_groups_plus_vertex_buffers = 24;
  std::uint32_t max_bindings_per_bind_group = 1000;
  std::uint32_t max_dynamic_uniform_buffers_per_pipeline_layout = 8;
  std::uint32_t max_dynamic_storage_buffers_per_pipeline_layout = 4;
  std::uint32_t max_sampled_textures_per_shader_stage = 16;
  std::uint32_t max_samplers_per_shader_stage = 16;
  std::uint32_t max_storage_buffers_per_shader_stage = 8;
  std::uint32_t max_storage_textures_per_shader_stage = 4;
  std::uint32_t max_uniform_buffers_per_shader_stage = 12;
  std::uint64_t max_uniform_buffer_binding_size = 65536;
  std::uint64_t max_storage_buffer_binding_size = 134217728;
  std::uint32_t min_uniform_buffer_offset_alignment = 256;
  std::uint32_t min_storage_buffer_offset_alignment = 256;
  std::uint32_t max_vertex_buffers = 8;
  std::uint64_t max_buffer_size = 268435456;
  std::uint32_t max_vertex_attributes = 16;
  std::uint32_t max_vertex_buffer_array_stride = 2048;
  std::uint32_t max_inter_stage_shader_variables = 16;
  std::uint32_t max_color_attachments = 8;
  std::uint32_t max_color_attachment_bytes_per_sample = 32;
  std::uint32_t max_compute_workgroup_storage_size = 16384;
  std::uint32_t max_compute_invocations_per_workgroup = 256;
  std::uint32_t max_compute_workgroup_size_x = 256;
  std::uint32_t max_compute_workgroup_size_y = 256;
  std::uint32_t max_compute_workgroup_size_z = 64;
  std::uint32_t max_compute_workgroups_per_dimension = 65535;
};

struct GPUSupportedFeatures {
  std::set<std::string> features;

  [[nodiscard]] bool Has(std::string_view feature_name) const;
  void Insert(std::string feature_name);
};

struct WebGpuProfile {
  GpuPreset preset = GpuPreset::kNvidiaRtx4090;
  OperatingSystem os = OperatingSystem::kWindows;
  GraphicsBackend backend = GraphicsBackend::kD3D12;
  GPUAdapterInfo adapter_info;
  GPUSupportedLimits limits;
  GPUSupportedFeatures features;
};

struct ParityResult {
  bool is_valid = false;
  std::vector<std::string> mismatches;

  [[nodiscard]] explicit operator bool() const noexcept { return is_valid; }
};

[[nodiscard]] bool IsSupportedPresetForOs(GpuPreset preset,
                                          OperatingSystem os) noexcept;

[[nodiscard]] std::optional<WebGpuProfile> SynthesizeWebGpuProfile(
    GpuPreset preset,
    OperatingSystem os,
    bool expose_detailed_adapter_strings = false);

[[nodiscard]] ParityResult VerifyWebGpuWebGlParity(
    OperatingSystem os,
    const WebGpuProfile& webgpu_profile,
    std::string_view webgl_renderer_str);

[[nodiscard]] std::string_view ToString(OperatingSystem os) noexcept;
[[nodiscard]] std::string_view ToString(GraphicsBackend backend) noexcept;
[[nodiscard]] std::string_view ToString(GpuPreset preset) noexcept;

[[nodiscard]] std::uint64_t QuantizeWebGpuTimestampNs(
    std::uint64_t raw_ns) noexcept;

[[nodiscard]] bool IsWebGpuBackendAllowedForOs(const std::string& os_family,
                                               const std::string& backend);

[[nodiscard]] bool VerifyComputeWorkgroupLimitsAnchor(
    std::int32_t max_x,
    std::int32_t max_invocations) noexcept;

[[nodiscard]] std::uint32_t ClampAdapterFeatureTierMask(
    std::uint32_t raw_mask,
    std::uint32_t tier_allowed_mask) noexcept;

[[nodiscard]] std::uint32_t ClampStorageBufferOffsetAlignment(
    std::uint32_t raw_alignment,
    std::uint32_t tier_min_alignment) noexcept;

[[nodiscard]] std::uint32_t ClampMaxBindGroupsPlusVertexBuffers(
    std::uint32_t raw_limit,
    std::uint32_t tier_max) noexcept;

[[nodiscard]] std::uint32_t ClampSamplerMaxAnisotropy(
    std::uint32_t raw_anisotropy,
    std::uint32_t tier_max) noexcept;

[[nodiscard]] std::uint32_t ClampVertexBufferArrayStride(
    std::uint32_t raw_stride,
    std::uint32_t tier_max = 2048U) noexcept;

}  // namespace prism::webgpu

#endif  // PRISM_WEBGPU_ADAPTER_H_
