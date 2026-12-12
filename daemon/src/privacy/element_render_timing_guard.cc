// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Element Render Timing, Paint Timing, rAF Cadence &
// Event Timing Guard Inspector

#include "element_render_timing_guard.h"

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

double ClampElementRenderTimeQuantumMs(double value) {
  if (!std::isfinite(value)) {
    return kElementRenderTimeQuantumMsDefault;
  }
  const double clamped = std::clamp(value, kElementRenderTimeQuantumMsMin,
                                    kElementRenderTimeQuantumMsMax);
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

std::string ElementRenderTimingGuardReport::ToJson() const {
  const double safe_pct = SanitizeGuardPct(guard_pct);
  const double safe_quantum_ms =
      ClampElementRenderTimeQuantumMs(element_render_time_quantum_ms);

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::fixed << std::setprecision(2);

  out << '{'
      << EscapeJsonString("element_render_time_coarsened") << ':'
      << (element_render_time_coarsened ? "true" : "false") << ','
      << EscapeJsonString("element_render_time_quantum_ms") << ':'
      << safe_quantum_ms << ','
      << EscapeJsonString("paint_timing_subframe_coarsened") << ':'
      << (paint_timing_subframe_coarsened ? "true" : "false") << ','
      << EscapeJsonString("raf_cadence_bucketed") << ':'
      << (raf_cadence_bucketed ? "true" : "false") << ','
      << EscapeJsonString("event_timing_duration_quantized") << ':'
      << (event_timing_duration_quantized ? "true" : "false") << ','
      << EscapeJsonString("total_profiles") << ':' << total_profiles << ','
      << EscapeJsonString("guarded_profiles") << ':' << guarded_profiles << ','
      << EscapeJsonString("guard_pct") << ':' << safe_pct << ','
      << EscapeJsonString("profiles") << ":[";

  for (std::size_t i = 0; i < profiles.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& entry = profiles[i];
    const double entry_quantum_ms =
        ClampElementRenderTimeQuantumMs(entry.element_render_time_quantum_ms);
    out << '{'
        << EscapeJsonString("profile_id") << ':'
        << EscapeJsonString(entry.profile_id) << ','
        << EscapeJsonString("name") << ':' << EscapeJsonString(entry.name)
        << ',' << EscapeJsonString("os_family") << ':'
        << EscapeJsonString(entry.os_family) << ','
        << EscapeJsonString("anchored") << ':'
        << (entry.anchored ? "true" : "false") << ','
        << EscapeJsonString("element_render_time_coarsened") << ':'
        << (entry.element_render_time_coarsened ? "true" : "false") << ','
        << EscapeJsonString("element_render_time_quantum_ms") << ':'
        << entry_quantum_ms << ','
        << EscapeJsonString("paint_timing_subframe_coarsened") << ':'
        << (entry.paint_timing_subframe_coarsened ? "true" : "false") << ','
        << EscapeJsonString("raf_cadence_bucketed") << ':'
        << (entry.raf_cadence_bucketed ? "true" : "false") << ','
        << EscapeJsonString("event_timing_duration_quantized") << ':'
        << (entry.event_timing_duration_quantized ? "true" : "false") << ','
        << EscapeJsonString("guarded") << ':'
        << (entry.guarded ? "true" : "false") << '}';
  }

  out << "]}";
  return out.str();
}

ElementRenderTimingGuardReport BuildElementRenderTimingGuard(
    const std::vector<ProfileRecord>& profiles) {
  ElementRenderTimingGuardReport report;
  report.profiles.reserve(profiles.size());

  std::size_t active_profiles = 0;
  std::size_t guarded_count = 0;
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++active_profiles;

    const bool anchored = !profile.id.empty() && !profile.anchor_id.empty();
    ElementRenderTimingProfileAudit entry;
    entry.profile_id = profile.id;
    entry.name = profile.name;
    entry.os_family = InferOsFamily(profile.anchor_id);
    entry.anchored = anchored;
    entry.element_render_time_coarsened = anchored;
    entry.element_render_time_quantum_ms = kElementRenderTimeQuantumMsDefault;
    entry.paint_timing_subframe_coarsened = anchored;
    entry.raf_cadence_bucketed = anchored;
    entry.event_timing_duration_quantized = anchored;
    entry.guarded = anchored && entry.element_render_time_coarsened &&
                    entry.paint_timing_subframe_coarsened &&
                    entry.raf_cadence_bucketed &&
                    entry.event_timing_duration_quantized &&
                    std::isfinite(entry.element_render_time_quantum_ms) &&
                    entry.element_render_time_quantum_ms >=
                        kElementRenderTimeQuantumMsMin &&
                    entry.element_render_time_quantum_ms <=
                        kElementRenderTimeQuantumMsMax;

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

  report.element_render_time_coarsened = true;
  report.element_render_time_quantum_ms = kElementRenderTimeQuantumMsDefault;
  report.paint_timing_subframe_coarsened = true;
  report.raf_cadence_bucketed = true;
  report.event_timing_duration_quantized = true;
  return report;
}

std::string ElementRenderTimingGuardToJson(
    const ElementRenderTimingGuardReport& report) {
  return report.ToJson();
}

}  // namespace prismd
