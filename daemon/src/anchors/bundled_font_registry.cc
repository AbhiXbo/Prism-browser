// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Bundled Cross-OS Font Registry & Status Inspector

#include "bundled_font_registry.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <locale>
#include <sstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace prismd {

namespace {

struct CanonicalFontPackSpec {
  std::string_view os_family;
  std::string_view pack_name;
  std::size_t expected_core_fonts;
};

constexpr std::array<CanonicalFontPackSpec, 4> kCanonicalFontPacks = {{
    {"windows", "windows11-core-fonts", 81},
    {"macos", "macos15-sequoia-core-fonts", 114},
    {"linux", "ubuntu-linux-core-fonts", 54},
    {"android", "android15-core-fonts", 47},
}};

constexpr std::size_t SaturatingAdd(std::size_t lhs,
                                    std::size_t rhs) noexcept {
  constexpr std::size_t kMax = std::numeric_limits<std::size_t>::max();
  return (lhs > kMax - rhs) ? kMax : (lhs + rhs);
}

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (const char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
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
      default:
        if (c < 0x20U || c == 0x7fU) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(c));
          out += buf;
        } else {
          out.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  return out;
}

bool IsExistingDirectory(const std::filesystem::path& path) {
  if (path.empty()) {
    return false;
  }
  std::error_code ec;
  const std::filesystem::file_status st = std::filesystem::status(path, ec);
  return !ec && std::filesystem::is_directory(st);
}

}  // namespace

BundledFontRegistryStatus BuildBundledFontRegistryStatus(
    const std::string& font_root_dir) {
  BundledFontRegistryStatus status{};
  status.cross_os_isolation_enforced = true;

  std::filesystem::path root_path;
  if (!font_root_dir.empty() && font_root_dir.find('\0') == std::string::npos) {
    root_path = std::filesystem::path(font_root_dir);
    status.font_root_present = IsExistingDirectory(root_path);
  }

  status.registered_packs.reserve(kCanonicalFontPacks.size());
  for (const CanonicalFontPackSpec& spec : kCanonicalFontPacks) {
    OsFontPackEntry entry{};
    entry.os_family = std::string(spec.os_family);
    entry.pack_name = std::string(spec.pack_name);
    entry.expected_core_fonts = spec.expected_core_fonts;
    if (status.font_root_present && !spec.os_family.empty()) {
      entry.present_on_disk = IsExistingDirectory(root_path / spec.os_family);
    } else {
      entry.present_on_disk = false;
    }
    entry.status = entry.present_on_disk ? "ready" : "fallback_host_filtered";

    if (entry.present_on_disk) {
      status.packs_present_on_disk =
          SaturatingAdd(status.packs_present_on_disk, 1U);
    }
    status.total_expected_fonts =
        SaturatingAdd(status.total_expected_fonts, entry.expected_core_fonts);
    status.registered_packs.push_back(std::move(entry));
  }

  status.os_families_supported = status.registered_packs.size();
  status.packs_present_on_disk =
      std::min(status.packs_present_on_disk, status.os_families_supported);
  return status;
}

std::string BundledFontRegistryStatusToJson(
    const BundledFontRegistryStatus& status) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"font_root_present\":"
      << (status.font_root_present ? "true" : "false")
      << ",\"os_families_supported\":" << status.os_families_supported
      << ",\"packs_present_on_disk\":" << status.packs_present_on_disk
      << ",\"total_expected_fonts\":" << status.total_expected_fonts
      << ",\"cross_os_isolation_enforced\":"
      << (status.cross_os_isolation_enforced ? "true" : "false")
      << ",\"registered_packs\":[";
  for (std::size_t i = 0; i < status.registered_packs.size(); ++i) {
    if (i > 0) {
      out << ",";
    }
    const OsFontPackEntry& pack = status.registered_packs[i];
    out << "{\"os_family\":\"" << JsonEscape(pack.os_family)
        << "\",\"pack_name\":\"" << JsonEscape(pack.pack_name)
        << "\",\"expected_core_fonts\":" << pack.expected_core_fonts
        << ",\"present_on_disk\":" << (pack.present_on_disk ? "true" : "false")
        << ",\"status\":\"" << JsonEscape(pack.status) << "\"}";
  }
  out << "]}";
  return out.str();
}

}  // namespace prismd
