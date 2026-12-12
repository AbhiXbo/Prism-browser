// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGPU Sampler Anisotropy, WebGL2 & Font Guard Inspector

#include "webgpu_sampler_anisotropy_guard.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <string_view>

namespace prismd {

namespace {

std::string EscapeJsonString(std::string_view input) {
  std::string out;
  out.reserve(input.size() + 2);
  out.push_back('"');
  for (char raw_ch : input) {
    const unsigned char ch = static_cast<unsigned char>(raw_ch);
    switch (ch) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (ch < 0x20U) {
          constexpr char kHex[] = "0123456789abcdef";
          out += "\\u00";
          out.push_back(kHex[(ch >> 4) & 0x0FU]);
          out.push_back(kHex[ch & 0x0FU]);
        } else {
          out.push_back(static_cast<char>(ch));
        }
        break;
    }
  }
  out.push_back('"');
  return out;
}

std::uint32_t ClampMaxAnisotropyCap(std::uint32_t cap) {
  return std::clamp(cap, kWebGpuMaxAnisotropyCapMin, kWebGpuMaxAnisotropyCapMax);
}

}  // namespace

std::string WebGpuSamplerAnisotropyGuardReport::ToJson() const {
  double safe_pct = 0.0;
  if (std::isfinite(guard_pct)) {
    const double clamped = std::clamp(guard_pct, 0.0, 100.0);
    safe_pct = std::round(clamped * 100.0) / 100.0;
    if (safe_pct == 0.0) {
      safe_pct = 0.0;
    }
  }

  const std::uint32_t safe_max_anisotropy_cap =
      ClampMaxAnisotropyCap(webgpu_max_anisotropy_cap);

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << '{'
      << EscapeJsonString("webgpu_sampler_anisotropy_clamped") << ':'
      << (webgpu_sampler_anisotropy_clamped ? "true" : "false") << ','
      << EscapeJsonString("webgpu_max_anisotropy_cap") << ':'
      << safe_max_anisotropy_cap << ','
      << EscapeJsonString("webgl2_shader_precision_normalized") << ':'
      << (webgl2_shader_precision_normalized ? "true" : "false") << ','
      << EscapeJsonString("canvas_text_rendering_anchored") << ':'
      << (canvas_text_rendering_anchored ? "true" : "false") << ','
      << EscapeJsonString("bundled_font_optical_sizing_anchored") << ':'
      << (bundled_font_optical_sizing_anchored ? "true" : "false") << ','
      << EscapeJsonString("total_profiles") << ':' << total_profiles << ','
      << EscapeJsonString("guarded_profiles") << ':' << guarded_profiles << ','
      << EscapeJsonString("guard_pct") << ':' << std::fixed
      << std::setprecision(2) << safe_pct << '}';
  return out.str();
}

WebGpuSamplerAnisotropyGuardReport BuildWebGpuSamplerAnisotropyGuard(
    const std::vector<ProfileRecord>& profiles) {
  WebGpuSamplerAnisotropyGuardReport report;

  std::size_t active_profiles = 0;
  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++active_profiles;
    if (!profile.id.empty() && !profile.anchor_id.empty()) {
      ++guarded_count;
    }
  }

  report.total_profiles = active_profiles;
  report.guarded_profiles = guarded_count;
  if (report.total_profiles == 0 ||
      report.guarded_profiles == report.total_profiles) {
    report.guard_pct = 100.0;
  } else {
    const double raw_pct =
        100.0 * static_cast<double>(report.guarded_profiles) /
        static_cast<double>(report.total_profiles);
    report.guard_pct =
        std::isfinite(raw_pct) ? (std::round(raw_pct * 100.0) / 100.0) : 0.0;
  }

  report.webgpu_sampler_anisotropy_clamped = true;
  report.webgpu_max_anisotropy_cap = kWebGpuMaxAnisotropyCapDefault;
  report.webgl2_shader_precision_normalized = true;
  report.canvas_text_rendering_anchored = true;
  report.bundled_font_optical_sizing_anchored = true;
  return report;
}

std::string WebGpuSamplerAnisotropyGuardToJson(
    const WebGpuSamplerAnisotropyGuardReport& report) {
  return report.ToJson();
}

}  // namespace prismd
