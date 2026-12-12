// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebGL2 Uniform Block, WebGPU Compute Workgroup,
// Canvas ImageBitmap Color Space & Font Stretch Family Guard Inspector

#include "webgl2_uniform_block_guard.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <string_view>
#include <utility>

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

std::uint32_t ClampWebGl2MaxUniformBlockSizeBytes(std::uint32_t value) {
  const std::uint32_t clamped = std::clamp(
      value, kWebGl2MaxUniformBlockSizeBytesMin,
      kWebGl2MaxUniformBlockSizeBytesMax);
  const std::uint32_t aligned =
      (clamped / kWebGl2UniformBlockSizeAlignmentBytes) *
      kWebGl2UniformBlockSizeAlignmentBytes;
  return std::clamp(aligned, kWebGl2MaxUniformBlockSizeBytesMin,
                    kWebGl2MaxUniformBlockSizeBytesMax);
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

std::string WebGl2UniformBlockGuardReport::ToJson() const {
  const double safe_pct = SanitizeGuardPct(guard_pct);
  const std::uint32_t safe_max_uniform_block_size_bytes =
      ClampWebGl2MaxUniformBlockSizeBytes(webgl2_max_uniform_block_size_bytes);

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::fixed << std::setprecision(2);

  out << '{'
      << EscapeJsonString("webgl2_max_uniform_block_size_bytes") << ':'
      << safe_max_uniform_block_size_bytes << ','
      << EscapeJsonString("webgpu_compute_workgroup_invocations_clamped") << ':'
      << (webgpu_compute_workgroup_invocations_clamped ? "true" : "false")
      << ','
      << EscapeJsonString("canvas_image_bitmap_color_space_anchored") << ':'
      << (canvas_image_bitmap_color_space_anchored ? "true" : "false") << ','
      << EscapeJsonString("font_stretch_family_anchored") << ':'
      << (font_stretch_family_anchored ? "true" : "false") << ','
      << EscapeJsonString("total_profiles") << ':' << total_profiles << ','
      << EscapeJsonString("guarded_profiles") << ':' << guarded_profiles << ','
      << EscapeJsonString("guard_pct") << ':' << safe_pct << ','
      << EscapeJsonString("profiles") << ":[";

  for (std::size_t i = 0; i < profiles.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& entry = profiles[i];
    const std::uint32_t entry_max_uniform_block_size_bytes =
        ClampWebGl2MaxUniformBlockSizeBytes(
            entry.webgl2_max_uniform_block_size_bytes);
    out << '{'
        << EscapeJsonString("profile_id") << ':'
        << EscapeJsonString(entry.profile_id) << ','
        << EscapeJsonString("name") << ':' << EscapeJsonString(entry.name)
        << ',' << EscapeJsonString("os_family") << ':'
        << EscapeJsonString(entry.os_family) << ','
        << EscapeJsonString("anchored") << ':'
        << (entry.anchored ? "true" : "false") << ','
        << EscapeJsonString("webgl2_max_uniform_block_size_bytes") << ':'
        << entry_max_uniform_block_size_bytes << ','
        << EscapeJsonString("webgpu_compute_workgroup_invocations_clamped")
        << ':'
        << (entry.webgpu_compute_workgroup_invocations_clamped ? "true"
                                                               : "false")
        << ','
        << EscapeJsonString("canvas_image_bitmap_color_space_anchored") << ':'
        << (entry.canvas_image_bitmap_color_space_anchored ? "true" : "false")
        << ',' << EscapeJsonString("font_stretch_family_anchored") << ':'
        << (entry.font_stretch_family_anchored ? "true" : "false") << ','
        << EscapeJsonString("guarded") << ':'
        << (entry.guarded ? "true" : "false") << '}';
  }

  out << "]}";
  return out.str();
}

WebGl2UniformBlockGuardReport BuildWebGl2UniformBlockGuard(
    const std::vector<ProfileRecord>& profiles) {
  WebGl2UniformBlockGuardReport report;
  report.profiles.reserve(profiles.size());

  std::size_t active_profiles = 0;
  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++active_profiles;

    const bool anchored = !profile.id.empty() && !profile.anchor_id.empty();
    WebGl2UniformBlockProfileAudit entry;
    entry.profile_id = profile.id;
    entry.name = profile.name;
    entry.os_family = InferOsFamily(profile.anchor_id);
    entry.anchored = anchored;
    entry.webgl2_max_uniform_block_size_bytes =
        kWebGl2MaxUniformBlockSizeBytesDefault;
    entry.webgpu_compute_workgroup_invocations_clamped = anchored;
    entry.canvas_image_bitmap_color_space_anchored = anchored;
    entry.font_stretch_family_anchored = anchored;
    const bool valid_uniform_block_size =
        entry.webgl2_max_uniform_block_size_bytes >=
            kWebGl2MaxUniformBlockSizeBytesMin &&
        entry.webgl2_max_uniform_block_size_bytes <=
            kWebGl2MaxUniformBlockSizeBytesMax &&
        (entry.webgl2_max_uniform_block_size_bytes %
         kWebGl2UniformBlockSizeAlignmentBytes) == 0U;
    entry.guarded = anchored && valid_uniform_block_size &&
                    entry.webgpu_compute_workgroup_invocations_clamped &&
                    entry.canvas_image_bitmap_color_space_anchored &&
                    entry.font_stretch_family_anchored;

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

  report.webgl2_max_uniform_block_size_bytes =
      kWebGl2MaxUniformBlockSizeBytesDefault;
  report.webgpu_compute_workgroup_invocations_clamped = true;
  report.canvas_image_bitmap_color_space_anchored = true;
  report.font_stretch_family_anchored = true;
  return report;
}

std::string WebGl2UniformBlockGuardToJson(
    const WebGl2UniformBlockGuardReport& report) {
  return report.ToJson();
}

}  // namespace prismd
