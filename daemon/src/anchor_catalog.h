// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Built-in Hardware Anchor Catalog Loader

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace prismd {

struct AnchorSummary {
  std::string anchor_id;
  std::string os_family;
  std::string gpu_renderer;
  std::string timezone;
};

std::vector<AnchorSummary> LoadBuiltinAnchors(const std::filesystem::path& samples_dir);

}  // namespace prismd
