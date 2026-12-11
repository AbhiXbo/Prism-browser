// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Coverage Matrix Aggregator

#include "anchor_matrix.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace prismd {

namespace {

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (char c : input) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

std::string ClassifyGpuVendor(std::string_view gpu_renderer) {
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
        if (uc < 0x20U) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(uc));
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

AnchorCoverageMatrix BuildAnchorCoverageMatrix(
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProfileRecord>& profiles) {
  AnchorCoverageMatrix matrix{};
  matrix.total_anchors = anchors.size();

  std::map<std::string, AnchorMatrixRow> rows_by_os;
  std::unordered_map<std::string, std::string> anchor_to_os;
  anchor_to_os.reserve(anchors.size());

  for (const auto& anchor : anchors) {
    auto& row = rows_by_os[anchor.os_family];
    if (row.os_family.empty() && !anchor.os_family.empty()) {
      row.os_family = anchor.os_family;
    }
    ++row.available_anchors;
    ++row.by_gpu_vendor[ClassifyGpuVendor(anchor.gpu_renderer)];
    if (!anchor.anchor_id.empty()) {
      anchor_to_os.emplace(anchor.anchor_id, anchor.os_family);
    }
  }

  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++matrix.total_active_profiles;
    if (!profile.anchor_id.empty()) {
      const auto it = anchor_to_os.find(profile.anchor_id);
      if (it != anchor_to_os.end()) {
        ++matrix.bound_active_profiles;
        ++rows_by_os[it->second].bound_profiles;
        continue;
      }
    }
    ++matrix.unbound_active_profiles;
  }

  matrix.rows.reserve(rows_by_os.size());
  for (auto& [os_family, row] : rows_by_os) {
    row.os_family = os_family;
    matrix.rows.push_back(std::move(row));
  }

  return matrix;
}

std::string AnchorCoverageMatrixToJson(const AnchorCoverageMatrix& matrix) {
  std::ostringstream out;
  out << "{\"total_anchors\":" << matrix.total_anchors
      << ",\"total_active_profiles\":" << matrix.total_active_profiles
      << ",\"bound_active_profiles\":" << matrix.bound_active_profiles
      << ",\"unbound_active_profiles\":" << matrix.unbound_active_profiles
      << ",\"rows\":[";

  for (std::size_t i = 0; i < matrix.rows.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& row = matrix.rows[i];
    out << "{\"os_family\":\"" << JsonEscape(row.os_family)
        << "\",\"available_anchors\":" << row.available_anchors
        << ",\"bound_profiles\":" << row.bound_profiles
        << ",\"by_gpu_vendor\":{";

    bool first_vendor = true;
    for (const auto& [vendor, count] : row.by_gpu_vendor) {
      if (!first_vendor) {
        out << ',';
      }
      first_vendor = false;
      out << "\"" << JsonEscape(vendor) << "\":" << count;
    }

    out << "}}";
  }

  out << "]}";
  return out.str();
}

}  // namespace prismd
