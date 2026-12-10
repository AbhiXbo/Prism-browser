// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (AnchorCatalog, LoopbackRateLimiter)

#include "anchor_catalog.h"
#include "rate_limiter.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

void VerifyCoherentAnchors(const std::vector<prismd::AnchorSummary>& anchors) {
  std::set<std::string> seen_ids;
  for (std::size_t i = 0; i < anchors.size(); ++i) {
    const auto& anchor = anchors[i];
    PRISM_REQUIRE(!anchor.anchor_id.empty());
    PRISM_REQUIRE(!anchor.os_family.empty());
    PRISM_REQUIRE(!anchor.gpu_renderer.empty());
    PRISM_REQUIRE(!anchor.timezone.empty());
    PRISM_REQUIRE(seen_ids.insert(anchor.anchor_id).second);
    if (i > 0) {
      PRISM_REQUIRE(anchors[i - 1].anchor_id < anchor.anchor_id);
    }
  }
}

void TestLoadBuiltinAnchorsFallback() {
  const std::filesystem::path nonexistent =
      "/nonexistent/prismd/capture/samples/does_not_exist_2026";
  const auto anchors = prismd::LoadBuiltinAnchors(nonexistent);

  PRISM_REQUIRE(anchors.size() == 4);
  VerifyCoherentAnchors(anchors);

  std::set<std::string> os_families;
  for (const auto& anchor : anchors) {
    os_families.insert(anchor.os_family);
  }
  PRISM_REQUIRE(os_families.count("android") == 1);
  PRISM_REQUIRE(os_families.count("linux") == 1);
  PRISM_REQUIRE(os_families.count("macos") == 1);
  PRISM_REQUIRE(os_families.count("windows") == 1);
}

void TestLoadBuiltinAnchorsSamples() {
  const std::filesystem::path samples_dir = "../../tools/capture/samples";
  const auto anchors = prismd::LoadBuiltinAnchors(samples_dir);

  PRISM_REQUIRE(anchors.size() >= 40);
  VerifyCoherentAnchors(anchors);

  std::set<std::string> os_families;
  for (const auto& anchor : anchors) {
    os_families.insert(anchor.os_family);
  }
  PRISM_REQUIRE(os_families.size() >= 4);
}

void TestLoopbackRateLimiter() {
  prismd::LoopbackRateLimiter limiter(3, 1000);
  PRISM_REQUIRE(limiter.max_per_window() == 3);
  PRISM_REQUIRE(limiter.window_ms() == 1000);

  const std::string key = "127.0.0.1:/v1/profiles";
  const std::string other_key = "127.0.0.1:/v1/health";

  // Allow 3 calls at now_ms = 1000.
  PRISM_REQUIRE(limiter.Allow(key, 1000));
  PRISM_REQUIRE(limiter.Allow(key, 1000));
  PRISM_REQUIRE(limiter.Allow(key, 1000));

  // Deny 4th call within the 1000ms window at now_ms = 1500.
  PRISM_REQUIRE(!limiter.Allow(key, 1500));

  // Separate bucket remains unaffected.
  PRISM_REQUIRE(limiter.Allow(other_key, 1500));

  // Re-allow once the 1000ms window has elapsed at now_ms = 2100.
  PRISM_REQUIRE(limiter.Allow(key, 2100));
  PRISM_REQUIRE(limiter.Allow(key, 2100));
  PRISM_REQUIRE(limiter.Allow(key, 2100));
  PRISM_REQUIRE(!limiter.Allow(key, 2100));

  // Reset clears accumulated bucket state.
  limiter.Reset();
  PRISM_REQUIRE(limiter.Allow(key, 2100));
}

}  // namespace

int main() {
  TestLoadBuiltinAnchorsFallback();
  TestLoadBuiltinAnchorsSamples();
  TestLoopbackRateLimiter();

  std::cout << "{\"suite\":\"prismd_anchors_and_ratelimit\",\"status\":\"PASS\"}\n";
  return 0;
}
