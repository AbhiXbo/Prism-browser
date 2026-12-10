// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for BuildExportManifest and CheckAnchorCompatibility.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "anchor_compat.h"
#include "device_capture.h"
#include "export_manifest.h"
#include "profile_snapshot.h"
#include "profile_store.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

struct TempDirGuard {
  std::filesystem::path path;

  explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {}
  ~TempDirGuard() {
    std::error_code ec;
    if (!path.empty()) {
      std::filesystem::remove_all(path, ec);
    }
  }
};

std::filesystem::path MakeTempDir() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      ("prismd_manifest_compat_test_" + std::to_string(now));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

void TestBuildExportManifest() {
  TempDirGuard tmp(MakeTempDir());

  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);
  prismd::DeviceCaptureStore captures(tmp.path);

  const prismd::ProfileRecord profile =
      profiles.CreateProfile("Export Test Profile", "windows-11-rtx4070", "chromium");
  REQUIRE(!profile.id.empty());

  const std::optional<prismd::SnapshotRecord> snap =
      snapshots.CreateSnapshot(profile, "baseline");
  REQUIRE(snap.has_value());

  const prismd::ExportManifest first =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(first.schema_version == "prism-export-v1");
  REQUIRE(first.profile_count == 1);
  REQUIRE(first.snapshot_count == 1);
  REQUIRE(first.capture_count == 0);
  REQUIRE(first.manifest_sha256.size() == 64);

  const prismd::ExportManifest second =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(second.schema_version == "prism-export-v1");
  REQUIRE(second.profile_count == 1);
  REQUIRE(second.snapshot_count == 1);
  REQUIRE(second.manifest_sha256 == first.manifest_sha256);
}

void TestCheckAnchorCompatibility() {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = "windows-11-rtx4070";
  anchor.os_family = "windows";
  anchor.gpu_renderer = "NVIDIA GeForce RTX 4070";
  anchor.timezone = "America/New_York";

  const std::vector<prismd::AnchorSummary> anchors = {anchor};

  const prismd::AnchorCompatResult ok =
      prismd::CheckAnchorCompatibility(anchors, "windows-11-rtx4070", "chromium");
  REQUIRE(ok.compatible == true);
  REQUIRE(ok.anchor_found == true);
  REQUIRE(ok.os_family == "windows");

  const prismd::AnchorCompatResult bad_engine =
      prismd::CheckAnchorCompatibility(anchors, "windows-11-rtx4070", "unknown");
  REQUIRE(bad_engine.compatible == false);
  REQUIRE(bad_engine.anchor_found == true);

  const prismd::AnchorCompatResult bad_anchor =
      prismd::CheckAnchorCompatibility(anchors, "nonexistent-anchor", "chromium");
  REQUIRE(bad_anchor.compatible == false);
  REQUIRE(bad_anchor.anchor_found == false);
}

}  // namespace

int main() {
  TestBuildExportManifest();
  TestCheckAnchorCompatibility();
  std::cout << R"({"suite":"prismd_manifest_and_compat","status":"PASS"})"
            << "\n";
  return 0;
}
