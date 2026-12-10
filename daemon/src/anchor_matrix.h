// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Anchor Coverage Matrix Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_store.h"

namespace prismd {

struct AnchorMatrixRow {
  std::string os_family;
  std::size_t available_anchors = 0;
  std::size_t bound_profiles = 0;
  std::map<std::string, std::size_t> by_gpu_vendor;
};

struct AnchorCoverageMatrix {
  std::size_t total_anchors = 0;
  std::size_t total_active_profiles = 0;
  std::size_t bound_active_profiles = 0;
  std::size_t unbound_active_profiles = 0;
  std::vector<AnchorMatrixRow> rows;
};

AnchorCoverageMatrix BuildAnchorCoverageMatrix(
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProfileRecord>& profiles);

std::string AnchorCoverageMatrixToJson(const AnchorCoverageMatrix& matrix);

}  // namespace prismd
