// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardware Anchor Recommendation & Filtering Utilities

#include "anchor_recommender.h"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace prismd {

namespace {

char ToLowerAscii(char ch) {
  return static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
}

bool EqualsIgnoreCase(std::string_view lhs, std::string_view rhs) {
  if (lhs.size() != rhs.size()) {
    return false;
  }
  return std::equal(lhs.begin(), lhs.end(), rhs.begin(), [](char a, char b) {
    return ToLowerAscii(a) == ToLowerAscii(b);
  });
}

bool ContainsIgnoreCase(std::string_view haystack, std::string_view needle) {
  if (needle.empty()) {
    return true;
  }
  if (needle.size() > haystack.size()) {
    return false;
  }
  auto it = std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
                        [](char a, char b) { return ToLowerAscii(a) == ToLowerAscii(b); });
  return it != haystack.end();
}

}  // namespace

std::vector<AnchorSummary> RecommendAnchors(const std::vector<AnchorSummary>& anchors,
                                            const std::string& os_family,
                                            const std::string& gpu_keyword,
                                            std::size_t limit) {
  std::vector<AnchorSummary> matches;
  matches.reserve(anchors.size());

  for (const auto& anchor : anchors) {
    if (!os_family.empty() && !EqualsIgnoreCase(anchor.os_family, os_family)) {
      continue;
    }
    if (!gpu_keyword.empty() && !ContainsIgnoreCase(anchor.gpu_renderer, gpu_keyword)) {
      continue;
    }
    matches.push_back(anchor);
  }

  std::stable_sort(matches.begin(), matches.end(),
                   [](const AnchorSummary& lhs, const AnchorSummary& rhs) {
                     return lhs.anchor_id < rhs.anchor_id;
                   });

  if (limit > 0 && matches.size() > limit) {
    matches.resize(limit);
  }

  return matches;
}

}  // namespace prismd
