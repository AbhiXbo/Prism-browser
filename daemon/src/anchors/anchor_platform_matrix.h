// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor OS Family x GPU Backend Matrix Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct AnchorPlatformCell {
  std::string os_family;
  std::string backend;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct AnchorPlatformMatrix {
  std::size_t total_anchors = 0;
  std::size_t unique_pairs = 0;
  std::vector<AnchorPlatformCell> cells;
};

AnchorPlatformMatrix BuildAnchorPlatformMatrix(
    const std::vector<AnchorSummary>& anchors);

std::string AnchorPlatformMatrixToJson(const AnchorPlatformMatrix& matrix);

}  // namespace prismd
