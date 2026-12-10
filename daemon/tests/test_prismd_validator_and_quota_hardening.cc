// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening unit tests for ProfileValidator and Fleet QuotaGuard.

#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "profile_validator.h"
#include "quota_guard.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

bool ApproxEqual(double actual, double expected, double eps = 1e-6) {
  return std::isfinite(actual) && std::fabs(actual - expected) <= eps;
}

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

void TestValidatorValidProfilesAndCaseInsensitiveFlavors() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      {"anchor-linux-001", "linux", "Mesa Intel UHD 620", "UTC"},
      {"anchor-mac-002", "macos", "Apple M3", "America/New_York"},
      {"anchor-linux-001", "linux", "Mesa Intel UHD 620", "UTC"},
  };

  const std::vector<std::string> valid_flavors = {
      "chromium", "CHROMIUM", "ChRoMiUm", "gecko", "GECKO", "GeCkO",
  };

  for (std::size_t i = 0; i < valid_flavors.size(); ++i) {
    prismd::ProfileRecord profile;
    profile.id = "prof-valid-" + std::to_string(i);
    profile.name = "Valid Profile " + std::to_string(i);
    profile.anchor_id =
        (i % 2 == 0) ? "anchor-linux-001" : "anchor-mac-002";
    profile.engine_flavor = valid_flavors[i];

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(report.valid);
    REQUIRE(report.profile_id == profile.id);
    REQUIRE(report.errors.empty());
    REQUIRE(report.warnings.empty());
  }

  // Exact maximum field lengths are accepted.
  {
    const std::string max_anchor(prismd::kMaxAnchorIdLength, 'a');
    const std::vector<prismd::AnchorSummary> max_catalog = {
        {max_anchor, "linux", "Mesa", "UTC"},
    };
    prismd::ProfileRecord profile;
    profile.id = std::string(prismd::kMaxProfileIdLength, 'i');
    profile.name = std::string(prismd::kMaxProfileNameLength, 'n');
    profile.anchor_id = max_anchor;
    profile.engine_flavor = "chromium";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, max_catalog);
    REQUIRE(report.valid);
    REQUIRE(report.errors.empty());
    REQUIRE(report.warnings.empty());
  }

  // Empty catalog disables unknown-anchor warnings while keeping validation.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-empty-catalog";
    profile.name = "Custom Anchor Profile";
    profile.anchor_id = "anchor-custom-999";
    profile.engine_flavor = "chromium";

    const std::vector<prismd::AnchorSummary> empty_anchors;
    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, empty_anchors);
    REQUIRE(report.valid);
    REQUIRE(report.profile_id == "prof-empty-catalog");
    REQUIRE(report.errors.empty());
    REQUIRE(report.warnings.empty());
  }

  // Unknown anchor against non-empty catalog yields a warning but remains valid.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-unknown-anchor";
    profile.name = "Unknown Anchor Profile";
    profile.anchor_id = "anchor-missing-404";
    profile.engine_flavor = "gecko";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(report.valid);
    REQUIRE(report.errors.empty());
    REQUIRE(report.warnings.size() == 1);
    REQUIRE(report.warnings[0] == "Anchor ID not found in built-in catalog");
  }

  // Anchor ID lookup is case-sensitive.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-case-anchor";
    profile.name = "Case Mismatch Anchor";
    profile.anchor_id = "ANCHOR-LINUX-001";
    profile.engine_flavor = "chromium";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(report.valid);
    REQUIRE(report.errors.empty());
    REQUIRE(report.warnings.size() == 1);
  }
}

