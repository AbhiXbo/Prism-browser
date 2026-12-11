// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WEBGL2_PRISM_WEBGL2_SHADER_PRECISION_H_
#define PRISM_WEBGL2_PRISM_WEBGL2_SHADER_PRECISION_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace prism::webgl2 {

namespace gl {

inline constexpr std::uint32_t kFragmentShader = 0x8B30U;
inline constexpr std::uint32_t kVertexShader = 0x8B31U;

inline constexpr std::uint32_t kLowFloat = 0x8DF0U;
inline constexpr std::uint32_t kMediumFloat = 0x8DF1U;
inline constexpr std::uint32_t kHighFloat = 0x8DF2U;
inline constexpr std::uint32_t kLowInt = 0x8DF3U;
inline constexpr std::uint32_t kMediumInt = 0x8DF4U;
inline constexpr std::uint32_t kHighInt = 0x8DF5U;

inline constexpr std::uint32_t kMaxDrawBuffers = 0x8824U;
inline constexpr std::uint32_t kMaxColorAttachments = 0x8CDFU;
inline constexpr std::uint32_t kMaxSamples = 0x8D57U;
inline constexpr std::uint32_t kMax3DTextureSize = 0x8073U;
inline constexpr std::uint32_t kMaxArrayTextureLayers = 0x88FFU;
inline constexpr std::uint32_t kMaxTextureMaxAnisotropyExt = 0x84FFU;

}  // namespace gl

enum class GpuProfile : std::uint8_t {
  kNvidiaD3D11Windows = 0,
  kAppleMetalMacOS = 1,
  kAmdRadvLinux = 2,
  kQualcommAdrenoAndroid = 3,
};

struct ShaderPrecisionFormat {
  std::int32_t range_min = 0;
  std::int32_t range_max = 0;
  std::int32_t precision = 0;

  constexpr bool operator==(const ShaderPrecisionFormat&) const noexcept = default;
};

struct CapabilityLimits {
  std::int32_t max_draw_buffers = 0;
  std::int32_t max_color_attachments = 0;
  std::int32_t max_samples = 0;
  std::int32_t max_3d_texture_size = 0;
  std::int32_t max_array_texture_layers = 0;
  float max_texture_max_anisotropy = 1.0f;

  constexpr bool operator==(const CapabilityLimits&) const noexcept = default;
};

class WebGL2ShaderPrecision final {
 public:
  explicit WebGL2ShaderPrecision(GpuProfile profile) noexcept;

  [[nodiscard]] GpuProfile profile() const noexcept { return profile_; }
  [[nodiscard]] std::string_view profile_name() const noexcept;

  [[nodiscard]] std::optional<ShaderPrecisionFormat> GetShaderPrecisionFormat(
      std::uint32_t shader_type,
      std::uint32_t precision_type) const noexcept;

  [[nodiscard]] const CapabilityLimits& GetCapabilityLimits() const noexcept;

  [[nodiscard]] std::optional<std::int32_t> GetParameterInt(
      std::uint32_t pname) const noexcept;

  [[nodiscard]] std::optional<float> GetParameterFloat(
      std::uint32_t pname) const noexcept;

  [[nodiscard]] std::span<const std::string_view> GetSupportedExtensions() const noexcept;
  [[nodiscard]] bool IsExtensionSupported(std::string_view extension_name) const noexcept;
  [[nodiscard]] bool ValidateCoherence() const noexcept;

 private:
  GpuProfile profile_;
};

[[nodiscard]] bool VerifyBackendShaderPrecisionCoherence(
    const std::string& backend,
    int high_float_precision,
    int medium_float_precision);

[[nodiscard]] int DefaultHighFloatPrecisionForBackend(
    const std::string& backend);

// Default Resist Fingerprinting (RFP) timing granularity (60 Hz frame step).
inline constexpr double kTransformFeedbackRfpGranularityMs = 1000.0 / 60.0;

// Clamps a WebGL2 transform feedback query duration (ms) to RFP granularity.
// Returns false on null output pointer, non-finite input, or negative duration.
[[nodiscard]] bool VerifyTransformFeedbackTimingCoherence(
    double raw_ms,
    double* out_clamped_ms);

// Clamps MAX_VERTEX_UNIFORM_VECTORS / MAX_FRAGMENT_UNIFORM_VECTORS to
// canonical tier buckets (256, 512, 1024, 4096), capped by tier_max_vectors
// with a floor of 256.
[[nodiscard]] std::uint32_t ClampShaderUniformVec4Limit(
    std::uint32_t raw_limit,
    std::uint32_t tier_max_vectors) noexcept;

// Clamps WebGL2 MAX_COLOR_ATTACHMENTS to canonical hardware tiers {4, 8}.
[[nodiscard]] std::uint32_t ClampMaxColorAttachments(
    std::uint32_t raw_attachments) noexcept;

// Clamps WebGL2 MAX_UNIFORM_BLOCK_SIZE (bytes) into [16384, sanitized_tier_max],
// aligned down to a 16-byte multiple. A tier_max of 0 defaults to 65536;
// tier_max is clamped into [16384, 65536] and aligned down to a 16-byte multiple.
[[nodiscard]] std::uint32_t ClampMaxUniformBlockSizeBytes(
    std::uint32_t raw_bytes,
    std::uint32_t tier_max = 65536U) noexcept;

}  // namespace prism::webgl2

#endif  // PRISM_WEBGL2_PRISM_WEBGL2_SHADER_PRECISION_H_
