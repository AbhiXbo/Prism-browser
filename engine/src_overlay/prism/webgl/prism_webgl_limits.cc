// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_webgl_limits.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::webgl {
namespace {

constexpr ShaderPrecisionProfile MakeDesktopPrecision() noexcept {
  constexpr ShaderStagePrecision kStage{
      .low_float = {127, 127, 23},
      .medium_float = {127, 127, 23},
      .high_float = {127, 127, 23},
      .low_int = {31, 30, 0},
      .medium_int = {31, 30, 0},
      .high_int = {31, 30, 0},
  };
  return ShaderPrecisionProfile{.vertex = kStage, .fragment = kStage};
}

constexpr ShaderPrecisionProfile MakeAdrenoMobilePrecision() noexcept {
  constexpr ShaderStagePrecision kStage{
      .low_float = {15, 15, 10},
      .medium_float = {15, 15, 10},
      .high_float = {127, 127, 23},
      .low_int = {15, 15, 0},
      .medium_int = {15, 15, 0},
      .high_int = {31, 30, 0},
  };
  return ShaderPrecisionProfile{.vertex = kStage, .fragment = kStage};
}

std::vector<std::string> MakeAngleD3d11WebGl1Extensions() {
  return {
      "ANGLE_instanced_arrays", "EXT_blend_minmax", "EXT_clip_control",
      "EXT_color_buffer_half_float", "EXT_depth_clamp", "EXT_disjoint_timer_query",
      "EXT_float_blend", "EXT_frag_depth", "EXT_polygon_offset_clamp",
      "EXT_shader_texture_lod", "EXT_sRGB", "EXT_texture_compression_bptc",
      "EXT_texture_compression_rgtc", "EXT_texture_filter_anisotropic",
      "KHR_parallel_shader_compile", "OES_element_index_uint",
      "OES_fbo_render_mipmap", "OES_standard_derivatives", "OES_texture_float",
      "OES_texture_float_linear", "OES_texture_half_float",
      "OES_texture_half_float_linear", "OES_vertex_array_object",
      "WEBGL_color_buffer_float", "WEBGL_compressed_texture_s3tc",
      "WEBGL_compressed_texture_s3tc_srgb", "WEBGL_debug_renderer_info",
      "WEBGL_debug_shaders", "WEBGL_depth_texture", "WEBGL_draw_buffers",
      "WEBGL_lose_context", "WEBGL_multi_draw",
  };
}

std::vector<std::string> MakeAngleD3d11WebGl2Extensions() {
  return {
      "EXT_clip_control", "EXT_color_buffer_float", "EXT_color_buffer_half_float",
      "EXT_conservative_depth", "EXT_depth_clamp", "EXT_disjoint_timer_query_webgl2",
      "EXT_float_blend", "EXT_polygon_offset_clamp", "EXT_render_snorm",
      "EXT_texture_compression_bptc", "EXT_texture_compression_rgtc",
      "EXT_texture_filter_anisotropic", "EXT_texture_norm16",
      "KHR_parallel_shader_compile", "OES_draw_buffers_indexed",
      "OES_texture_float_linear", "OVR_multiview2", "WEBGL_clip_cull_distance",
      "WEBGL_compressed_texture_s3tc", "WEBGL_compressed_texture_s3tc_srgb",
      "WEBGL_debug_renderer_info", "WEBGL_debug_shaders", "WEBGL_lose_context",
      "WEBGL_multi_draw", "WEBGL_provoking_vertex",
  };
}

std::vector<std::string> MakeLinuxOpenGlWebGl1Extensions() {
  auto exts = MakeAngleD3d11WebGl1Extensions();
  exts.emplace_back("WEBGL_compressed_texture_etc");
  std::sort(exts.begin(), exts.end());
  return exts;
}

std::vector<std::string> MakeLinuxOpenGlWebGl2Extensions() {
  auto exts = MakeAngleD3d11WebGl2Extensions();
  exts.emplace_back("WEBGL_compressed_texture_etc");
  std::sort(exts.begin(), exts.end());
  return exts;
}

std::vector<std::string> MakeAngleMetalWebGl1Extensions() {
  auto exts = MakeAngleD3d11WebGl1Extensions();
  exts.emplace_back("WEBGL_compressed_texture_astc");
  exts.emplace_back("WEBGL_compressed_texture_etc");
  std::sort(exts.begin(), exts.end());
  return exts;
}

std::vector<std::string> MakeAngleMetalWebGl2Extensions() {
  auto exts = MakeAngleD3d11WebGl2Extensions();
  exts.emplace_back("WEBGL_compressed_texture_astc");
  exts.emplace_back("WEBGL_compressed_texture_etc");
  std::sort(exts.begin(), exts.end());
  return exts;
}

std::vector<std::string> MakeAdrenoWebGl1Extensions() {
  return {
      "ANGLE_instanced_arrays", "EXT_blend_minmax", "EXT_color_buffer_half_float",
      "EXT_float_blend", "EXT_frag_depth", "EXT_shader_texture_lod", "EXT_sRGB",
      "EXT_texture_filter_anisotropic", "KHR_parallel_shader_compile",
      "OES_element_index_uint", "OES_standard_derivatives", "OES_texture_float",
      "OES_texture_half_float", "OES_vertex_array_object",
      "WEBGL_compressed_texture_astc", "WEBGL_compressed_texture_etc",
      "WEBGL_debug_renderer_info", "WEBGL_depth_texture", "WEBGL_lose_context",
  };
}

std::vector<std::string> MakeAdrenoWebGl2Extensions() {
  return {
      "EXT_color_buffer_float", "EXT_color_buffer_half_float", "EXT_float_blend",
      "EXT_texture_filter_anisotropic", "EXT_texture_norm16",
      "KHR_parallel_shader_compile", "OES_draw_buffers_indexed",
      "OES_texture_float_linear", "OVR_multiview2",
      "WEBGL_compressed_texture_astc", "WEBGL_compressed_texture_etc",
      "WEBGL_debug_renderer_info", "WEBGL_lose_context", "WEBGL_multi_draw",
  };
}

[[nodiscard]] constexpr bool IsValidOs(TargetOs os) noexcept {
  switch (os) {
    case TargetOs::kWindows:
    case TargetOs::kMacOs:
    case TargetOs::kLinux:
    case TargetOs::kAndroid:
      return true;
  }
  return false;
}

[[nodiscard]] inline bool IsValidAliasedRange(
    const std::array<float, 2>& range) noexcept {
  return std::isfinite(range[0]) && std::isfinite(range[1]) &&
         range[0] > 0.0f && range[0] <= range[1];
}

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (unsigned char c : input) {
    out.push_back(
        (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : static_cast<char>(c));
  }
  return out;
}

bool ContainsInsensitive(std::string_view h, std::string_view n) {
  return ToLowerAscii(h).find(ToLowerAscii(n)) != std::string::npos;
}

void AddError(CoherenceResult& result, std::string code, std::string message) {
  result.ok = false;
  result.diagnostics.push_back(CoherenceDiagnostic{CoherenceSeverity::kError, std::move(code), std::move(message)});
}

}  // namespace

