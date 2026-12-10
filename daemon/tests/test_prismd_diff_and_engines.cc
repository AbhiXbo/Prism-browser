// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for CompareProfiles and SummarizeEngines.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "engine_summary.h"
#include "profile_diff.h"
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
      ("prismd_diff_engines_test_" + std::to_string(now));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

bool ContainsField(const std::vector<std::string>& fields,
                   const std::string& target) {
  return std::find(fields.begin(), fields.end(), target) != fields.end();
}

void TestCompareProfiles() {
  prismd::ProfileRecord a;
  a.id = "prof-001";
  a.name = "Primary Chromium";
  a.anchor_id = "anchor-001";
  a.engine_flavor = "chromium";
  a.created_at = "2026-12-06T00:00:00Z";

  const prismd::ProfileRecord b = a;
  const prismd::ProfileDiff same = prismd::CompareProfiles(a, b);
  REQUIRE(same.profile_a_id == a.id);
  REQUIRE(same.profile_b_id == b.id);
  REQUIRE(same.identical);
  REQUIRE(same.changed_fields.empty());

  prismd::ProfileRecord c = a;
  c.id = "prof-002";
  c.name = "Secondary Gecko";
  c.engine_flavor = "gecko";

  const prismd::ProfileDiff diff = prismd::CompareProfiles(a, c);
  REQUIRE(diff.profile_a_id == a.id);
  REQUIRE(diff.profile_b_id == c.id);
  REQUIRE(!diff.identical);
  REQUIRE(diff.changed_fields.size() == 2);
  REQUIRE(ContainsField(diff.changed_fields, "name"));
  REQUIRE(ContainsField(diff.changed_fields, "engine_flavor"));
}

void TestSummarizeEngines() {
  TempDirGuard tmp(MakeTempDir());

  prismd::ProfileStore store(tmp.path);
  const prismd::EngineSummary fresh = prismd::SummarizeEngines(store);
  REQUIRE(fresh.total_registered == 0);
  REQUIRE(fresh.valid_count == 0);
  REQUIRE(fresh.invalid_count == 0);
  REQUIRE(fresh.by_engine.empty());

  const std::filesystem::path engine_bin = tmp.path / "chromium-test-bin";
  {
    std::ofstream out(engine_bin, std::ios::binary | std::ios::trunc);
    REQUIRE(out.is_open());
    out << "prism-chromium-binary-v1";
    out.flush();
    REQUIRE(out.good());
  }

  REQUIRE(store.RegisterEngine("chromium", "134.0.0", engine_bin.string()));

  const prismd::EngineSummary registered = prismd::SummarizeEngines(store);
  REQUIRE(registered.total_registered == 1);
  REQUIRE(registered.valid_count == 1);
  REQUIRE(registered.invalid_count == 0);
  REQUIRE(registered.by_engine.at("chromium") == 1);

  {
    std::ofstream out(engine_bin, std::ios::binary | std::ios::trunc);
    REQUIRE(out.is_open());
    out << "prism-chromium-binary-modified";
    out.flush();
    REQUIRE(out.good());
  }

  const prismd::EngineSummary modified = prismd::SummarizeEngines(store);
  REQUIRE(modified.total_registered == 1);
  REQUIRE(modified.valid_count == 0);
  REQUIRE(modified.invalid_count == 1);
  REQUIRE(modified.by_engine.at("chromium") == 1);
}

}  // namespace

int main() {
  TestCompareProfiles();
  TestSummarizeEngines();
  std::cout << R"({"suite":"prismd_diff_and_engines","status":"PASS"})"
            << "\n";
  return 0;
}