void TestValidatorInvalidEmptyAndMalformedInputs() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-001", "linux", "Mesa Intel UHD 620", "UTC"},
  };

  // Completely empty default-constructed ProfileRecord.
  {
    const prismd::ProfileRecord empty_profile;
    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(empty_profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.profile_id.empty());
    REQUIRE(report.errors.size() == 3);
    REQUIRE(report.errors[0] == "Profile name must not be empty");
    REQUIRE(report.errors[1] == "Engine flavor must be 'chromium' or 'gecko'");
    REQUIRE(report.errors[2] == "Anchor ID must not be empty");
    REQUIRE(report.warnings.empty());
  }

  // Empty name only.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-no-name";
    profile.name = "";
    profile.anchor_id = "anchor-001";
    profile.engine_flavor = "chromium";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.errors.size() == 1);
    REQUIRE(report.errors[0] == "Profile name must not be empty");
    REQUIRE(report.warnings.empty());
  }

  // Empty anchor_id only.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-no-anchor";
    profile.name = "Missing Anchor";
    profile.anchor_id = "";
    profile.engine_flavor = "gecko";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.errors.size() == 1);
    REQUIRE(report.errors[0] == "Anchor ID must not be empty");
    REQUIRE(report.warnings.empty());
  }

  // Malformed and unsupported engine flavors.
  std::string embedded_nul = "chromium";
  embedded_nul.push_back('\0');
  embedded_nul.append("extra");

  const std::vector<std::string> bad_flavors = {
      "",
      "webkit",
      "firefox",
      "blink",
      "chromium ",
      " chromium",
      "gecko\n",
      "gecko2",
      embedded_nul,
      "\xFF\xFE\x80",
      std::string(512, 'c'),
  };

  for (std::size_t i = 0; i < bad_flavors.size(); ++i) {
    prismd::ProfileRecord profile;
    profile.id = "prof-bad-flavor-" + std::to_string(i);
    profile.name = "Malformed Flavor";
    profile.anchor_id = "anchor-001";
    profile.engine_flavor = bad_flavors[i];

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.profile_id == profile.id);
    REQUIRE(report.errors.size() == 1);
    REQUIRE(report.errors[0] == "Engine flavor must be 'chromium' or 'gecko'");
    REQUIRE(report.warnings.empty());
  }

  // Oversized fields exceed kMax*Length limits.
  {
    prismd::ProfileRecord profile;
    profile.id = std::string(prismd::kMaxProfileIdLength + 1, 'i');
    profile.name = std::string(prismd::kMaxProfileNameLength + 1, 'n');
    profile.anchor_id = std::string(prismd::kMaxAnchorIdLength + 1, 'a');
    profile.engine_flavor = "chromium";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.errors.size() == 3);
    REQUIRE(report.errors[0] == "Profile ID exceeds maximum length");
    REQUIRE(report.errors[1] == "Profile name exceeds maximum length");
    REQUIRE(report.errors[2] == "Anchor ID exceeds maximum length");
    // Malformed anchor_id skips unknown-anchor warning.
    REQUIRE(report.warnings.empty());
  }

  // Embedded NUL bytes rejected across id, name, and anchor_id.
  {
    prismd::ProfileRecord profile;
    profile.id = std::string("prof") + '\0' + "id";
    profile.name = std::string("name") + '\0' + "x";
    profile.anchor_id = std::string("anchor") + '\0' + "1";
    profile.engine_flavor = "gecko";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.errors.size() == 3);
    REQUIRE(report.errors[0] == "Profile ID must not contain NUL bytes");
    REQUIRE(report.errors[1] == "Profile name must not contain NUL bytes");
    REQUIRE(report.errors[2] == "Anchor ID must not contain NUL bytes");
    REQUIRE(report.warnings.empty());
  }

  // Control characters (< 0x20 and 0x7f) rejected across id, name, and anchor_id.
  {
    prismd::ProfileRecord profile;
    profile.id = "prof-\n1";
    profile.name = "Bad\tName";
    profile.anchor_id = "anchor-\x7f";
    profile.engine_flavor = "chromium";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.errors.size() == 3);
    REQUIRE(report.errors[0] == "Profile ID must not contain control characters");
    REQUIRE(report.errors[1] == "Profile name must not contain control characters");
    REQUIRE(report.errors[2] == "Anchor ID must not contain control characters");
    REQUIRE(report.warnings.empty());
  }

  // Combined error + warning (bad flavor + syntactically valid unknown anchor).
  {
    prismd::ProfileRecord profile;
    profile.id = "../../etc/passwd";
    profile.name = "Adversarial \"quoted\" \\ name";
    profile.anchor_id = "anchor-unregistered-01";
    profile.engine_flavor = "presto";

    const prismd::ProfileValidationReport report =
        prismd::ValidateProfileRecord(profile, anchors);
    REQUIRE(!report.valid);
    REQUIRE(report.profile_id == "../../etc/passwd");
    REQUIRE(report.errors.size() == 1);
    REQUIRE(report.errors[0] == "Engine flavor must be 'chromium' or 'gecko'");
    REQUIRE(report.warnings.size() == 1);
    REQUIRE(report.warnings[0] == "Anchor ID not found in built-in catalog");
  }
}

