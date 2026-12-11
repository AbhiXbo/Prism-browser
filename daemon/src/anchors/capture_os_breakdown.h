// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Built-in Capture OS Family Breakdown

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct CaptureOsBucket {
  std::string os_family;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct CaptureOsBreakdown {
  std::size_t total_builtin_captures = 0;
  std::size_t unique_os_families = 0;
  std::vector<CaptureOsBucket> by_os;
};

CaptureOsBreakdown BuildCaptureOsBreakdown(
    const std::vector<AnchorSummary>& builtin_anchors);

std::string CaptureOsBreakdownToJson(const CaptureOsBreakdown& breakdown);

}  // namespace prismd
