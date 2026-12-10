// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for FilterAuditByEvent and BuildBatchStatus.

#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "audit_query.h"
#include "batch_status.h"
#include "process_launcher.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "proxy_relay.h"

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

void TestFilterAuditByEvent(const std::filesystem::path& data_dir) {
  prismd::AuditLedger ledger(data_dir);

  const prismd::AuditEntry e1 = ledger.Append("profile.create", "created profile p-1");
  const prismd::AuditEntry e2 = ledger.Append("engine.register", "registered chromium");
  REQUIRE(e1.seq == 1);
  REQUIRE(e2.seq == 2);
  REQUIRE(ledger.VerifyChain());

  const std::vector<prismd::AuditEntry> lower_matches =
      prismd::FilterAuditByEvent(ledger, "profile");
  REQUIRE(lower_matches.size() == 1);
  REQUIRE(lower_matches[0].event == "profile.create");

  const std::vector<prismd::AuditEntry> upper_matches =
      prismd::FilterAuditByEvent(ledger, "PROFILE");
  REQUIRE(upper_matches.size() == 1);
  REQUIRE(upper_matches[0].event == "profile.create");

  const std::vector<prismd::AuditEntry> no_matches =
      prismd::FilterAuditByEvent(ledger, "nonexistent");
  REQUIRE(no_matches.empty());
}

void TestBuildBatchStatus(const std::filesystem::path& data_dir) {
  prismd::ProfileStore profiles(data_dir);
  prismd::ProcessLauncher launcher(data_dir);
  prismd::ProxyRelayManager relays;
  prismd::ProfileMetaStore meta(data_dir);

  const prismd::ProfileRecord created =
      profiles.CreateProfile("Alpha Profile", "anchor-alpha-01", "chromium");
  REQUIRE(!created.id.empty());

  meta.SetMeta(created.id, "AlphaTeam", "alpha,batch", "Batch status unit test");

  const std::vector<prismd::ProfileStatusRow> rows =
      prismd::BuildBatchStatus(profiles, launcher, relays, meta);
  REQUIRE(rows.size() == 1);
  REQUIRE(rows[0].profile_id == created.id);
  REQUIRE(rows[0].name == "Alpha Profile");
  REQUIRE(rows[0].anchor_id == "anchor-alpha-01");
  REQUIRE(rows[0].engine_flavor == "chromium");
  REQUIRE(rows[0].group_name == "AlphaTeam");
  REQUIRE(rows[0].running == false);
  REQUIRE(rows[0].relay_active == false);
}

}  // namespace

int main() {
  std::filesystem::path temp_path;
  {
    TempDirGuard tmp(MakeTempDir("prismd_audit_batch_test"));
    temp_path = tmp.path;
    TestFilterAuditByEvent(tmp.path);
    TestBuildBatchStatus(tmp.path);
  }
  REQUIRE(!std::filesystem::exists(temp_path));
  std::cout << R"({"suite":"prismd_audit_and_batch","status":"PASS"})" << '\n';
  return 0;
}
