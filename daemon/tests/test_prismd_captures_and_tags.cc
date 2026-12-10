// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for SummarizeCaptures, FilterProfilesByTag, and FilterProfilesByGroup.

#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "capture_summary.h"
#include "device_capture.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "tag_query.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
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

  TempDirGuard(const TempDirGuard&) = delete;
  TempDirGuard& operator=(const TempDirGuard&) = delete;
};

std::filesystem::path MakeTempDir(const std::string& prefix) {
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      (prefix + "_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
       std::to_string(static_cast<long long>(now)));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

void TestSummarizeCaptures(const std::filesystem::path& data_dir) {
  prismd::DeviceCaptureStore store(data_dir);

  const std::string win_gpu =
      "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0)";
  const std::string win_ua =
      "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/134.0.0.0 Safari/537.36";
  const std::string win_json =
      std::string(R"({"capture_id":"cap-win-01","os_family":"windows","gpu_renderer":")") +
      win_gpu + R"(","user_agent":")" + win_ua +
      R"(","timezone":"America/New_York","locale":"en-US"})";

  const prismd::CaptureImportResult win_res = store.ImportCapture(
      "cap-win-01", "windows", win_gpu, win_ua, "America/New_York", "en-US", win_json);
  REQUIRE(win_res.ok);

  const std::string linux_gpu = "Mesa Intel(R) Xe Graphics (ADL GT2)";
  const std::string linux_ua =
      "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/134.0.0.0 Safari/537.36";
  const std::string linux_json =
      std::string(R"({"capture_id":"cap-lin-01","os_family":"linux","gpu_renderer":")") +
      linux_gpu + R"(","user_agent":")" + linux_ua +
      R"(","timezone":"Europe/Berlin","locale":"de-DE"})";

  const prismd::CaptureImportResult linux_res = store.ImportCapture(
      "cap-lin-01", "linux", linux_gpu, linux_ua, "Europe/Berlin", "de-DE", linux_json);
  REQUIRE(linux_res.ok);

  prismd::CaptureSummary summary = prismd::SummarizeCaptures(store);
  REQUIRE(summary.total_captures == 2);
  REQUIRE(summary.by_os_family["windows"] == 1);
  REQUIRE(summary.by_os_family["linux"] == 1);
  REQUIRE(summary.unique_gpu_renderers == 2);
}

void TestFilterProfilesByTagAndGroup(const std::filesystem::path& data_dir) {
  prismd::ProfileStore profiles(data_dir);
  prismd::ProfileMetaStore meta(data_dir);

  const prismd::ProfileRecord created =
      profiles.CreateProfile("Ops QA Profile", "anchor-ops-01", "chromium");
  REQUIRE(!created.id.empty());

  meta.SetMeta(created.id, "OpsTeam", "work,qa", "Captures and tags unit test");

  const std::vector<prismd::ProfileRecord> by_tag =
      prismd::FilterProfilesByTag(profiles, meta, "WORK");
  REQUIRE(by_tag.size() == 1);
  REQUIRE(by_tag[0].id == created.id);

  const std::vector<prismd::ProfileRecord> by_group =
      prismd::FilterProfilesByGroup(profiles, meta, "opsteam");
  REQUIRE(by_group.size() == 1);
  REQUIRE(by_group[0].id == created.id);

  REQUIRE(prismd::FilterProfilesByTag(profiles, meta, "nonexistent").empty());
  REQUIRE(prismd::FilterProfilesByGroup(profiles, meta, "othergroup").empty());
}

}  // namespace

int main() {
  std::filesystem::path temp_path;
  {
    TempDirGuard tmp(MakeTempDir("prismd_captures_tags_test"));
    temp_path = tmp.path;
    TestSummarizeCaptures(tmp.path);
    TestFilterProfilesByTagAndGroup(tmp.path);
  }
  REQUIRE(!std::filesystem::exists(temp_path));
  std::cout << R"({"suite":"prismd_captures_and_tags","status":"PASS"})"
            << '\n';
  return 0;
}
