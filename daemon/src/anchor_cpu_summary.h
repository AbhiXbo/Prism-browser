// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor CPU Core Count and Memory Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct AnchorCpuBucket {
  std::string label;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct AnchorCpuSummary {
  std::size_t total_anchors = 0;
  std::size_t unique_core_counts = 0;
  std::size_t unique_memory_gb = 0;
  std::vector<AnchorCpuBucket> by_cores;
  std::vector<AnchorCpuBucket> by_memory_gb;
};

AnchorCpuSummary BuildAnchorCpuSummary(
    const std::vector<AnchorSummary>& anchors);

std::string AnchorCpuSummaryToJson(const AnchorCpuSummary& summary);

}  // namespace prismd
