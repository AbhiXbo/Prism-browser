// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Catalog Statistics Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct AnchorStats {
  std::size_t total_anchors = 0;
  std::map<std::string, std::size_t> by_os_family;
  std::size_t unique_timezones = 0;
};

AnchorStats SummarizeAnchors(const std::vector<AnchorSummary>& anchors);

}  // namespace prismd
