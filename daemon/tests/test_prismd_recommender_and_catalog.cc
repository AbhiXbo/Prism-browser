// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for prismd anchor recommender and profile tag/group catalog.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "anchor_recommender.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "tag_catalog.h"

namespace {

bool Check(bool cond, const char* msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << '\n';
    return false;
  }
  return true;
}

struct ScopedTempDir {
  std::filesystem::path path;

  ScopedTempDir() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_recommender_catalog_test_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

}  // namespace

int main() {
  // 1. RecommendAnchors
  const std::vector<prismd::AnchorSummary> anchors = {
      {"win-rtx-4070", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"win-gtx-1660", "windows", "NVIDIA GeForce GTX 1660", "America/Chicago"},
      {"mac-m4-pro", "macos", "Apple M4 Pro", "America/Los_Angeles"},
  };

  const auto recommended = prismd::RecommendAnchors(anchors, "windows", "rtx", 2);
  if (!Check(recommended.size() == 1, "RecommendAnchors should return 1 matching anchor")) {
    return 1;
  }
  if (!Check(recommended[0].anchor_id == "win-rtx-4070",
             "RecommendAnchors should match win-rtx-4070")) {
    return 1;
  }

  // 2. BuildTagCatalog
  ScopedTempDir temp_dir;
  {
    prismd::ProfileStore profiles(temp_dir.path);
    prismd::ProfileMetaStore meta(temp_dir.path);

    const auto profile = profiles.CreateProfile("qa-profile", "win-rtx-4070", "chromium");
    meta.SetMeta(profile.id, "CoreQA", "smoke,nightly", "automated regression profile");

    const prismd::TagCatalog catalog = prismd::BuildTagCatalog(profiles, meta);
    if (!Check(catalog.total_profiles_with_meta == 1,
               "total_profiles_with_meta should equal 1")) {
      return 1;
    }
    if (!Check(catalog.group_counts.contains("CoreQA") &&
                   catalog.group_counts.at("CoreQA") == 1,
               "group_counts[\"CoreQA\"] should equal 1")) {
      return 1;
    }
    if (!Check(catalog.tag_counts.contains("smoke") &&
                   catalog.tag_counts.at("smoke") == 1,
               "tag_counts[\"smoke\"] should equal 1")) {
      return 1;
    }
    if (!Check(catalog.tag_counts.contains("nightly") &&
                   catalog.tag_counts.at("nightly") == 1,
               "tag_counts[\"nightly\"] should equal 1")) {
      return 1;
    }
  }

  // 3. Explicit cleanup verification before reporting PASS.
  std::error_code ec;
  std::filesystem::remove_all(temp_dir.path, ec);
  if (!Check(!ec && !std::filesystem::exists(temp_dir.path),
             "temp directory should be removed cleanly")) {
    return 1;
  }

  std::cout << R"({"suite":"prismd_recommender_and_catalog","status":"PASS"})" << '\n';
  return 0;
}
