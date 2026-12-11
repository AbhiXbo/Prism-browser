// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardware Anchor and Engine Compatibility Checker

#include "anchor_compat.h"

#include <algorithm>
#include <cctype>
#include <string_view>

#include "anchor_lookup.h"

namespace prismd {

namespace {

bool EqualsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  return std::equal(a.begin(), a.end(), b.begin(), [](char lhs, char rhs) {
    return std::tolower(static_cast<unsigned char>(lhs)) ==
           std::tolower(static_cast<unsigned char>(rhs));
  });
}

bool IsValidEngineFlavor(std::string_view engine_flavor) {
  return EqualsIgnoreCase(engine_flavor, "chromium") ||
         EqualsIgnoreCase(engine_flavor, "gecko");
}

}  // namespace

AnchorCompatResult CheckAnchorCompatibility(const std::vector<AnchorSummary>& anchors,
                                            const std::string& anchor_id,
                                            const std::string& engine_flavor) {
  AnchorCompatResult result;
  result.anchor_id = anchor_id;
  result.engine_flavor = engine_flavor;

  const auto found = FindAnchorById(anchors, anchor_id);
  if (found.has_value()) {
    result.anchor_found = true;
    result.os_family = found->os_family;
  }

  const bool valid_engine = IsValidEngineFlavor(engine_flavor);

  if (result.anchor_found && valid_engine) {
    result.compatible = true;
    result.notes = "Compatible.";
  } else if (!result.anchor_found && !valid_engine) {
    result.compatible = false;
    result.notes =
        "Anchor not found in catalog and unsupported engine flavor (expected 'chromium' or 'gecko').";
  } else if (!result.anchor_found) {
    result.compatible = false;
    result.notes = "Anchor not found in catalog.";
  } else {
    result.compatible = false;
    result.notes = "Unsupported engine flavor (expected 'chromium' or 'gecko').";
  }

  return result;
}

}  // namespace prismd
