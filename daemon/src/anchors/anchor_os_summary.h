// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor OS Family Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct AnchorOsBucket {
  std::string os_family;
  std::size_t anchor_count = 0;
  double share_pct = 0.0;
  std::size_t distinct_gpu_renderers = 0;
  std::string sample_anchor_id;
};

struct AnchorOsSummary {
  std::size_t total_anchors = 0;
  std::vector<AnchorOsBucket> os_families;
};

AnchorOsSummary BuildAnchorOsSummary(const std::vector<AnchorSummary>& anchors);

std::string AnchorOsSummaryToJson(const AnchorOsSummary& summary);

}  // namespace prismd
