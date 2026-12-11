// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardware Anchor Catalog Lookup & Filtering Utilities

#include "anchor_lookup.h"

#include <algorithm>
#include <cctype>
#include <string_view>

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

}  // namespace

std::optional<AnchorSummary> FindAnchorById(const std::vector<AnchorSummary>& catalog,
                                            const std::string& anchor_id) {
  for (const auto& anchor : catalog) {
    if (anchor.anchor_id == anchor_id) {
      return anchor;
    }
  }
  return std::nullopt;
}

std::vector<AnchorSummary> FilterAnchorsByOs(const std::vector<AnchorSummary>& catalog,
                                             const std::string& os_family) {
  if (os_family.empty()) {
    return catalog;
  }

  std::vector<AnchorSummary> filtered;
  filtered.reserve(catalog.size());
  for (const auto& anchor : catalog) {
    if (EqualsIgnoreCase(anchor.os_family, os_family)) {
      filtered.push_back(anchor);
    }
  }
  return filtered;
}

}  // namespace prismd
