// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Screen Resolution and DPR Summary Aggregator

#include "anchor_screen_summary.h"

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

bool IsAsciiWhitespace(unsigned char ch) {
  return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\v' ||
         ch == '\f';
}

bool IsControlByte(unsigned char ch) {
  return ch < 0x20U || ch == 0x7FU;
}

[[maybe_unused]] bool ContainsControlBytes(std::string_view input) {
  for (const char c : input) {
    if (IsControlByte(static_cast<unsigned char>(c))) {
      return true;
    }
  }
  return false;
}

std::string TrimAscii(std::string_view input) {
  std::size_t start = 0;
  while (start < input.size() &&
         IsAsciiWhitespace(static_cast<unsigned char>(input[start]))) {
    ++start;
  }
  std::size_t end = input.size();
  while (end > start &&
         IsAsciiWhitespace(static_cast<unsigned char>(input[end - 1]))) {
    --end;
  }
  return std::string(input.substr(start, end - start));
}

std::string SanitizeMetadataField(std::string_view input) {
  std::string cleaned;
  cleaned.reserve(input.size());
  for (const char c : input) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (IsAsciiWhitespace(uc)) {
      cleaned.push_back(' ');
    } else if (!IsControlByte(uc)) {
      cleaned.push_back(c);
    }
  }
  return TrimAscii(cleaned);
}

