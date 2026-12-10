// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardware Anchor Catalog Lookup & Filtering Utilities

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

std::optional<AnchorSummary> FindAnchorById(const std::vector<AnchorSummary>& catalog,
                                            const std::string& anchor_id);

std::vector<AnchorSummary> FilterAnchorsByOs(const std::vector<AnchorSummary>& catalog,
                                             const std::string& os_family);

}  // namespace prismd
