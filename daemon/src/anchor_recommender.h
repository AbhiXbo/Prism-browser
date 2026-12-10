// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardware Anchor Recommendation & Filtering Utilities

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

std::vector<AnchorSummary> RecommendAnchors(const std::vector<AnchorSummary>& anchors,
                                            const std::string& os_family,
                                            const std::string& gpu_keyword,
                                            std::size_t limit = 5);

}  // namespace prismd