std::string_view ToString(TargetOs os) noexcept {
  switch (os) {
    case TargetOs::kWindows: return "Windows";
    case TargetOs::kMacOs: return "macOS";
    case TargetOs::kLinux: return "Linux";
    case TargetOs::kAndroid: return "Android";
  }
  return "UnknownOS";
}

std::string_view ToString(GpuPreset preset) noexcept {
  switch (preset) {
    case GpuPreset::kNvidiaRtx4070: return "NVIDIA GeForce RTX 4070";
    case GpuPreset::kNvidiaRtx4090: return "NVIDIA GeForce RTX 4090";
    case GpuPreset::kAmdRx7800Xt: return "AMD Radeon RX 7800 XT";
    case GpuPreset::kIntelIrisXe: return "Intel Iris Xe Graphics";
    case GpuPreset::kAppleM3: return "Apple M3";
    case GpuPreset::kAppleM4: return "Apple M4";
    case GpuPreset::kQualcommAdreno750: return "Qualcomm Adreno 750";
  }
  return "UnknownGPU";
}

std::string_view ToString(GraphicsBackend backend) noexcept {
  switch (backend) {
    case GraphicsBackend::kAngleD3d11: return "ANGLE Direct3D11";
    case GraphicsBackend::kAngleMetal: return "ANGLE Metal";
    case GraphicsBackend::kAngleOpenGl: return "ANGLE OpenGL";
    case GraphicsBackend::kOpenGlEs: return "OpenGL ES";
  }
  return "UnknownBackend";
}

