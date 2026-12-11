// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Bundled Cross-OS Font Registry & Status Inspector

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace prismd {

struct OsFontPackEntry {
  std::string os_family;
  std::string pack_name;
  std::size_t expected_core_fonts = 0;
  bool present_on_disk = false;
  std::string status;
};

struct BundledFontRegistryStatus {
  bool font_root_present = false;
  std::size_t os_families_supported = 0;
  std::size_t packs_present_on_disk = 0;
  std::size_t total_expected_fonts = 0;
  bool cross_os_isolation_enforced = true;
  std::vector<OsFontPackEntry> registered_packs;
};

BundledFontRegistryStatus BuildBundledFontRegistryStatus(
    const std::string& font_root_dir);

std::string BundledFontRegistryStatusToJson(
    const BundledFontRegistryStatus& status);

}  // namespace prismd
