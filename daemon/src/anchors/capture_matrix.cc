// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Capture Matrix Aggregator

#include "capture_matrix.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsControlByte(unsigned char uch) {
  return uch < 0x20U || uch == 0x7FU;
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_item > 0 && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count > rem / per_item) ? rem : (count * per_item);
  }
  return total;
}

std::string SanitizeKey(std::string_view input, std::string_view fallback) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (!IsControlByte(uch)) {
      out.push_back(ch);
    }
  }
  if (out.empty()) {
    return std::string(fallback);
  }
  return out;
}

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (IsControlByte(uch)) {
      out.push_back(' ');
    } else if (ch >= 'A' && ch <= 'Z') {
      out.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

std::string ClassifyGpuVendor(std::string_view gpu_renderer) {
  if (gpu_renderer.empty()) {
    return "other";
  }
  const std::string lower = ToLowerAscii(gpu_renderer);
  if (lower.find("nvidia") != std::string::npos) {
    return "nvidia";
  }
  if (lower.find("amd") != std::string::npos ||
      lower.find("radeon") != std::string::npos) {
    return "amd";
  }
  if (lower.find("intel") != std::string::npos) {
    return "intel";
  }
  if (lower.find("apple") != std::string::npos) {
    return "apple";
  }
  if (lower.find("adreno") != std::string::npos ||
      lower.find("qualcomm") != std::string::npos) {
    return "adreno";
  }
  if (lower.find("mali") != std::string::npos ||
      lower.find("arm") != std::string::npos) {
    return "mali";
  }
  return "other";
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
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
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uch));
          out.append(buf);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

void AppendCountMapJson(std::string& out,
                        const std::map<std::string, std::size_t>& counts) {
  out.push_back('{');
  bool first = true;
  for (const auto& [key, count] : counts) {
    if (!first) {
      out.push_back(',');
    }
    first = false;
    AppendJsonEscaped(out, key);
    out.push_back(':');
    out.append(std::to_string(count));
  }
  out.push_back('}');
}

}  // namespace

CaptureMatrixReport BuildCaptureMatrix(const std::vector<AnchorSummary>& anchors) {
  CaptureMatrixReport report{};
  if (anchors.empty()) {
    return report;
  }

  report.total_captures = anchors.size();

  std::map<std::pair<std::string, std::string>, std::size_t> cell_counts;

  for (const auto& anchor : anchors) {
    const std::string os_family = SanitizeKey(anchor.os_family, "unknown");
    const std::string vendor = ClassifyGpuVendor(anchor.gpu_renderer);
    ++report.by_os[os_family];
    ++report.by_vendor[vendor];
    ++cell_counts[{os_family, vendor}];
  }

  report.os_count = report.by_os.size();
  report.vendor_count = report.by_vendor.size();

  report.cells.reserve(cell_counts.size());
  for (const auto& [key, count] : cell_counts) {
    report.cells.push_back(CaptureMatrixCell{key.first, key.second, count});
  }

  return report;
}

std::string CaptureMatrixToJson(const CaptureMatrixReport& report) {
  std::string out;
  const std::size_t item_count =
      report.by_os.size() + report.by_vendor.size() + report.cells.size();
  out.reserve(ComputeSafeReserve(256U, item_count, 64U));

  out.append("{\"total_captures\":");
  out.append(std::to_string(report.total_captures));
  out.append(",\"os_count\":");
  out.append(std::to_string(report.os_count));
  out.append(",\"vendor_count\":");
  out.append(std::to_string(report.vendor_count));
  out.append(",\"by_os\":");
  AppendCountMapJson(out, report.by_os);
  out.append(",\"by_vendor\":");
  AppendCountMapJson(out, report.by_vendor);
  out.append(",\"cells\":[");

  for (std::size_t i = 0; i < report.cells.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const auto& cell = report.cells[i];
    out.append("{\"os_family\":");
    AppendJsonEscaped(out, cell.os_family);
    out.append(",\"gpu_vendor\":");
    AppendJsonEscaped(out, cell.gpu_vendor);
    out.append(",\"count\":");
    out.append(std::to_string(cell.count));
    out.push_back('}');
  }

  out.append("]}");
  return out;
}

}  // namespace prismd
