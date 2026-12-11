// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor CPU Core Count and Memory Summary Aggregator

#include "anchor_cpu_summary.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool IsControlByte(char ch) {
  const unsigned char uc = static_cast<unsigned char>(ch);
  return uc < 0x20U || uc == 0x7FU;
}

std::string SanitizeAndTrimAscii(std::string_view input) {
  std::string clean;
  clean.reserve(input.size());
  for (const char ch : input) {
    if (!IsControlByte(ch)) {
      clean.push_back(ch);
    }
  }
  std::size_t start = 0;
  while (start < clean.size() && clean[start] == ' ') {
    ++start;
  }
  std::size_t end = clean.size();
  while (end > start && clean[end - 1] == ' ') {
    --end;
  }
  return clean.substr(start, end - start);
}

std::string ToLowerAscii(std::string_view input) {
  std::string lowered;
  lowered.reserve(input.size());
  for (const char c : input) {
    if (c >= 'A' && c <= 'Z') {
      lowered.push_back(static_cast<char>(c - 'A' + 'a'));
    } else {
      lowered.push_back(c);
    }
  }
  return lowered;
}

bool ContainsAny(std::string_view haystack,
                 std::initializer_list<std::string_view> needles) {
  for (std::string_view needle : needles) {
    if (!needle.empty() && haystack.find(needle) != std::string_view::npos) {
      return true;
    }
  }
  return false;
}

[[maybe_unused]] std::string FormatCoreCount(double cores) {
  if (!std::isfinite(cores) || cores <= 0.0 || cores > 1e9) {
    return {};
  }
  const auto rounded = static_cast<unsigned long long>(std::llround(cores));
  if (rounded == 0) {
    return {};
  }
  return std::to_string(rounded) + (rounded == 1 ? " core" : " cores");
}

[[maybe_unused]] std::string FormatMemoryGb(double memory_gb) {
  if (!std::isfinite(memory_gb) || memory_gb <= 0.0 || memory_gb > 1e9) {
    return {};
  }
  const double rounded = std::round(memory_gb);
  if (std::fabs(memory_gb - rounded) < 1e-6) {
    const auto whole = static_cast<unsigned long long>(rounded);
    if (whole == 0) {
      return {};
    }
    return std::to_string(whole) + " GB";
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(1) << memory_gb << " GB";
  return oss.str();
}

struct DerivedCpuProfile {
  std::string cores;
  std::string memory_gb;
};

DerivedCpuProfile DeriveCpuFromMetadata(const AnchorSummary& anchor) {
  const std::string os = ToLowerAscii(SanitizeAndTrimAscii(anchor.os_family));
  const std::string id = ToLowerAscii(SanitizeAndTrimAscii(anchor.anchor_id));
  const std::string gpu =
      ToLowerAscii(SanitizeAndTrimAscii(anchor.gpu_renderer));

  if (os == "macos" || os == "darwin" || os == "osx") {
    if (ContainsAny(id, {"ultra"}) || ContainsAny(gpu, {"ultra"})) {
      return {"24 cores", "64 GB"};
    }
    if (ContainsAny(id, {"max"}) || ContainsAny(gpu, {"max"})) {
      return {"14 cores", "32 GB"};
    }
    if (ContainsAny(id, {"pro", "studio"}) || ContainsAny(gpu, {"pro"})) {
      return {"12 cores", "16 GB"};
    }
    return {"8 cores", "8 GB"};
  }

  if (os == "windows" || os == "win32" || os == "win64") {
    if (ContainsAny(id, {"rtx40", "rtx30", "workstation", "4k"}) ||
        ContainsAny(gpu, {"rtx 40", "rtx 30", "rx 7", "rx 6"})) {
      return {"16 cores", "32 GB"};
    }
    if (ContainsAny(id, {"rtx", "qhd", "gaming"}) ||
        ContainsAny(gpu, {"rtx", "radeon"})) {
      return {"12 cores", "16 GB"};
    }
    return {"8 cores", "16 GB"};
  }

  if (os == "linux" || os == "ubuntu" || os == "fedora" || os == "debian") {
    if (ContainsAny(id, {"workstation", "server", "hidpi", "4k"}) ||
        ContainsAny(gpu, {"rtx", "rx 7", "rx 6"})) {
      return {"16 cores", "32 GB"};
    }
    return {"8 cores", "16 GB"};
  }

  if (os == "android") {
    if (ContainsAny(id, {"tablet", "pad", "pro", "ultra"})) {
      return {"8 cores", "8 GB"};
    }
    return {"8 cores", "6 GB"};
  }

  if (os == "ios" || os == "iphone") {
    return {"6 cores", "6 GB"};
  }

  if (os == "ipados" || os == "ipad") {
    return {"8 cores", "8 GB"};
  }

  if (os == "chromeos" || os == "cros") {
    return {"4 cores", "8 GB"};
  }

  return {"unknown", "unknown"};
}

template <typename AnchorT>
std::string ResolveAnchorCores(const AnchorT& anchor,
                               const DerivedCpuProfile& fallback) {
  if constexpr (requires { anchor.hardware_concurrency; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.hardware_concurrency)>>) {
      std::string formatted =
          FormatCoreCount(static_cast<double>(anchor.hardware_concurrency));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_cores =
          SanitizeAndTrimAscii(anchor.hardware_concurrency);
      if (!explicit_cores.empty()) {
        return explicit_cores;
      }
    }
  }
  if constexpr (requires { anchor.cpu_cores; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.cpu_cores)>>) {
      std::string formatted =
          FormatCoreCount(static_cast<double>(anchor.cpu_cores));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_cores = SanitizeAndTrimAscii(anchor.cpu_cores);
      if (!explicit_cores.empty()) {
        return explicit_cores;
      }
    }
  }
  if constexpr (requires { anchor.cores; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.cores)>>) {
      std::string formatted =
          FormatCoreCount(static_cast<double>(anchor.cores));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_cores = SanitizeAndTrimAscii(anchor.cores);
      if (!explicit_cores.empty()) {
        return explicit_cores;
      }
    }
  }
  std::string safe_fallback = SanitizeAndTrimAscii(fallback.cores);
  return safe_fallback.empty() ? std::string("unknown") : safe_fallback;
}

