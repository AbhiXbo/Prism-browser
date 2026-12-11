// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Built-in Capture OS Family Breakdown

#include "capture_os_breakdown.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

std::string SanitizeOsFamily(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    if (!IsControlByte(static_cast<unsigned char>(ch))) {
      clean.push_back(ch);
    }
  }
  return clean;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (ch) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (IsControlByte(uch)) {
          out.append("\\u00");
          out.push_back(kHexDigits[(uch >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

std::string FormatFixedDouble(double value) {
  double safe_value = std::isfinite(value) ? value : 0.0;
  if (safe_value == 0.0) {
    safe_value = 0.0;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  return oss.str();
}

}  // namespace

CaptureOsBreakdown BuildCaptureOsBreakdown(
    const std::vector<AnchorSummary>& builtin_anchors) {
  CaptureOsBreakdown breakdown{};
  if (builtin_anchors.empty()) {
    return breakdown;
  }

  breakdown.total_builtin_captures = builtin_anchors.size();

  std::map<std::string, std::size_t> counts_by_os;
  for (const auto& anchor : builtin_anchors) {
    std::string clean_os = SanitizeOsFamily(anchor.os_family);
    if (clean_os.empty()) {
      clean_os = "unknown";
    }
    ++counts_by_os[clean_os];
  }

  breakdown.unique_os_families = counts_by_os.size();
  breakdown.by_os.reserve(counts_by_os.size());

  for (const auto& [os_family, count] : counts_by_os) {
    CaptureOsBucket bucket{};
    bucket.os_family = os_family;
    bucket.count = count;
    bucket.percentage =
        (breakdown.total_builtin_captures == 0)
            ? 0.0
            : (100.0 * static_cast<double>(count) /
               static_cast<double>(breakdown.total_builtin_captures));
    breakdown.by_os.push_back(std::move(bucket));
  }

  std::sort(breakdown.by_os.begin(), breakdown.by_os.end(),
            [](const CaptureOsBucket& a, const CaptureOsBucket& b) {
              if (a.count != b.count) {
                return a.count > b.count;
              }
              return a.os_family < b.os_family;
            });

  return breakdown;
}

std::string CaptureOsBreakdownToJson(const CaptureOsBreakdown& breakdown) {
  std::string out;
  out.reserve(128 + breakdown.by_os.size() * 64);

  out.append("{\"total_builtin_captures\":");
  out.append(std::to_string(breakdown.total_builtin_captures));
  out.append(",\"unique_os_families\":");
  out.append(std::to_string(breakdown.unique_os_families));
  out.append(",\"by_os\":[");

  for (std::size_t i = 0; i < breakdown.by_os.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const auto& bucket = breakdown.by_os[i];
    out.append("{\"os_family\":");
    AppendJsonEscaped(out, bucket.os_family);
    out.append(",\"count\":");
    out.append(std::to_string(bucket.count));
    out.append(",\"percentage\":");
    out.append(FormatFixedDouble(bucket.percentage));
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
