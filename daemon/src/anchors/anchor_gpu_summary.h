// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor GPU Vendor and Backend Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prism::daemon {

using ::prismd::AnchorSummary;

struct AnchorGpuBucket {
  std::string name;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct AnchorGpuSummary {
  std::size_t total_anchors = 0;
  std::size_t unique_gpu_vendors = 0;
  std::size_t unique_backends = 0;
  std::vector<AnchorGpuBucket> by_vendor;
  std::vector<AnchorGpuBucket> by_backend;
};

AnchorGpuSummary BuildAnchorGpuSummary(
    const std::vector<AnchorSummary>& anchors);

std::string AnchorGpuSummaryToJson(const AnchorGpuSummary& summary);

}  // namespace prism::daemon
