// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Canvas Shadow Blur, WebGPU Texture Format, Font &
// WebGL2 Guard Inspector

#include "canvas_shadow_blur_guard.h"

#include <algorithm>
#include <cctype>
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

double ClampShadowBlurMaxPx(double value) {
  if (!std::isfinite(value)) {
    return kCanvasShadowBlurMaxPxDefault;
  }
  const double clamped =
      std::clamp(value, kCanvasShadowBlurMaxPxMin, kCanvasShadowBlurMaxPxMax);
  double rounded = std::round(clamped * 100.0) / 100.0;
  if (rounded == 0.0) {
    rounded = 0.0;
  }
  return rounded;
}

double SanitizeGuardPct(double pct) {
  if (!std::isfinite(pct)) {
    return 0.0;
  }
  const double clamped = std::clamp(pct, 0.0, 100.0);
  double rounded = std::round(clamped * 100.0) / 100.0;
  if (rounded == 0.0) {
    rounded = 0.0;
  }
  return rounded;
}

std::string InferOsFamily(std::string_view anchor_id) {
  std::string lower;
  lower.reserve(anchor_id.size());
  for (char raw_ch : anchor_id) {
    const unsigned char ch = static_cast<unsigned char>(raw_ch);
    lower.push_back(static_cast<char>(std::tolower(ch)));
  }

  if (lower.find("win") != std::string::npos) {
    return "windows";
  }
  if (lower.find("mac") != std::string::npos ||
      lower.find("darwin") != std::string::npos ||
      lower.find("osx") != std::string::npos) {
    return "macos";
  }
  if (lower.find("android") != std::string::npos) {
    return "android";
  }
  if (lower.find("ios") != std::string::npos ||
      lower.find("iphone") != std::string::npos ||
      lower.find("ipad") != std::string::npos) {
    return "ios";
  }
  if (lower.find("linux") != std::string::npos ||
      lower.find("ubuntu") != std::string::npos ||
      lower.find("debian") != std::string::npos ||
      lower.find("fedora") != std::string::npos ||
      lower.find("arch") != std::string::npos) {
    return "linux";
  }
  return "unknown";
}

}  // namespace

std::string CanvasShadowBlurGuardReport::ToJson() const {
  const double safe_pct = SanitizeGuardPct(guard_pct);
  const double safe_max_px = ClampShadowBlurMaxPx(canvas_shadow_blur_max_px);

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::fixed << std::setprecision(2);

  out << '{'
      << EscapeJsonString("canvas_shadow_blur_quantized") << ':'
      << (canvas_shadow_blur_quantized ? "true" : "false") << ','
      << EscapeJsonString("canvas_shadow_blur_max_px") << ':' << safe_max_px
      << ',' << EscapeJsonString("webgpu_texture_format_tier_clamped") << ':'
      << (webgpu_texture_format_tier_clamped ? "true" : "false") << ','
      << EscapeJsonString("font_synthesis_small_caps_anchored") << ':'
      << (font_synthesis_small_caps_anchored ? "true" : "false") << ','
      << EscapeJsonString("webgl2_draw_buffers_anchored") << ':'
      << (webgl2_draw_buffers_anchored ? "true" : "false") << ','
      << EscapeJsonString("total_profiles") << ':' << total_profiles << ','
      << EscapeJsonString("guarded_profiles") << ':' << guarded_profiles << ','
      << EscapeJsonString("guard_pct") << ':' << safe_pct << ','
      << EscapeJsonString("profiles") << ":[";

  for (std::size_t i = 0; i < profiles.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& entry = profiles[i];
    const double entry_max_px =
        ClampShadowBlurMaxPx(entry.canvas_shadow_blur_max_px);
    out << '{'
        << EscapeJsonString("profile_id") << ':'
        << EscapeJsonString(entry.profile_id) << ','
        << EscapeJsonString("name") << ':' << EscapeJsonString(entry.name)
        << ',' << EscapeJsonString("os_family") << ':'
        << EscapeJsonString(entry.os_family) << ','
        << EscapeJsonString("anchored") << ':'
        << (entry.anchored ? "true" : "false") << ','
        << EscapeJsonString("canvas_shadow_blur_quantized") << ':'
        << (entry.canvas_shadow_blur_quantized ? "true" : "false") << ','
        << EscapeJsonString("canvas_shadow_blur_max_px") << ':' << entry_max_px
        << ',' << EscapeJsonString("webgpu_texture_format_tier_clamped") << ':'
        << (entry.webgpu_texture_format_tier_clamped ? "true" : "false") << ','
        << EscapeJsonString("font_synthesis_small_caps_anchored") << ':'
        << (entry.font_synthesis_small_caps_anchored ? "true" : "false") << ','
        << EscapeJsonString("webgl2_draw_buffers_anchored") << ':'
        << (entry.webgl2_draw_buffers_anchored ? "true" : "false") << ','
        << EscapeJsonString("guarded") << ':'
        << (entry.guarded ? "true" : "false") << '}';
  }

  out << "]}";
  return out.str();
}

CanvasShadowBlurGuardReport BuildCanvasShadowBlurGuard(
    const std::vector<ProfileRecord>& profiles) {
  CanvasShadowBlurGuardReport report;
  report.profiles.reserve(profiles.size());

  std::size_t active_profiles = 0;
  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++active_profiles;

    const bool anchored = !profile.id.empty() && !profile.anchor_id.empty();
    CanvasShadowBlurProfileAudit entry;
    entry.profile_id = profile.id;
    entry.name = profile.name;
    entry.os_family = InferOsFamily(profile.anchor_id);
    entry.anchored = anchored;
    entry.canvas_shadow_blur_quantized = anchored;
    entry.canvas_shadow_blur_max_px = kCanvasShadowBlurMaxPxDefault;
    entry.webgpu_texture_format_tier_clamped = anchored;
    entry.font_synthesis_small_caps_anchored = anchored;
    entry.webgl2_draw_buffers_anchored = anchored;
    entry.guarded = anchored && entry.canvas_shadow_blur_quantized &&
                    entry.webgpu_texture_format_tier_clamped &&
                    entry.font_synthesis_small_caps_anchored &&
                    entry.webgl2_draw_buffers_anchored &&
                    std::isfinite(entry.canvas_shadow_blur_max_px) &&
                    entry.canvas_shadow_blur_max_px >=
                        kCanvasShadowBlurMaxPxMin &&
                    entry.canvas_shadow_blur_max_px <=
                        kCanvasShadowBlurMaxPxMax;

    if (entry.guarded) {
      ++guarded_count;
    }
    report.profiles.push_back(std::move(entry));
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
    report.guard_pct = SanitizeGuardPct(raw_pct);
  }

  report.canvas_shadow_blur_quantized = true;
  report.canvas_shadow_blur_max_px = kCanvasShadowBlurMaxPxDefault;
  report.webgpu_texture_format_tier_clamped = true;
  report.font_synthesis_small_caps_anchored = true;
  report.webgl2_draw_buffers_anchored = true;
  return report;
}

std::string CanvasShadowBlurGuardToJson(
    const CanvasShadowBlurGuardReport& report) {
  return report.ToJson();
}

}  // namespace prismd