template <typename AnchorT>
std::string ResolveAnchorMemoryGb(const AnchorT& anchor,
                                  const DerivedCpuProfile& fallback) {
  if constexpr (requires { anchor.device_memory_gb; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.device_memory_gb)>>) {
      std::string formatted =
          FormatMemoryGb(static_cast<double>(anchor.device_memory_gb));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_mem = SanitizeAndTrimAscii(anchor.device_memory_gb);
      if (!explicit_mem.empty()) {
        return explicit_mem;
      }
    }
  }
  if constexpr (requires { anchor.memory_gb; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.memory_gb)>>) {
      std::string formatted =
          FormatMemoryGb(static_cast<double>(anchor.memory_gb));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_mem = SanitizeAndTrimAscii(anchor.memory_gb);
      if (!explicit_mem.empty()) {
        return explicit_mem;
      }
    }
  }
  if constexpr (requires { anchor.ram_gb; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.ram_gb)>>) {
      std::string formatted =
          FormatMemoryGb(static_cast<double>(anchor.ram_gb));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_mem = SanitizeAndTrimAscii(anchor.ram_gb);
      if (!explicit_mem.empty()) {
        return explicit_mem;
      }
    }
  }
  std::string safe_fallback = SanitizeAndTrimAscii(fallback.memory_gb);
  return safe_fallback.empty() ? std::string("unknown") : safe_fallback;
}

std::vector<AnchorCpuBucket> BuildSortedBuckets(
    const std::map<std::string, std::size_t>& counts,
    std::size_t total_anchors) {
  std::vector<AnchorCpuBucket> buckets;
  buckets.reserve(counts.size());

  for (const auto& [label, count] : counts) {
    AnchorCpuBucket bucket{};
    bucket.label = label;
    bucket.count = count;
    const double pct =
        (total_anchors == 0)
            ? 0.0
            : (100.0 * static_cast<double>(count) /
               static_cast<double>(total_anchors));
    bucket.percentage = std::isfinite(pct) ? pct : 0.0;
    buckets.push_back(std::move(bucket));
  }

  std::sort(buckets.begin(), buckets.end(),
            [](const AnchorCpuBucket& lhs, const AnchorCpuBucket& rhs) {
              if (lhs.count != rhs.count) {
                return lhs.count > rhs.count;
              }
              return lhs.label < rhs.label;
            });

  return buckets;
}

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (const char c : s) {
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

void AppendBucketArray(std::ostringstream& out,
                       const std::vector<AnchorCpuBucket>& buckets) {
  out << '[';
  for (std::size_t i = 0; i < buckets.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& bucket = buckets[i];
    double safe_pct =
        std::isfinite(bucket.percentage) ? bucket.percentage : 0.0;
    if (std::fabs(safe_pct) < 0.005) {
      safe_pct = 0.0;
    }
    out << "{\"label\":\"" << JsonEscape(bucket.label)
        << "\",\"count\":" << bucket.count
        << ",\"percentage\":" << std::fixed << std::setprecision(2) << safe_pct
        << '}';
  }
  out << ']';
}

}  // namespace

AnchorCpuSummary BuildAnchorCpuSummary(
    const std::vector<AnchorSummary>& anchors) {
  AnchorCpuSummary summary{};
  if (anchors.empty()) {
    return summary;
  }

  summary.total_anchors = anchors.size();

  std::map<std::string, std::size_t> core_counts;
  std::map<std::string, std::size_t> memory_counts;

  for (const auto& anchor : anchors) {
    const DerivedCpuProfile fallback = DeriveCpuFromMetadata(anchor);
    ++core_counts[ResolveAnchorCores(anchor, fallback)];
    ++memory_counts[ResolveAnchorMemoryGb(anchor, fallback)];
  }

  summary.by_cores = BuildSortedBuckets(core_counts, summary.total_anchors);
  summary.by_memory_gb =
      BuildSortedBuckets(memory_counts, summary.total_anchors);
  summary.unique_core_counts = summary.by_cores.size();
  summary.unique_memory_gb = summary.by_memory_gb.size();

  return summary;
}

std::string AnchorCpuSummaryToJson(const AnchorCpuSummary& summary) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  out << "{\"total_anchors\":" << summary.total_anchors
      << ",\"unique_core_counts\":" << summary.unique_core_counts
      << ",\"unique_memory_gb\":" << summary.unique_memory_gb
      << ",\"by_cores\":";
  AppendBucketArray(out, summary.by_cores);
  out << ",\"by_memory_gb\":";
  AppendBucketArray(out, summary.by_memory_gb);
  out << '}';

  return out.str();
}

}  // namespace prismd