TargetOs DefaultOsForPreset(GpuPreset preset) noexcept {
  switch (preset) {
    case GpuPreset::kNvidiaRtx4070:
    case GpuPreset::kNvidiaRtx4090:
    case GpuPreset::kAmdRx7800Xt:
    case GpuPreset::kIntelIrisXe:
      return TargetOs::kWindows;
    case GpuPreset::kAppleM3:
    case GpuPreset::kAppleM4:
      return TargetOs::kMacOs;
    case GpuPreset::kQualcommAdreno750:
      return TargetOs::kAndroid;
  }
  return TargetOs::kWindows;
}

CoherenceResult VerifyWebGlCoherence(TargetOs os, GpuPreset preset) {
  CoherenceResult result;
  if (!IsValidOs(os)) {
    AddError(result, "INVALID_TARGET_OS", "Unsupported or out-of-range TargetOs value.");
    return result;
  }
  switch (preset) {
    case GpuPreset::kAppleM3:
    case GpuPreset::kAppleM4:
      if (os != TargetOs::kMacOs) {
        AddError(result, "OS_GPU_MISMATCH_APPLE_SILICON",
                 std::string(ToString(preset)) + " is only coherent on macOS, not " + std::string(ToString(os)) + ".");
      }
      break;
    case GpuPreset::kQualcommAdreno750:
      if (os != TargetOs::kAndroid) {
        AddError(result, "OS_GPU_MISMATCH_ADRENO_MOBILE",
                 "Qualcomm Adreno 750 is only coherent on Android, not " + std::string(ToString(os)) + ".");
      }
      break;
    case GpuPreset::kNvidiaRtx4070:
    case GpuPreset::kNvidiaRtx4090:
    case GpuPreset::kAmdRx7800Xt:
    case GpuPreset::kIntelIrisXe:
      if (os != TargetOs::kWindows && os != TargetOs::kLinux) {
        AddError(result, "OS_GPU_MISMATCH_DESKTOP_GPU",
                 std::string(ToString(preset)) + " is incoherent on " + std::string(ToString(os)) + ".");
      }
      break;
    default:
      AddError(result, "INVALID_GPU_PRESET", "Unsupported or out-of-range GpuPreset value.");
      break;
  }
  return result;
}

