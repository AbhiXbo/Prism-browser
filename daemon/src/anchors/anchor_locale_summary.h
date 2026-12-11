// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Locale and Timezone Summary Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct AnchorLocaleBucket {
  std::string name;
  std::size_t count = 0;
  double percentage = 0.0;
};

struct AnchorLocaleSummary {
  std::size_t total_anchors = 0;
  std::size_t unique_locales = 0;
  std::size_t unique_timezones = 0;
  std::vector<AnchorLocaleBucket> by_locale;
  std::vector<AnchorLocaleBucket> by_timezone;
};

AnchorLocaleSummary BuildAnchorLocaleSummary(
    const std::vector<AnchorSummary>& anchors);

std::string AnchorLocaleSummaryToJson(const AnchorLocaleSummary& summary);

}  // namespace prismd
