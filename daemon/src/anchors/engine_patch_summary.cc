// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Engine Patch Series Summary Aggregator

#include "engine_patch_summary.h"

#include <cctype>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool ContainsControlBytes(std::string_view value) {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  if (base >= kMaxJsonReserveBytes) {
    return kMaxJsonReserveBytes;
  }
  const std::size_t remaining = kMaxJsonReserveBytes - base;
  if (per_item == 0U || count == 0U) {
    return base;
  }
  if (count > remaining / per_item) {
    return kMaxJsonReserveBytes;
  }
  return base + count * per_item;
}

std::string_view TrimAsciiWhitespace(std::string_view line) {
  std::size_t start = 0;
  while (start < line.size() &&
         std::isspace(static_cast<unsigned char>(line[start])) != 0) {
    ++start;
  }

  std::size_t end = line.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(line[end - 1])) != 0) {
    --end;
  }

  return line.substr(start, end - start);
}

bool CountPatchSeriesFile(const std::filesystem::path& series_path,
                          std::size_t& out_count) {
  out_count = 0;

  std::error_code ec;
  if (!std::filesystem::is_regular_file(series_path, ec) || ec) {
    return false;
  }

  std::ifstream input(series_path, std::ios::binary);
  if (!input.is_open()) {
    return false;
  }

  constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
  std::size_t count = 0;
  std::string line;
  while (std::getline(input, line)) {
    const std::string_view trimmed = TrimAsciiWhitespace(line);
    if (!trimmed.empty() && trimmed.front() != '#' &&
        !ContainsControlBytes(trimmed)) {
      if (count < kMaxSize) {
        ++count;
      }
    }
  }

  out_count = count;
  return true;
}

}  // namespace

EnginePatchSummary BuildEnginePatchSummary(const std::string& engine_dir) {
  EnginePatchSummary summary{};
  if (engine_dir.empty() || ContainsControlBytes(engine_dir)) {
    return summary;
  }

  const std::filesystem::path base_dir(engine_dir);
  std::error_code ec;
  if (!std::filesystem::is_directory(base_dir, ec) || ec) {
    return summary;
  }

  const std::filesystem::path chromium_series =
      base_dir / "chromium_patches" / "series.txt";
  const std::filesystem::path gecko_series =
      base_dir / "gecko_patches" / "series";

  summary.chromium_series_present =
      CountPatchSeriesFile(chromium_series, summary.chromium_patches);
  summary.gecko_series_present =
      CountPatchSeriesFile(gecko_series, summary.gecko_patches);

  constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
  if (summary.gecko_patches > kMaxSize - summary.chromium_patches) {
    summary.total_patches = kMaxSize;
  } else {
    summary.total_patches = summary.chromium_patches + summary.gecko_patches;
  }

  return summary;
}

std::string EnginePatchSummaryToJson(const EnginePatchSummary& summary) {
  std::string out;
  out.reserve(ComputeSafeReserve(192U, 0U, 0U));

  out.append("{\"chromium_patches\":");
  out.append(std::to_string(summary.chromium_patches));
  out.append(",\"gecko_patches\":");
  out.append(std::to_string(summary.gecko_patches));
  out.append(",\"total_patches\":");
  out.append(std::to_string(summary.total_patches));
  out.append(",\"chromium_series_present\":");
  out.append(summary.chromium_series_present ? "true" : "false");
  out.append(",\"gecko_series_present\":");
  out.append(summary.gecko_series_present ? "true" : "false");
  out.push_back('}');
  return out;
}

}  // namespace prismd
