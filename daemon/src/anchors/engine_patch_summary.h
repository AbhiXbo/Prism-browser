// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Engine Patch Series Summary Aggregator

#pragma once

#include <cstddef>
#include <string>

namespace prismd {

struct EnginePatchSummary {
  std::size_t chromium_patches = 0;
  std::size_t gecko_patches = 0;
  std::size_t total_patches = 0;
  bool chromium_series_present = false;
  bool gecko_series_present = false;
};

EnginePatchSummary BuildEnginePatchSummary(const std::string& engine_dir);

std::string EnginePatchSummaryToJson(const EnginePatchSummary& summary);

}  // namespace prismd
