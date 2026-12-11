// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Screen Resolution and DPR Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct AnchorScreenBucket {
  std::string label;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct AnchorScreenSummary {
  std::size_t total_anchors = 0;
  std::size_t unique_resolutions = 0;
  std::size_t unique_dprs = 0;
  std::vector<AnchorScreenBucket> by_resolution;
  std::vector<AnchorScreenBucket> by_dpr;
};

AnchorScreenSummary BuildAnchorScreenSummary(
    const std::vector<AnchorSummary>& anchors);

std::string AnchorScreenSummaryToJson(const AnchorScreenSummary& summary);

}  // namespace prismd
