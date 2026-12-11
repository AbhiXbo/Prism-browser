// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor GPU Vendor and Backend Summary Aggregator

#include "anchor_gpu_summary.h"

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

namespace prism::daemon {

namespace {

bool IsControlByte(unsigned char uch) noexcept {
  return uch < 0x20U || uch == 0x7FU;
}

bool IsAsciiAlnum(unsigned char uch) noexcept {
  return (uch >= '0' && uch <= '9') || (uch >= 'A' && uch <= 'Z') ||
         (uch >= 'a' && uch <= 'z');
}

double SanitizePercentage(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double clamped = std::clamp(value, 0.0, 100.0);
  return (clamped == 0.0) ? 0.0 : clamped;
}

std::string NormalizeRendererLowerAscii(std::string_view input) {
  std::string lowered;
  lowered.reserve(input.size());
  bool has_non_control = false;
  for (const char c : input) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (IsControlByte(uc)) {
      lowered.push_back(' ');
    } else {
      has_non_control = true;
      if (uc >= 'A' && uc <= 'Z') {
        lowered.push_back(static_cast<char>(uc - 'A' + 'a'));
      } else {
        lowered.push_back(c);
      }
    }
  }
  if (!has_non_control) {
    return {};
  }
  return lowered;
}

bool ContainsTokenWord(std::string_view lowered, std::string_view word) {
  if (word.empty() || lowered.size() < word.size()) {
    return false;
  }
  std::size_t pos = 0;
  while ((pos = lowered.find(word, pos)) != std::string_view::npos) {
    const bool left_ok =
        (pos == 0) ||
        !IsAsciiAlnum(static_cast<unsigned char>(lowered[pos - 1]));
    const std::size_t end = pos + word.size();
    const bool right_ok =
        (end >= lowered.size()) ||
        !IsAsciiAlnum(static_cast<unsigned char>(lowered[end]));
    if (left_ok && right_ok) {
      return true;
    }
    pos += 1;
  }
  return false;
}

std::string DeriveGpuVendor(std::string_view gpu_renderer) {
  const std::string lower = NormalizeRendererLowerAscii(gpu_renderer);
  if (lower.empty()) {
    return "Other";
  }

  if (lower.find("nvidia") != std::string::npos ||
      lower.find("geforce") != std::string::npos ||
      lower.find("quadro") != std::string::npos) {
    return "NVIDIA";
  }
  if (ContainsTokenWord(lower, "amd") ||
      lower.find("radeon") != std::string::npos ||
      ContainsTokenWord(lower, "ati")) {
    return "AMD";
  }
  if (lower.find("intel") != std::string::npos ||
      lower.find("iris") != std::string::npos) {
    return "Intel";
  }
  if (lower.find("apple") != std::string::npos) {
    return "Apple";
  }
  if (lower.find("qualcomm") != std::string::npos ||
      lower.find("adreno") != std::string::npos) {
    return "Qualcomm/Adreno";
  }
  if (lower.find("mali") != std::string::npos ||
      ContainsTokenWord(lower, "arm")) {
    return "ARM/Mali";
  }
  return "Other";
}

std::string DeriveGpuBackend(std::string_view gpu_renderer) {
  const std::string lower = NormalizeRendererLowerAscii(gpu_renderer);
  if (lower.empty()) {
    return "Other";
  }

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

std::vector<AnchorGpuBucket> BuildSortedBuckets(
    const std::map<std::string, std::size_t>& counts,
    std::size_t total_anchors) {
  std::vector<AnchorGpuBucket> buckets;
  buckets.reserve(counts.size());

  for (const auto& [name, count] : counts) {
    AnchorGpuBucket bucket{};
    bucket.name = name;
    bucket.count = count;
    bucket.percentage =
        (total_anchors == 0)
            ? 0.0
            : SanitizePercentage(100.0 * static_cast<double>(count) /
                                 static_cast<double>(total_anchors));
    buckets.push_back(std::move(bucket));
  }

  std::sort(buckets.begin(), buckets.end(),
            [](const AnchorGpuBucket& a, const AnchorGpuBucket& b) {
              if (a.count != b.count) {
                return a.count > b.count;
              }
              return a.name < b.name;
            });

  return buckets;
}

std::string JsonEscape(std::string_view s) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  std::string out;
  out.reserve(s.size() + 8);
  for (const char c : s) {
    const unsigned char uc = static_cast<unsigned char>(c);
    switch (uc) {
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
        if (IsControlByte(uc)) {
          out += "\\u00";
          out.push_back(kHexDigits[(uc >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uc & 0x0FU]);
        } else {
          out.push_back(c);
        }
        break;
    }
  }
  return out;
}

void AppendBucketArray(std::ostringstream& out,
                       const std::vector<AnchorGpuBucket>& buckets) {
  out << '[';
  for (std::size_t i = 0; i < buckets.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& bucket = buckets[i];
    const double safe_pct = SanitizePercentage(bucket.percentage);
    out << "{\"name\":\"" << JsonEscape(bucket.name)
        << "\",\"count\":" << bucket.count
        << ",\"percentage\":" << std::fixed << std::setprecision(2) << safe_pct
        << '}';
  }
  out << ']';
}

}  // namespace

AnchorGpuSummary BuildAnchorGpuSummary(
    const std::vector<AnchorSummary>& anchors) {
  AnchorGpuSummary summary{};
  if (anchors.empty()) {
    return summary;
  }

  summary.total_anchors = anchors.size();

  std::map<std::string, std::size_t> vendor_counts;
  std::map<std::string, std::size_t> backend_counts;

  for (const auto& anchor : anchors) {
    ++vendor_counts[DeriveGpuVendor(anchor.gpu_renderer)];
    ++backend_counts[DeriveGpuBackend(anchor.gpu_renderer)];
  }

  summary.by_vendor = BuildSortedBuckets(vendor_counts, summary.total_anchors);
  summary.by_backend =
      BuildSortedBuckets(backend_counts, summary.total_anchors);
  summary.unique_gpu_vendors = summary.by_vendor.size();
  summary.unique_backends = summary.by_backend.size();

  return summary;
}

std::string AnchorGpuSummaryToJson(const AnchorGpuSummary& summary) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  out << "{\"total_anchors\":" << summary.total_anchors
      << ",\"unique_gpu_vendors\":" << summary.unique_gpu_vendors
      << ",\"unique_backends\":" << summary.unique_backends
      << ",\"by_vendor\":";
  AppendBucketArray(out, summary.by_vendor);
  out << ",\"by_backend\":";
  AppendBucketArray(out, summary.by_backend);
  out << '}';

  return out.str();
}

}  // namespace prism::daemon