void TestValidatorDeterminism() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anchor-001", "linux", "Mesa Intel UHD 620", "UTC"},
      {"anchor-002", "windows", "NVIDIA RTX 4070", "America/Chicago"},
  };

  prismd::ProfileRecord mixed_profile;
  mixed_profile.id = "prof-det-01";
  mixed_profile.name = "";
  mixed_profile.anchor_id = "anchor-unlisted";
  mixed_profile.engine_flavor = "invalid-engine";

  const prismd::ProfileValidationReport baseline =
      prismd::ValidateProfileRecord(mixed_profile, anchors);
  REQUIRE(!baseline.valid);
  REQUIRE(baseline.errors.size() == 2);
  REQUIRE(baseline.warnings.size() == 1);

  for (int i = 0; i < 50; ++i) {
    const prismd::ProfileValidationReport current =
        prismd::ValidateProfileRecord(mixed_profile, anchors);
    REQUIRE(current.valid == baseline.valid);
    REQUIRE(current.profile_id == baseline.profile_id);
    REQUIRE(current.errors == baseline.errors);
    REQUIRE(current.warnings == baseline.warnings);
  }
}

void TestQuotaMathHelpersAndOverflowSafety() {
  constexpr std::size_t kMax = std::numeric_limits<std::size_t>::max();

  // ComputeQuotaUtilizationPct: zero, exact, fractional, over-limit, and kMax.
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(0, 0), 0.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(0, 100), 0.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(0, kMax), 0.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(1, 0), 100.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(kMax, 0), 100.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(5, 5), 100.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(kMax, kMax), 100.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(1, 4), 25.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(3, 8), 37.5));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(1, 3), 100.0 / 3.0));
  REQUIRE(ApproxEqual(prismd::ComputeQuotaUtilizationPct(5, 2), 250.0));

  // ComputeQuotaHeadroom: saturating subtraction with no underflow.
  REQUIRE(prismd::ComputeQuotaHeadroom(0, 0) == 0);
  REQUIRE(prismd::ComputeQuotaHeadroom(5, 0) == 0);
  REQUIRE(prismd::ComputeQuotaHeadroom(5, 5) == 0);
  REQUIRE(prismd::ComputeQuotaHeadroom(6, 5) == 0);
  REQUIRE(prismd::ComputeQuotaHeadroom(3, 10) == 7);
  REQUIRE(prismd::ComputeQuotaHeadroom(0, kMax) == kMax);
  REQUIRE(prismd::ComputeQuotaHeadroom(kMax, kMax) == 0);
  REQUIRE(prismd::ComputeQuotaHeadroom(kMax, 10) == 0);
  REQUIRE(prismd::ComputeQuotaHeadroom(kMax - 5, kMax) == 5);

  // HasQuotaHeadroom: overflow-safe addition checks.
  REQUIRE(prismd::HasQuotaHeadroom(0, 0, 0));
  REQUIRE(!prismd::HasQuotaHeadroom(0, 1, 0));
  REQUIRE(!prismd::HasQuotaHeadroom(1, 0, 0));
  REQUIRE(prismd::HasQuotaHeadroom(3, 7, 10));
  REQUIRE(!prismd::HasQuotaHeadroom(3, 8, 10));
  REQUIRE(!prismd::HasQuotaHeadroom(11, 0, 10));
  REQUIRE(prismd::HasQuotaHeadroom(kMax, 0, kMax));
  REQUIRE(!prismd::HasQuotaHeadroom(kMax, 1, kMax));
  REQUIRE(!prismd::HasQuotaHeadroom(10, kMax, 20));
  REQUIRE(prismd::HasQuotaHeadroom(kMax - 4, 4, kMax));
  REQUIRE(!prismd::HasQuotaHeadroom(kMax - 4, 5, kMax));
}

