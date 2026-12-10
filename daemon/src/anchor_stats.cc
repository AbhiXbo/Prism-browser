// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Catalog Statistics Aggregator

#include "anchor_stats.h"

#include <string>
#include <unordered_set>
#include <vector>

namespace prismd {

AnchorStats SummarizeAnchors(const std::vector<AnchorSummary>& anchors) {
  AnchorStats stats{};
  stats.total_anchors = anchors.size();

  std::unordered_set<std::string> timezones;
  timezones.reserve(anchors.size());

  for (const auto& anchor : anchors) {
    ++stats.by_os_family[anchor.os_family];
    if (!anchor.timezone.empty()) {
      timezones.insert(anchor.timezone);
    }
  }

  stats.unique_timezones = timezones.size();
  return stats;
}

}  // namespace prismd