std::optional<WebGlProfile> SynthesizeWebGlProfile(TargetOs os, GpuPreset preset) {
  if (!VerifyWebGlCoherence(os, preset).ok) return std::nullopt;
  WebGlProfile p;
  p.preset = preset;
  p.os = os;

  switch (preset) {
    case GpuPreset::kNvidiaRtx4070:
    case GpuPreset::kNvidiaRtx4090: {
      const bool is_4090 = (preset == GpuPreset::kNvidiaRtx4090);
      p.shader_precision = MakeDesktopPrecision();
      if (os == TargetOs::kWindows) {
        p.backend = GraphicsBackend::kAngleD3d11;
        p.unmasked_vendor_webgl = "Google Inc. (NVIDIA)";
        p.unmasked_renderer_webgl = is_4090
            ? "ANGLE (NVIDIA, NVIDIA GeForce RTX 4090 (0x00002684) Direct3D11 vs_5_0 ps_5_0, D3D11)"
            : "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)";
        p.limits = {16384, 16384, 16, 30, 32, {1.0f, 1.0f}, {1.0f, 1024.0f}, 16384, 2048, 2048, 8, 8, 8};
        p.webgl1_extensions = MakeAngleD3d11WebGl1Extensions();
        p.webgl2_extensions = MakeAngleD3d11WebGl2Extensions();
      } else {
        p.backend = GraphicsBackend::kAngleOpenGl;
        p.unmasked_vendor_webgl = "Google Inc. (NVIDIA Corporation)";
        p.unmasked_renderer_webgl = is_4090
            ? "ANGLE (NVIDIA Corporation, NVIDIA GeForce RTX 4090/PCIe/SSE2, OpenGL 4.5.0)"
            : "ANGLE (NVIDIA Corporation, NVIDIA GeForce RTX 4070/PCIe/SSE2, OpenGL 4.5.0)";
        p.limits = {32768, 32768, 16, 31, 32, {1.0f, 10.0f}, {1.0f, 2047.0f}, 32768, 16384, 2048, 16, 8, 8};
        p.webgl1_extensions = MakeLinuxOpenGlWebGl1Extensions();
        p.webgl2_extensions = MakeLinuxOpenGlWebGl2Extensions();
      }
      break;
    }
    case GpuPreset::kAmdRx7800Xt:
      p.shader_precision = MakeDesktopPrecision();
      if (os == TargetOs::kWindows) {
        p.backend = GraphicsBackend::kAngleD3d11;
        p.unmasked_vendor_webgl = "Google Inc. (AMD)";
        p.unmasked_renderer_webgl = "ANGLE (AMD, AMD Radeon RX 7800 XT (0x0000747E) Direct3D11 vs_5_0 ps_5_0, D3D11)";
        p.limits = {16384, 16384, 16, 30, 32, {1.0f, 1.0f}, {1.0f, 1024.0f}, 16384, 2048, 2048, 8, 8, 8};
        p.webgl1_extensions = MakeAngleD3d11WebGl1Extensions();
        p.webgl2_extensions = MakeAngleD3d11WebGl2Extensions();
      } else {
        p.backend = GraphicsBackend::kAngleOpenGl;
        p.unmasked_vendor_webgl = "Google Inc. (AMD)";
        p.unmasked_renderer_webgl = "ANGLE (AMD, AMD Radeon RX 7800 XT (radeonsi, navi32), OpenGL 4.6 Mesa 24.2.0)";
        p.limits = {16384, 16384, 16, 32, 32, {1.0f, 1.0f}, {1.0f, 2048.0f}, 16384, 2048, 2048, 8, 8, 8};
        p.webgl1_extensions = MakeLinuxOpenGlWebGl1Extensions();
        p.webgl2_extensions = MakeLinuxOpenGlWebGl2Extensions();
      }
      break;
    case GpuPreset::kIntelIrisXe:
      p.shader_precision = MakeDesktopPrecision();
      if (os == TargetOs::kWindows) {
        p.backend = GraphicsBackend::kAngleD3d11;
        p.unmasked_vendor_webgl = "Google Inc. (Intel)";
        p.unmasked_renderer_webgl = "ANGLE (Intel, Intel(R) Iris(R) Xe Graphics (0x00009A49) Direct3D11 vs_5_0 ps_5_0, D3D11)";
        p.limits = {16384, 16384, 16, 30, 32, {1.0f, 1.0f}, {1.0f, 1024.0f}, 16384, 2048, 2048, 8, 8, 8};
        p.webgl1_extensions = MakeAngleD3d11WebGl1Extensions();
        p.webgl2_extensions = MakeAngleD3d11WebGl2Extensions();
      } else {
        p.backend = GraphicsBackend::kAngleOpenGl;
        p.unmasked_vendor_webgl = "Google Inc. (Intel)";
        p.unmasked_renderer_webgl = "ANGLE (Intel, Mesa Intel(R) Xe Graphics (TGL GT2), OpenGL 4.6 Mesa 24.2.0)";
        p.limits = {16384, 16384, 16, 32, 32, {1.0f, 1.0f}, {1.0f, 255.0f}, 16384, 2048, 2048, 8, 8, 8};
        p.webgl1_extensions = MakeLinuxOpenGlWebGl1Extensions();
        p.webgl2_extensions = MakeLinuxOpenGlWebGl2Extensions();
      }
      break;
    case GpuPreset::kAppleM3:
    case GpuPreset::kAppleM4: {
      const bool is_m4 = (preset == GpuPreset::kAppleM4);
      p.backend = GraphicsBackend::kAngleMetal;
      p.shader_precision = MakeDesktopPrecision();
      p.unmasked_vendor_webgl = "Google Inc. (Apple)";
      p.unmasked_renderer_webgl = is_m4
          ? "ANGLE (Apple, ANGLE Metal Renderer: Apple M4, Unspecified Version)"
          : "ANGLE (Apple, ANGLE Metal Renderer: Apple M3, Unspecified Version)";
      p.limits = {16384, 16384, 16, 31, 32, {1.0f, 1.0f}, {1.0f, 511.0f}, 16384, 2048, 2048, 4, 8, 8};
      p.webgl1_extensions = MakeAngleMetalWebGl1Extensions();
      p.webgl2_extensions = MakeAngleMetalWebGl2Extensions();
      break;
    }
    case GpuPreset::kQualcommAdreno750:
      p.backend = GraphicsBackend::kOpenGlEs;
      p.shader_precision = MakeAdrenoMobilePrecision();
      p.unmasked_vendor_webgl = "Qualcomm";
      p.unmasked_renderer_webgl = "Adreno (TM) 750";
      p.limits = {16384, 16384, 16, 31, 32, {1.0f, 1.0f}, {1.0f, 1023.5f}, 16384, 2048, 2048, 4, 8, 8};
      p.webgl1_extensions = MakeAdrenoWebGl1Extensions();
      p.webgl2_extensions = MakeAdrenoWebGl2Extensions();
      break;
  }
  return p;
}