void TestQuotaGuardHeadroomAndUtilizationMath() {
  TempDirGuard tmp(MakeTempDir("prismd_quota_hardening_math"));
  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);

  // Empty fleet default headroom and utilization.
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots);
    REQUIRE(status.within_quota);
    REQUIRE(status.profile_count == 0);
    REQUIRE(status.max_profiles == 250);
    REQUIRE(status.snapshot_count == 0);
    REQUIRE(status.max_snapshots == 2500);
    REQUIRE(prismd::ComputeQuotaHeadroom(status.profile_count,
                                         status.max_profiles) == 250);
    REQUIRE(prismd::ComputeQuotaHeadroom(status.snapshot_count,
                                         status.max_snapshots) == 2500);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 0.0));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 0.0));
  }

  // Create 3 profiles and 5 snapshots (2 + 2 + 1).
  const prismd::ProfileRecord p1 =
      profiles.CreateProfile("Fleet-1", "anchor-001", "chromium");
  const prismd::ProfileRecord p2 =
      profiles.CreateProfile("Fleet-2", "anchor-001", "gecko");
  const prismd::ProfileRecord p3 =
      profiles.CreateProfile("Fleet-3", "anchor-002", "chromium");
  REQUIRE(!p1.id.empty() && !p2.id.empty() && !p3.id.empty());

  REQUIRE(snapshots.CreateSnapshot(p1, "s1").has_value());
  REQUIRE(snapshots.CreateSnapshot(p1, "s2").has_value());
  REQUIRE(snapshots.CreateSnapshot(p2, "s3").has_value());
  REQUIRE(snapshots.CreateSnapshot(p2, "s4").has_value());
  REQUIRE(snapshots.CreateSnapshot(p3, "s5").has_value());

  // Fractional utilization and headroom: 3/9 profiles (33.333333%), 5/8 snapshots (62.5%).
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots, 9, 8);
    REQUIRE(status.within_quota);
    REQUIRE(status.profile_count == 3);
    REQUIRE(status.max_profiles == 9);
    REQUIRE(prismd::ComputeQuotaHeadroom(status.profile_count,
                                         status.max_profiles) == 6);
    REQUIRE(status.snapshot_count == 5);
    REQUIRE(status.max_snapshots == 8);
    REQUIRE(prismd::ComputeQuotaHeadroom(status.snapshot_count,
                                         status.max_snapshots) == 3);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 300.0 / 9.0));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 62.5));
  }

  // Exact at-limit boundary: zero headroom, 100.0% utilization, still within_quota.
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots, 3, 5);
    REQUIRE(status.within_quota);
    REQUIRE(prismd::ComputeQuotaHeadroom(status.profile_count,
                                         status.max_profiles) == 0);
    REQUIRE(prismd::ComputeQuotaHeadroom(status.snapshot_count,
                                         status.max_snapshots) == 0);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 100.0));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 100.0));
  }

  // Over profile limit only: 3/2 (150%), 5/10 (50%).
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots, 2, 10);
    REQUIRE(!status.within_quota);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 150.0));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 50.0));
  }

  // Over snapshot limit only: 3/10 (30%), 5/4 (125%).
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots, 10, 4);
    REQUIRE(!status.within_quota);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 30.0));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 125.0));
  }

  // Over both limits: 3/1 (300%), 5/2 (250%).
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots, 1, 2);
    REQUIRE(!status.within_quota);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 300.0));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 250.0));
  }

  // Large limits stay finite and accurate.
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots, 1000000, 10000000);
    REQUIRE(status.within_quota);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 0.0003, 1e-9));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 0.00005, 1e-9));
  }

  // Deleting p2 removes 1 profile and its 2 counted snapshots, restoring headroom.
  REQUIRE(profiles.DeleteProfile(p2.id));
  {
    const prismd::QuotaStatus status =
        prismd::CheckFleetQuota(profiles, snapshots, 2, 3);
    REQUIRE(status.within_quota);
    REQUIRE(status.profile_count == 2);
    REQUIRE(status.snapshot_count == 3);
    REQUIRE(ApproxEqual(status.profile_utilization_pct, 100.0));
    REQUIRE(ApproxEqual(status.snapshot_utilization_pct, 100.0));
  }
}

