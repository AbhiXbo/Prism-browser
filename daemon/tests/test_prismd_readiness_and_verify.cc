// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit tests for prismd backup digest verification and readiness report builder.

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "audit_ledger.h"
#include "backup_verifier.h"
#include "crypto_vault.h"
#include "device_capture.h"
#include "profile_store.h"
#include "readiness_report.h"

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
           ("prismd_readiness_verify_test_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

}  // namespace

int main() {
  // 1. VerifyProfileBundleDigest
  const std::string payload =
      R"({"schema":"prism.profile.bundle.v1","profile_id":"prof-001","engine":"chromium"})";
  const std::string expected_sha256 = prismd::Sha256Hex(payload);
  if (!Check(expected_sha256.size() == 64,
             "Sha256Hex(payload) should be 64 hex characters")) {
    return 1;
  }

  const prismd::BackupVerifyResult valid_res =
      prismd::VerifyProfileBundleDigest(payload, expected_sha256);
  if (!Check(valid_res.valid && valid_res.byte_length == payload.size(),
             "VerifyProfileBundleDigest should succeed for matching SHA-256")) {
    return 1;
  }

  std::string wrong_sha256 = expected_sha256;
  wrong_sha256[0] = (wrong_sha256[0] == '0') ? '1' : '0';
  const prismd::BackupVerifyResult wrong_res =
      prismd::VerifyProfileBundleDigest(payload, wrong_sha256);
  if (!Check(!wrong_res.valid,
             "VerifyProfileBundleDigest should reject wrong 64-hex digest")) {
    return 1;
  }

  const prismd::BackupVerifyResult short_res =
      prismd::VerifyProfileBundleDigest(payload, "abc");
  if (!Check(!short_res.valid,
             "VerifyProfileBundleDigest should reject short digest")) {
    return 1;
  }

  // 2. BuildReadinessReport
  ScopedTempDir temp_dir;
  {
    prismd::ProfileStore profiles(temp_dir.path);
    prismd::AuditLedger ledger(temp_dir.path);
    prismd::DeviceCaptureStore captures(temp_dir.path);
    const std::vector<prismd::AnchorSummary> anchors = {
        {"win-rtx-4070", "windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
    };

    const prismd::ReadinessReport report =
        prismd::BuildReadinessReport(profiles, ledger, captures, anchors);
    if (!Check(report.ready, "BuildReadinessReport should report ready == true")) {
      return 1;
    }
    if (!Check(report.audit_chain_valid,
               "BuildReadinessReport should report audit_chain_valid == true")) {
      return 1;
    }
    if (!Check(report.anchor_count == 1,
               "BuildReadinessReport should report anchor_count == 1")) {
      return 1;
    }
    if (!Check(report.issues.empty(),
               "BuildReadinessReport should report issues.empty()")) {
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

  std::cout << R"({"suite":"prismd_readiness_and_verify","status":"PASS"})" << '\n';
  return 0;
}