WebGlProfile GetDefaultWebGlProfile(GpuPreset preset) {
  if (auto profile = SynthesizeWebGlProfile(DefaultOsForPreset(preset), preset);
      profile.has_value()) {
    return std::move(*profile);
  }
  return *SynthesizeWebGlProfile(TargetOs::kWindows, GpuPreset::kNvidiaRtx4070);
}

CoherenceResult VerifyWebGlCoherence(TargetOs os, const WebGlProfile& profile) {
  CoherenceResult res = VerifyWebGlCoherence(os, profile.preset);
  if (os == TargetOs::kMacOs && ContainsInsensitive(profile.unmasked_renderer_webgl, "Direct3D11")) {
    AddError(res, "BACKEND_MISMATCH_D3D11_ON_MACOS", "Direct3D11 renderer cannot exist on macOS.");
  }
  if (os == TargetOs::kWindows && ContainsInsensitive(profile.unmasked_renderer_webgl, "Metal")) {
    AddError(res, "BACKEND_MISMATCH_METAL_ON_WINDOWS", "Apple Metal renderer cannot exist on Windows.");
  }
  if (profile.limits.max_texture_size < 4096 || profile.limits.max_vertex_attribs < 16) {
    AddError(res, "UNREALISTIC_WEBGL_LIMITS", "WebGL hardware limits below modern baseline.");
  }
  if (profile.limits.max_renderbuffer_size < 0 ||
      profile.limits.max_varying_vectors < 0 ||
      profile.limits.max_combined_texture_image_units < 0 ||
      profile.limits.max_cube_map_texture_size < 0 ||
      profile.limits.max_3d_texture_size < 0 ||
      profile.limits.max_array_texture_layers < 0 ||
      profile.limits.max_samples < 0 ||
      profile.limits.max_draw_buffers < 0 ||
      profile.limits.max_color_attachments < 0) {
    AddError(res, "NEGATIVE_WEBGL_LIMITS", "WebGL hardware limits must not be negative.");
  }
  if (!IsValidAliasedRange(profile.limits.aliased_line_width_range) ||
      !IsValidAliasedRange(profile.limits.aliased_point_size_range)) {
    AddError(res, "INVALID_WEBGL_ALIASED_RANGE",
             "WebGL aliased line/point size ranges must be finite, positive, and ordered.");
  }
  return res;
}

int ClampMaxColorAttachments(int raw_attachments) noexcept {
  return std::clamp(raw_attachments, 4, 8);
}

int ClampMaxDrawBuffers(int raw_buffers) noexcept {
  return std::clamp(raw_buffers, 4, 8);
}

std::int32_t ClampSamplerMaxAnisotropy(std::int32_t raw_anisotropy,
                                       std::int32_t hardware_cap) noexcept {
  const std::int32_t effective_cap =
      (std::min)((std::max)(hardware_cap, std::int32_t{1}), std::int32_t{16});
  return std::clamp(raw_anisotropy, std::int32_t{1}, effective_cap);
}

}  // namespace prism::webgl