void TestQuotaGuardZeroLimitSafety() {
  TempDirGuard tmp(MakeTempDir("prismd_quota_hardening_zero"));
  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);

  // Empty fleet with zero limits: no NaN/Inf, within_quota == true, 0.0%.
  {
    const prismd::QuotaStatus both_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
    REQUIRE(both_zero.within_quota);
    REQUIRE(both_zero.profile_count == 0);
    REQUIRE(both_zero.snapshot_count == 0);
    REQUIRE(ApproxEqual(both_zero.profile_utilization_pct, 0.0));
    REQUIRE(ApproxEqual(both_zero.snapshot_utilization_pct, 0.0));

    const prismd::QuotaStatus prof_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 0, 10);
    REQUIRE(prof_zero.within_quota);
    REQUIRE(ApproxEqual(prof_zero.profile_utilization_pct, 0.0));
    REQUIRE(ApproxEqual(prof_zero.snapshot_utilization_pct, 0.0));

    const prismd::QuotaStatus snap_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 10, 0);
    REQUIRE(snap_zero.within_quota);
    REQUIRE(ApproxEqual(snap_zero.profile_utilization_pct, 0.0));
    REQUIRE(ApproxEqual(snap_zero.snapshot_utilization_pct, 0.0));
  }

  // Non-empty profiles (2) with zero snapshots (0).
  const prismd::ProfileRecord p1 =
      profiles.CreateProfile("Zero-1", "anchor-001", "chromium");
  const prismd::ProfileRecord p2 =
      profiles.CreateProfile("Zero-2", "anchor-001", "gecko");
  REQUIRE(!p1.id.empty() && !p2.id.empty());

  {
    const prismd::QuotaStatus both_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
    REQUIRE(!both_zero.within_quota);
    REQUIRE(ApproxEqual(both_zero.profile_utilization_pct, 100.0));
    REQUIRE(ApproxEqual(both_zero.snapshot_utilization_pct, 0.0));

    const prismd::QuotaStatus prof_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 0, 5);
    REQUIRE(!prof_zero.within_quota);
    REQUIRE(ApproxEqual(prof_zero.profile_utilization_pct, 100.0));
    REQUIRE(ApproxEqual(prof_zero.snapshot_utilization_pct, 0.0));

    // Zero snapshot limit with 0 snapshots is still within quota.
    const prismd::QuotaStatus snap_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 5, 0);
    REQUIRE(snap_zero.within_quota);
    REQUIRE(ApproxEqual(snap_zero.profile_utilization_pct, 40.0));
    REQUIRE(ApproxEqual(snap_zero.snapshot_utilization_pct, 0.0));
  }

  // Non-empty profiles (2) and non-empty snapshots (3).
  REQUIRE(snapshots.CreateSnapshot(p1, "z1").has_value());
  REQUIRE(snapshots.CreateSnapshot(p1, "z2").has_value());
  REQUIRE(snapshots.CreateSnapshot(p2, "z3").has_value());

  {
    const prismd::QuotaStatus both_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
    REQUIRE(!both_zero.within_quota);
    REQUIRE(ApproxEqual(both_zero.profile_utilization_pct, 100.0));
    REQUIRE(ApproxEqual(both_zero.snapshot_utilization_pct, 100.0));

    const prismd::QuotaStatus prof_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 0, 10);
    REQUIRE(!prof_zero.within_quota);
    REQUIRE(ApproxEqual(prof_zero.profile_utilization_pct, 100.0));
    REQUIRE(ApproxEqual(prof_zero.snapshot_utilization_pct, 30.0));

    const prismd::QuotaStatus snap_zero =
        prismd::CheckFleetQuota(profiles, snapshots, 10, 0);
    REQUIRE(!snap_zero.within_quota);
    REQUIRE(ApproxEqual(snap_zero.profile_utilization_pct, 20.0));
    REQUIRE(ApproxEqual(snap_zero.snapshot_utilization_pct, 100.0));
  }
}