std::string ToLowerAscii(std::string_view input) {
  std::string lowered;
  lowered.reserve(input.size());
  for (const char c : input) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc >= static_cast<unsigned char>('A') &&
        uc <= static_cast<unsigned char>('Z')) {
      lowered.push_back(static_cast<char>(uc + ('a' - 'A')));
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

[[maybe_unused]] std::string FormatDprValue(double dpr) {
  if (!std::isfinite(dpr) || dpr <= 0.0) {
    return {};
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << dpr;
  std::string formatted = oss.str();
  while (formatted.size() > 3 && formatted.back() == '0' &&
         formatted[formatted.size() - 2] != '.') {
    formatted.pop_back();
  }
  formatted.push_back('x');
  return formatted;
}

struct DerivedScreenProfile {
  std::string resolution;
  std::string dpr;
};

DerivedScreenProfile DeriveScreenFromMetadata(const AnchorSummary& anchor) {
  const std::string os = ToLowerAscii(SanitizeMetadataField(anchor.os_family));
  const std::string id = ToLowerAscii(SanitizeMetadataField(anchor.anchor_id));
  const std::string gpu =
      ToLowerAscii(SanitizeMetadataField(anchor.gpu_renderer));

  if (os == "macos" || os == "darwin" || os == "osx") {
    if (ContainsAny(id, {"pro", "max", "studio"}) ||
        ContainsAny(gpu, {"pro", "max", "ultra"})) {
      return {"1512x982", "2.0x"};
    }
    return {"1440x900", "2.0x"};
  }

  if (os == "windows" || os == "win32" || os == "win64") {
    if (ContainsAny(id, {"rtx40", "rtx30", "4k", "qhd"}) ||
        ContainsAny(gpu, {"rtx 40", "rtx 30", "rx 7", "rx 6"})) {
      return {"2560x1440", "1.0x"};
    }
    return {"1920x1080", "1.0x"};
  }

  if (os == "linux" || os == "ubuntu" || os == "fedora" || os == "debian") {
    if (ContainsAny(id, {"hidpi", "4k"})) {
      return {"3840x2160", "2.0x"};
    }
    return {"1920x1080", "1.0x"};
  }

  if (os == "android") {
    if (ContainsAny(id, {"tablet", "pad"})) {
      return {"1280x800", "2.0x"};
    }
    return {"412x915", "3.0x"};
  }

  if (os == "ios" || os == "iphone") {
    return {"390x844", "3.0x"};
  }

  if (os == "ipados" || os == "ipad") {
    return {"1024x1366", "2.0x"};
  }

  if (os == "chromeos" || os == "cros") {
    return {"1366x768", "1.0x"};
  }

  return {"unknown", "unknown"};
}

template <typename AnchorT>
std::string ResolveAnchorResolution(const AnchorT& anchor,
                                    const DerivedScreenProfile& fallback) {
  if constexpr (requires { anchor.screen_resolution; }) {
    std::string explicit_res = TrimAscii(anchor.screen_resolution);
    if (!explicit_res.empty() && !ContainsControlBytes(explicit_res)) {
      return explicit_res;
    }
  }
  if constexpr (requires { anchor.screen_width; anchor.screen_height; }) {
    if (anchor.screen_width > 0 && anchor.screen_height > 0) {
      return std::to_string(anchor.screen_width) + "x" +
             std::to_string(anchor.screen_height);
    }
  }
  return fallback.resolution.empty() ? std::string("unknown")
                                     : fallback.resolution;
}

template <typename AnchorT>
std::string ResolveAnchorDpr(const AnchorT& anchor,
                             const DerivedScreenProfile& fallback) {
  if constexpr (requires { anchor.dpr; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.dpr)>>) {
      std::string formatted = FormatDprValue(static_cast<double>(anchor.dpr));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_dpr = TrimAscii(anchor.dpr);
      if (!explicit_dpr.empty() && !ContainsControlBytes(explicit_dpr)) {
        return explicit_dpr;
      }
    }
  }
  if constexpr (requires { anchor.device_pixel_ratio; }) {
    if constexpr (std::is_arithmetic_v<
                      std::remove_cvref_t<decltype(anchor.device_pixel_ratio)>>) {
      std::string formatted =
          FormatDprValue(static_cast<double>(anchor.device_pixel_ratio));
      if (!formatted.empty()) {
        return formatted;
      }
    } else {
      std::string explicit_dpr = TrimAscii(anchor.device_pixel_ratio);
      if (!explicit_dpr.empty() && !ContainsControlBytes(explicit_dpr)) {
        return explicit_dpr;
      }
    }
  }
  return fallback.dpr.empty() ? std::string("unknown") : fallback.dpr;
}

std::vector<AnchorScreenBucket> BuildSortedBuckets(
    const std::map<std::string, std::size_t>& counts,
    std::size_t total_anchors) {
  std::vector<AnchorScreenBucket> buckets;
  if (counts.empty()) {
    return buckets;
  }
  buckets.reserve(counts.size());

  for (const auto& [label, count] : counts) {
    AnchorScreenBucket bucket{};
    bucket.label = label;
    bucket.count = count;
    bucket.percentage =
        (total_anchors == 0)
            ? 0.0
            : (100.0 * static_cast<double>(count) /
               static_cast<double>(total_anchors));
    buckets.push_back(std::move(bucket));
  }

  std::sort(buckets.begin(), buckets.end(),
            [](const AnchorScreenBucket& lhs, const AnchorScreenBucket& rhs) {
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
        if (IsControlByte(uc)) {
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
                       const std::vector<AnchorScreenBucket>& buckets) {
  out << '[';
  for (std::size_t i = 0; i < buckets.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& bucket = buckets[i];
    double safe_pct =
        std::isfinite(bucket.percentage) ? bucket.percentage : 0.0;
    if (safe_pct > -0.005 && safe_pct <= 0.0) {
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

AnchorScreenSummary BuildAnchorScreenSummary(
    const std::vector<AnchorSummary>& anchors) {
  AnchorScreenSummary summary{};
  if (anchors.empty()) {
    return summary;
  }

  summary.total_anchors = anchors.size();

  std::map<std::string, std::size_t> resolution_counts;
  std::map<std::string, std::size_t> dpr_counts;

  for (const auto& anchor : anchors) {
    const DerivedScreenProfile fallback = DeriveScreenFromMetadata(anchor);
    ++resolution_counts[ResolveAnchorResolution(anchor, fallback)];
    ++dpr_counts[ResolveAnchorDpr(anchor, fallback)];
  }

  summary.by_resolution =
      BuildSortedBuckets(resolution_counts, summary.total_anchors);
  summary.by_dpr = BuildSortedBuckets(dpr_counts, summary.total_anchors);
  summary.unique_resolutions = summary.by_resolution.size();
  summary.unique_dprs = summary.by_dpr.size();

  return summary;
}

std::string AnchorScreenSummaryToJson(const AnchorScreenSummary& summary) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  out << "{\"total_anchors\":" << summary.total_anchors
      << ",\"unique_resolutions\":" << summary.unique_resolutions
      << ",\"unique_dprs\":" << summary.unique_dprs
      << ",\"by_resolution\":";
  AppendBucketArray(out, summary.by_resolution);
  out << ",\"by_dpr\":";
  AppendBucketArray(out, summary.by_dpr);
  out << '}';

  return out.str();
}

}  // namespace prismd
