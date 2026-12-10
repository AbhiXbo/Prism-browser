// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardware Anchor and Engine Compatibility Checker

#pragma once

#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct AnchorCompatResult {
  bool compatible = false;
  bool anchor_found = false;
  std::string anchor_id;
  std::string engine_flavor;
  std::string os_family;
  std::string notes;
};

AnchorCompatResult CheckAnchorCompatibility(const std::vector<AnchorSummary>& anchors,
                                            const std::string& anchor_id,
                                            const std::string& engine_flavor);

}  // namespace prismd