void TestQuotaGuardDeterminism() {
  TempDirGuard tmp(MakeTempDir("prismd_quota_hardening_det"));
  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);

  const prismd::ProfileRecord p1 =
      profiles.CreateProfile("Det-1", "anchor-001", "chromium");
  const prismd::ProfileRecord p2 =
      profiles.CreateProfile("Det-2", "anchor-002", "gecko");
  REQUIRE(snapshots.CreateSnapshot(p1, "d1").has_value());
  REQUIRE(snapshots.CreateSnapshot(p2, "d2").has_value());
  REQUIRE(snapshots.CreateSnapshot(p2, "d3").has_value());

  const prismd::QuotaStatus baseline =
      prismd::CheckFleetQuota(profiles, snapshots, 7, 11);

  for (int i = 0; i < 50; ++i) {
    const prismd::QuotaStatus current =
        prismd::CheckFleetQuota(profiles, snapshots, 7, 11);
    REQUIRE(current.within_quota == baseline.within_quota);
    REQUIRE(current.profile_count == baseline.profile_count);
    REQUIRE(current.max_profiles == baseline.max_profiles);
    REQUIRE(current.snapshot_count == baseline.snapshot_count);
    REQUIRE(current.max_snapshots == baseline.max_snapshots);
    REQUIRE(current.profile_utilization_pct == baseline.profile_utilization_pct);
    REQUIRE(current.snapshot_utilization_pct ==
            baseline.snapshot_utilization_pct);
  }

  // Freshly reloaded stores from disk must yield the exact same QuotaStatus.
  prismd::ProfileStore reloaded_profiles(tmp.path);
  prismd::SnapshotStore reloaded_snapshots(tmp.path);
  const prismd::QuotaStatus reloaded =
      prismd::CheckFleetQuota(reloaded_profiles, reloaded_snapshots, 7, 11);
  REQUIRE(reloaded.within_quota == baseline.within_quota);
  REQUIRE(reloaded.profile_count == baseline.profile_count);
  REQUIRE(reloaded.max_profiles == baseline.max_profiles);
  REQUIRE(reloaded.snapshot_count == baseline.snapshot_count);
  REQUIRE(reloaded.max_snapshots == baseline.max_snapshots);
  REQUIRE(reloaded.profile_utilization_pct == baseline.profile_utilization_pct);
  REQUIRE(reloaded.snapshot_utilization_pct ==
          baseline.snapshot_utilization_pct);
}

}  // namespace

int main() {
  TestValidatorValidProfilesAndCaseInsensitiveFlavors();
  TestValidatorInvalidEmptyAndMalformedInputs();
  TestValidatorDeterminism();
  TestQuotaMathHelpersAndOverflowSafety();
  TestQuotaGuardHeadroomAndUtilizationMath();
  TestQuotaGuardZeroLimitSafety();
  TestQuotaGuardDeterminism();
  std::cout << R"({"suite":"prismd_validator_and_quota_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
