// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WEBGL_LIMITS_H_
#define PRISM_WEBGL_LIMITS_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::webgl {

enum class TargetOs : std::uint8_t {
  kWindows,
  kMacOs,
  kLinux,
  kAndroid,
};

enum class GpuPreset : std::uint8_t {
  kNvidiaRtx4070,
  kNvidiaRtx4090,
  kAmdRx7800Xt,
  kIntelIrisXe,
  kAppleM3,
  kAppleM4,
  kQualcommAdreno750,
};

enum class WebGlVersion : std::uint8_t {
  kWebGl1,
  kWebGl2,
};

enum class GraphicsBackend : std::uint8_t {
  kAngleD3d11,
  kAngleMetal,
  kAngleOpenGl,
  kOpenGlEs,
};

enum class ShaderType : std::uint8_t {
  kVertexShader,
  kFragmentShader,
};

enum class PrecisionType : std::uint8_t {
  kLowFloat,
  kMediumFloat,
  kHighFloat,
  kLowInt,
  kMediumInt,
  kHighInt,
};

struct ShaderPrecisionFormat {
  std::int32_t range_min = 0;
  std::int32_t range_max = 0;
  std::int32_t precision = 0;
  constexpr bool operator==(const ShaderPrecisionFormat&) const noexcept = default;
};

struct ShaderStagePrecision {
  ShaderPrecisionFormat low_float;
  ShaderPrecisionFormat medium_float;
  ShaderPrecisionFormat high_float;
  ShaderPrecisionFormat low_int;
  ShaderPrecisionFormat medium_int;
  ShaderPrecisionFormat high_int;

  [[nodiscard]] constexpr ShaderPrecisionFormat Get(PrecisionType type) const noexcept {
    switch (type) {
      case PrecisionType::kLowFloat: return low_float;
      case PrecisionType::kMediumFloat: return medium_float;
      case PrecisionType::kHighFloat: return high_float;
      case PrecisionType::kLowInt: return low_int;
      case PrecisionType::kMediumInt: return medium_int;
      case PrecisionType::kHighInt: return high_int;
    }
    return {};
  }
  constexpr bool operator==(const ShaderStagePrecision&) const noexcept = default;
};

struct ShaderPrecisionProfile {
  ShaderStagePrecision vertex;
  ShaderStagePrecision fragment;

  [[nodiscard]] constexpr ShaderPrecisionFormat GetFormat(ShaderType stage, PrecisionType type) const noexcept {
    return (stage == ShaderType::kVertexShader) ? vertex.Get(type) : fragment.Get(type);
  }
  constexpr bool operator==(const ShaderPrecisionProfile&) const noexcept = default;
};

struct WebGlLimits {
  std::int32_t max_texture_size = 0;
  std::int32_t max_renderbuffer_size = 0;
  std::int32_t max_vertex_attribs = 0;
  std::int32_t max_varying_vectors = 0;
  std::int32_t max_combined_texture_image_units = 0;
  std::array<float, 2> aliased_line_width_range = {1.0f, 1.0f};
  std::array<float, 2> aliased_point_size_range = {1.0f, 1.0f};
  std::int32_t max_cube_map_texture_size = 0;
  std::int32_t max_3d_texture_size = 0;
  std::int32_t max_array_texture_layers = 0;
  std::int32_t max_samples = 0;
  std::int32_t max_draw_buffers = 0;
  std::int32_t max_color_attachments = 0;
};

struct WebGlProfile {
  GpuPreset preset = GpuPreset::kNvidiaRtx4070;
  TargetOs os = TargetOs::kWindows;
  GraphicsBackend backend = GraphicsBackend::kAngleD3d11;
  std::string unmasked_vendor_webgl;
  std::string unmasked_renderer_webgl;
  WebGlLimits limits;
  ShaderPrecisionProfile shader_precision;
  std::vector<std::string> webgl1_extensions;
  std::vector<std::string> webgl2_extensions;

  [[nodiscard]] const std::vector<std::string>& ExtensionsFor(WebGlVersion version) const noexcept {
    return (version == WebGlVersion::kWebGl1) ? webgl1_extensions : webgl2_extensions;
  }
};

enum class CoherenceSeverity : std::uint8_t { kError, kWarning };

struct CoherenceDiagnostic {
  CoherenceSeverity severity = CoherenceSeverity::kError;
  std::string code;
  std::string message;
};

struct CoherenceResult {
  bool ok = true;
  std::vector<CoherenceDiagnostic> diagnostics;
  [[nodiscard]] explicit operator bool() const noexcept { return ok; }
};

[[nodiscard]] std::string_view ToString(TargetOs os) noexcept;
[[nodiscard]] std::string_view ToString(GpuPreset preset) noexcept;
[[nodiscard]] std::string_view ToString(GraphicsBackend backend) noexcept;
[[nodiscard]] TargetOs DefaultOsForPreset(GpuPreset preset) noexcept;
[[nodiscard]] std::optional<WebGlProfile> SynthesizeWebGlProfile(TargetOs os, GpuPreset preset);
[[nodiscard]] WebGlProfile GetDefaultWebGlProfile(GpuPreset preset);
[[nodiscard]] CoherenceResult VerifyWebGlCoherence(TargetOs os, GpuPreset preset);
[[nodiscard]] CoherenceResult VerifyWebGlCoherence(TargetOs os, const WebGlProfile& profile);
[[nodiscard]] int ClampMaxColorAttachments(int raw_attachments) noexcept;
[[nodiscard]] int ClampMaxDrawBuffers(int raw_buffers) noexcept;
[[nodiscard]] std::int32_t ClampSamplerMaxAnisotropy(std::int32_t raw_anisotropy,
                                                     std::int32_t hardware_cap) noexcept;

}  // namespace prism::webgl

#endif  // PRISM_WEBGL_LIMITS_H_
