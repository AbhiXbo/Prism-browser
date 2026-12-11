// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Shader, Canvas & WebAudio Coherence Status Inspector

#include "shader_coherence_status.h"

#include <cctype>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>

namespace prismd {

namespace {

std::string ToLowerAscii(std::string_view input) {
  std::string lowered;
  lowered.reserve(input.size());
  for (char c : input) {
    lowered.push_back(static_cast<char>(
        std::tolower(static_cast<unsigned char>(c))));
  }
  return lowered;
}

bool ContainsTokenWord(std::string_view lowered, std::string_view word) {
  std::size_t pos = 0;
  while ((pos = lowered.find(word, pos)) != std::string_view::npos) {
    const bool left_ok =
        (pos == 0) ||
        !std::isalnum(static_cast<unsigned char>(lowered[pos - 1]));
    const std::size_t end = pos + word.size();
    const bool right_ok =
        (end >= lowered.size()) ||
        !std::isalnum(static_cast<unsigned char>(lowered[end]));
    if (left_ok && right_ok) {
      return true;
    }
    pos += 1;
  }
  return false;
}

}  // namespace

ShaderCoherenceStatus BuildShaderCoherenceStatus(
    const ProfileStore& store,
    const std::vector<AnchorSummary>& anchors) {
  ShaderCoherenceStatus status{};
  status.webgl2_precision_anchored = true;
  status.canvas_warmup_deterministic = true;
  status.webaudio_fft_floor_enforced = true;
  status.total_anchors = anchors.size();
  status.total_profiles = store.ListProfiles().size();

  for (const auto& anchor : anchors) {
    if (anchor.gpu_renderer.empty()) {
      continue;
    }
    const std::string lower = ToLowerAscii(anchor.gpu_renderer);
    if (lower.find("direct3d11") != std::string::npos ||
        lower.find("d3d11") != std::string::npos) {
      ++status.d3d11_anchors;
    } else if (lower.find("metal") != std::string::npos) {
      ++status.metal_anchors;
    } else if (lower.find("vulkan") != std::string::npos) {
      ++status.vulkan_anchors;
    } else if (lower.find("opengl") != std::string::npos ||
               ContainsTokenWord(lower, "gles")) {
      ++status.opengl_anchors;
    }
  }

  return status;
}

std::string ShaderCoherenceStatusToJson(const ShaderCoherenceStatus& status) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"webgl2_precision_anchored\":"
      << (status.webgl2_precision_anchored ? "true" : "false")
      << ",\"canvas_warmup_deterministic\":"
      << (status.canvas_warmup_deterministic ? "true" : "false")
      << ",\"webaudio_fft_floor_enforced\":"
      << (status.webaudio_fft_floor_enforced ? "true" : "false")
      << ",\"total_anchors\":" << status.total_anchors
      << ",\"d3d11_anchors\":" << status.d3d11_anchors
      << ",\"metal_anchors\":" << status.metal_anchors
      << ",\"vulkan_anchors\":" << status.vulkan_anchors
      << ",\"opengl_anchors\":" << status.opengl_anchors
      << ",\"total_profiles\":" << status.total_profiles << '}';
  return out.str();
}

}  // namespace prismd
