// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor OS Family Summary Aggregator

#include "anchor_os_summary.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace prismd {

namespace {

bool IsControlByte(unsigned char uch) noexcept {
  return uch < 0x20U || uch == 0x7FU;
}

bool HasControlBytes(std::string_view value) noexcept {
  for (const char ch : value) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

double SanitizePercentage(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double clamped = std::clamp(value, 0.0, 100.0);
  return (clamped == 0.0) ? 0.0 : clamped;
}

std::string JsonEscape(std::string_view s) {
  static constexpr char kHex[] = "0123456789abcdef";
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
          out.push_back(kHex[(uc >> 4U) & 0x0FU]);
          out.push_back(kHex[uc & 0x0FU]);
        } else {
          out.push_back(c);
        }
        break;
    }
  }
  return out;
}

struct OsAccumulator {
  std::size_t anchor_count = 0;
  std::unordered_set<std::string> gpu_renderers;
  std::string sample_anchor_id;
};

}  // namespace

AnchorOsSummary BuildAnchorOsSummary(const std::vector<AnchorSummary>& anchors) {
  AnchorOsSummary summary{};
  if (anchors.empty()) {
    return summary;
  }

  std::map<std::string, OsAccumulator> grouped;
  std::size_t valid_anchors = 0;
  for (const auto& anchor : anchors) {
    if (HasControlBytes(anchor.os_family)) {
      continue;
    }
    ++valid_anchors;
    OsAccumulator& acc = grouped[anchor.os_family];
    ++acc.anchor_count;
    if (!anchor.gpu_renderer.empty() && !HasControlBytes(anchor.gpu_renderer)) {
      acc.gpu_renderers.insert(anchor.gpu_renderer);
    }
    if (!anchor.anchor_id.empty() && !HasControlBytes(anchor.anchor_id)) {
      if (acc.sample_anchor_id.empty() ||
          anchor.anchor_id < acc.sample_anchor_id) {
        acc.sample_anchor_id = anchor.anchor_id;
      }
    }
  }

  summary.total_anchors = valid_anchors;
  if (summary.total_anchors == 0) {
    return summary;
  }

  summary.os_families.reserve(grouped.size());
  for (const auto& [os_family, acc] : grouped) {
    AnchorOsBucket bucket{};
    bucket.os_family = os_family;
    bucket.anchor_count = acc.anchor_count;
    bucket.share_pct = SanitizePercentage(
        100.0 * static_cast<double>(acc.anchor_count) /
        static_cast<double>(summary.total_anchors));
    bucket.distinct_gpu_renderers = acc.gpu_renderers.size();
    bucket.sample_anchor_id = acc.sample_anchor_id;
    summary.os_families.push_back(std::move(bucket));
  }

  return summary;
}

std::string AnchorOsSummaryToJson(const AnchorOsSummary& summary) {
  std::ostringstream out;
  out.imbue(std::locale::classic());

  out << "{\"total_anchors\":" << summary.total_anchors
      << ",\"os_families\":[";

  for (std::size_t i = 0; i < summary.os_families.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& bucket = summary.os_families[i];
    const double safe_share = SanitizePercentage(bucket.share_pct);
    out << "{\"os_family\":\"" << JsonEscape(bucket.os_family)
        << "\",\"anchor_count\":" << bucket.anchor_count
        << ",\"share_pct\":" << std::fixed << std::setprecision(2) << safe_share
        << ",\"distinct_gpu_renderers\":" << bucket.distinct_gpu_renderers
        << ",\"sample_anchor_id\":\"" << JsonEscape(bucket.sample_anchor_id)
        << "\"}";
  }

  out << "]}";
  return out.str();
}

}  // namespace prismd
