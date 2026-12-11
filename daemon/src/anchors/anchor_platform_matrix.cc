// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor OS Family x GPU Backend Matrix Aggregator

#include "anchor_platform_matrix.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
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
  if (word.empty()) {
    return false;
  }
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

std::string DeriveGpuBackend(std::string_view gpu_renderer) {
  if (gpu_renderer.empty()) {
    return "Other";
  }
  const std::string lower = ToLowerAscii(gpu_renderer);

  if (lower.find("direct3d11") != std::string::npos ||
      lower.find("d3d11") != std::string::npos) {
    return "Direct3D11";
  }
  if (lower.find("direct3d12") != std::string::npos ||
      lower.find("d3d12") != std::string::npos) {
    return "Direct3D12";
  }
  if (lower.find("direct3d9") != std::string::npos ||
      lower.find("d3d9") != std::string::npos) {
    return "Direct3D9";
  }
  if (lower.find("metal") != std::string::npos) {
    return "Metal";
  }
  if (lower.find("vulkan") != std::string::npos) {
    return "Vulkan";
  }
  if (lower.find("opengl es") != std::string::npos ||
      ContainsTokenWord(lower, "gles")) {
    return "OpenGL ES";
  }
  if (lower.find("opengl") != std::string::npos) {
    return "OpenGL";
  }
  if (lower.find("webgpu") != std::string::npos) {
    return "WebGPU";
  }
  if (lower.find("swiftshader") != std::string::npos ||
      lower.find("llvmpipe") != std::string::npos) {
    return "Software";
  }
  return "Other";
}

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char c : s) {
    switch (c) {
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
      default: {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x20U || uc == 0x7FU) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uc));
          out += buf;
        } else {
          out.push_back(c);
        }
        break;
      }
    }
  }
  return out;
}

}  // namespace

AnchorPlatformMatrix BuildAnchorPlatformMatrix(
    const std::vector<AnchorSummary>& anchors) {
  AnchorPlatformMatrix matrix{};
  if (anchors.empty()) {
    return matrix;
  }
  matrix.total_anchors = anchors.size();

  std::map<std::pair<std::string, std::string>, std::size_t> pair_counts;
  for (const auto& anchor : anchors) {
    const std::string backend = DeriveGpuBackend(anchor.gpu_renderer);
    ++pair_counts[{anchor.os_family, backend}];
  }

  matrix.cells.reserve(pair_counts.size());
  for (const auto& [pair_key, count] : pair_counts) {
    AnchorPlatformCell cell{};
    cell.os_family = pair_key.first;
    cell.backend = pair_key.second;
    cell.count = count;
    cell.percentage =
        (matrix.total_anchors == 0)
            ? 0.0
            : (100.0 * static_cast<double>(count) /
               static_cast<double>(matrix.total_anchors));
    matrix.cells.push_back(std::move(cell));
  }

  std::sort(matrix.cells.begin(), matrix.cells.end(),
            [](const AnchorPlatformCell& a, const AnchorPlatformCell& b) {
              if (a.count != b.count) {
                return a.count > b.count;
              }
              if (a.os_family != b.os_family) {
                return a.os_family < b.os_family;
              }
              return a.backend < b.backend;
            });

  matrix.unique_pairs = matrix.cells.size();
  return matrix;
}

std::string AnchorPlatformMatrixToJson(const AnchorPlatformMatrix& matrix) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  out << "{\"total_anchors\":" << matrix.total_anchors
      << ",\"unique_pairs\":" << matrix.unique_pairs
      << ",\"cells\":[";

  for (std::size_t i = 0; i < matrix.cells.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& cell = matrix.cells[i];
    double safe_pct = std::isfinite(cell.percentage) ? cell.percentage : 0.0;
    if (safe_pct == 0.0 || (safe_pct < 0.0 && safe_pct > -0.005)) {
      safe_pct = 0.0;
    }
    out << "{\"os_family\":\"" << JsonEscape(cell.os_family)
        << "\",\"backend\":\"" << JsonEscape(cell.backend)
        << "\",\"count\":" << cell.count
        << ",\"percentage\":" << std::fixed << std::setprecision(2) << safe_pct
        << '}';
  }

  out << "]}";
  return out.str();
}

}  // namespace prismd
