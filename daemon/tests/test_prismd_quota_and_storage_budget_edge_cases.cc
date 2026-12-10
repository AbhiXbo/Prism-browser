// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Quota Guard and Storage Budget Edge Cases

#include <unistd.h>

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "profile_snapshot.h"
#include "profile_store.h"
#include "quota_guard.h"
#include "storage_budget.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

bool ApproxEqual(double actual, double expected, double eps = 1e-6) {
  return std::isfinite(actual) && std::fabs(actual - expected) <= eps;
}

class TempDirGuard {
 public:
  explicit TempDirGuard(const std::string& prefix) {
    static std::uint64_t counter = 0;
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = std::filesystem::temp_directory_path() /
            (prefix + "_" +
             std::to_string(static_cast<long long>(::getpid())) + "_" +
             std::to_string(static_cast<long long>(now)) + "_" +
             std::to_string(++counter));
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
    Require(std::filesystem::create_directories(path_, ec) && !ec,
            "failed to create temporary test directory");
  }

  ~TempDirGuard() {
    std::error_code ec;
    if (!path_.empty()) {
      std::filesystem::remove_all(path_, ec);
    }
  }

  TempDirGuard(const TempDirGuard&) = delete;
  TempDirGuard& operator=(const TempDirGuard&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

void WriteBytes(const std::filesystem::path& file_path, std::size_t num_bytes) {
  std::error_code ec;
  std::filesystem::create_directories(file_path.parent_path(), ec);
  Require(!ec, "failed to create parent directories for test file");

  std::ofstream out(file_path, std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open test file for writing");
  if (num_bytes > 0) {
    const std::string payload(num_bytes, 'a');
    out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
  }
  out.flush();
  Require(out.good(), "failed to write test file bytes");
}

bool IsValidUnsignedIntToken(std::string_view token) {
  if (token.empty()) {
    return false;
  }
  if (token.size() > 1 && token.front() == '0') {
    return false;
  }
  for (unsigned char ch : token) {
    if (!std::isdigit(ch)) {
      return false;
    }
  }
  return true;
}

bool IsValidFixed2NumberToken(std::string_view token) {
  if (token.size() < 4) {
    return false;
  }
  std::size_t pos = 0;
  if (token[pos] == '-') {
    ++pos;
  }
  const std::size_t dot = token.find('.', pos);
  if (dot == std::string_view::npos || dot == pos) {
    return false;
  }
  const std::string_view int_part = token.substr(pos, dot - pos);
  const std::string_view frac_part = token.substr(dot + 1);
  if (frac_part.size() != 2) {
    return false;
  }
  if (!IsValidUnsignedIntToken(int_part)) {
    return false;
  }
  return std::isdigit(static_cast<unsigned char>(frac_part[0])) != 0 &&
         std::isdigit(static_cast<unsigned char>(frac_part[1])) != 0;
}

// Strict structural validator for canonical StorageBudgetToJson objects.
void ValidateStorageBudgetJson(const std::string& json) {
  Require(json.size() >= 2 && json.front() == '{' && json.back() == '}',
          "JSON output must be a single object framed by braces");
  for (unsigned char ch : json) {
    Require(ch >= 0x20 && ch != 0x7f,
            "JSON output must not contain unescaped control characters");
  }
  Require(json.find("nan") == std::string::npos &&
              json.find("NaN") == std::string::npos &&
              json.find("inf") == std::string::npos &&
              json.find("Inf") == std::string::npos,
          "JSON output must never contain non-finite floating tokens");

  const std::vector<std::string_view> expected_keys = {
      "budget_bytes",   "total_bytes",     "profiles_bytes",
      "snapshots_bytes","audit_bytes",     "other_bytes",
      "file_count",     "profile_count",   "snapshot_count",
      "utilization_pct","over_budget",
  };

  std::size_t pos = 1;
  const std::size_t end = json.size() - 1;
  for (std::size_t i = 0; i < expected_keys.size(); ++i) {
    Require(pos < end && json[pos] == '"',
            "expected opening quote for JSON key");
    const std::size_t key_end = json.find('"', pos + 1);
    Require(key_end != std::string::npos && key_end < end,
            "expected closing quote for JSON key");
    const std::string_view key(json.data() + pos + 1, key_end - (pos + 1));
    Require(key == expected_keys[i],
            "JSON key order and schema must match StorageBudgetReport");
    pos = key_end + 1;
    Require(pos < end && json[pos] == ':', "expected colon after JSON key");
    ++pos;

    std::size_t val_end = json.find(',', pos);
    if (i + 1 == expected_keys.size()) {
      Require(val_end == std::string::npos,
              "unexpected trailing comma after final JSON field");
      val_end = end;
    } else {
      Require(val_end != std::string::npos && val_end < end,
              "expected comma separator between JSON fields");
    }

    const std::string_view val(json.data() + pos, val_end - pos);
    if (key == "over_budget") {
      Require(val == "true" || val == "false",
              "over_budget must serialize as a JSON boolean");
    } else if (key == "utilization_pct") {
      Require(IsValidFixed2NumberToken(val),
              "utilization_pct must serialize as a finite fixed-2 JSON number");
    } else {
      Require(IsValidUnsignedIntToken(val),
              "byte and count fields must serialize as valid JSON integers");
    }

    pos = (i + 1 == expected_keys.size()) ? end : val_end + 1;
  }

  Require(pos == end, "JSON object must have no extra trailing characters");
}

void TestQuotaGuardEmptyStoreAndZeroLimits() {
  TempDirGuard tmp("prismd_quota_edge_empty");
  prismd::ProfileStore profiles(tmp.path());
  prismd::SnapshotStore snapshots(tmp.path());

  // Default limits on empty store
  const prismd::QuotaStatus def = prismd::CheckFleetQuota(profiles, snapshots);
  Require(def.within_quota, "empty store must be within default quota");
  Require(def.profile_count == 0 && def.snapshot_count == 0,
          "empty store must have 0 profiles and 0 snapshots");
  Require(def.max_profiles == 250 && def.max_snapshots == 2500,
          "default quota limits must be 250 and 2500");
  Require(ApproxEqual(def.profile_utilization_pct, 0.0),
          "empty store default profile utilization must be 0.0");
  Require(ApproxEqual(def.snapshot_utilization_pct, 0.0),
          "empty store default snapshot utilization must be 0.0");

  // Zero limits on empty store: both zero and asymmetric zero combinations
  const prismd::QuotaStatus both_zero =
      prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
  Require(both_zero.within_quota,
          "empty store with (0, 0) limits must be within quota");
  Require(both_zero.max_profiles == 0 && both_zero.max_snapshots == 0,
          "zero limits must be preserved in QuotaStatus");
  Require(ApproxEqual(both_zero.profile_utilization_pct, 0.0),
          "empty store with max_profiles=0 must report 0.0%");
  Require(ApproxEqual(both_zero.snapshot_utilization_pct, 0.0),
          "empty store with max_snapshots=0 must report 0.0%");

  const prismd::QuotaStatus zero_profiles =
      prismd::CheckFleetQuota(profiles, snapshots, 0, 10);
  Require(zero_profiles.within_quota,
          "empty store with (0, 10) limits must be within quota");
  Require(ApproxEqual(zero_profiles.profile_utilization_pct, 0.0) &&
              ApproxEqual(zero_profiles.snapshot_utilization_pct, 0.0),
          "empty store with (0, 10) must report 0.0% utilization");

  const prismd::QuotaStatus zero_snapshots =
      prismd::CheckFleetQuota(profiles, snapshots, 10, 0);
  Require(zero_snapshots.within_quota,
          "empty store with (10, 0) limits must be within quota");
  Require(ApproxEqual(zero_snapshots.profile_utilization_pct, 0.0) &&
              ApproxEqual(zero_snapshots.snapshot_utilization_pct, 0.0),
          "empty store with (10, 0) must report 0.0% utilization");
}

void TestQuotaGuardExactBoundariesAndMixedZeroLimits() {
  TempDirGuard tmp("prismd_quota_edge_bounds");
  prismd::ProfileStore profiles(tmp.path());
  prismd::SnapshotStore snapshots(tmp.path());

  const prismd::ProfileRecord p1 =
      profiles.CreateProfile("EdgeAlpha", "anchor-win-01", "chromium");
  Require(!p1.id.empty(), "profile p1 must have an ID");

  // 1 profile, 0 snapshots with (0, 0): profile over zero limit, snapshot at 0
  const prismd::QuotaStatus one_prof_zero_limits =
      prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
  Require(!one_prof_zero_limits.within_quota,
          "1 profile with max_profiles=0 must exceed quota");
  Require(ApproxEqual(one_prof_zero_limits.profile_utilization_pct, 100.0),
          "non-zero profiles with max_profiles=0 must report 100.0%");
  Require(ApproxEqual(one_prof_zero_limits.snapshot_utilization_pct, 0.0),
          "zero snapshots with max_snapshots=0 must report 0.0%");

  // Add second profile and 4 snapshots total (2 + 2)
  const prismd::ProfileRecord p2 =
      profiles.CreateProfile("EdgeBeta", "anchor-mac-01", "gecko");
  Require(!p2.id.empty(), "profile p2 must have an ID");
  Require(snapshots.CreateSnapshot(p1, "s1").has_value(), "s1 must succeed");
  Require(snapshots.CreateSnapshot(p1, "s2").has_value(), "s2 must succeed");
  Require(snapshots.CreateSnapshot(p2, "s3").has_value(), "s3 must succeed");
  Require(snapshots.CreateSnapshot(p2, "s4").has_value(), "s4 must succeed");

  // Exact boundary: 2/2 profiles and 4/4 snapshots -> within_quota == true
  const prismd::QuotaStatus exact =
      prismd::CheckFleetQuota(profiles, snapshots, 2, 4);
  Require(exact.within_quota,
          "exact boundary (2/2 profiles, 4/4 snapshots) must be within quota");
  Require(ApproxEqual(exact.profile_utilization_pct, 100.0),
          "exact profile boundary utilization must be 100.0%");
  Require(ApproxEqual(exact.snapshot_utilization_pct, 100.0),
          "exact snapshot boundary utilization must be 100.0%");

  // Off-by-one over profile limit only: 2/1 profiles, 4/4 snapshots
  const prismd::QuotaStatus over_prof_by_one =
      prismd::CheckFleetQuota(profiles, snapshots, 1, 4);
  Require(!over_prof_by_one.within_quota,
          "profile_count == max_profiles + 1 must exceed quota");
  Require(ApproxEqual(over_prof_by_one.profile_utilization_pct, 200.0),
          "2/1 profiles must report 200.0%");
  Require(ApproxEqual(over_prof_by_one.snapshot_utilization_pct, 100.0),
          "4/4 snapshots must report 100.0%");

  // Off-by-one over snapshot limit only: 2/2 profiles, 4/3 snapshots
  const prismd::QuotaStatus over_snap_by_one =
      prismd::CheckFleetQuota(profiles, snapshots, 2, 3);
  Require(!over_snap_by_one.within_quota,
          "snapshot_count == max_snapshots + 1 must exceed quota");
  Require(ApproxEqual(over_snap_by_one.profile_utilization_pct, 100.0),
          "2/2 profiles must report 100.0%");
  Require(ApproxEqual(over_snap_by_one.snapshot_utilization_pct,
                      400.0 / 3.0, 1e-6),
          "4/3 snapshots must report 133.333333%");

  // Asymmetric zero limit with populated store
  const prismd::QuotaStatus zero_prof_only =
      prismd::CheckFleetQuota(profiles, snapshots, 0, 8);
  Require(!zero_prof_only.within_quota,
          "populated profiles with max_profiles=0 must exceed quota");
  Require(ApproxEqual(zero_prof_only.profile_utilization_pct, 100.0),
          "populated profiles with max_profiles=0 must report 100.0%");
  Require(ApproxEqual(zero_prof_only.snapshot_utilization_pct, 50.0),
          "4/8 snapshots must report 50.0%");

  const prismd::QuotaStatus zero_snap_only =
      prismd::CheckFleetQuota(profiles, snapshots, 8, 0);
  Require(!zero_snap_only.within_quota,
          "populated snapshots with max_snapshots=0 must exceed quota");
  Require(ApproxEqual(zero_snap_only.profile_utilization_pct, 25.0),
          "2/8 profiles must report 25.0%");
  Require(ApproxEqual(zero_snap_only.snapshot_utilization_pct, 100.0),
          "populated snapshots with max_snapshots=0 must report 100.0%");

  // Deleting all profiles returns fleet to empty & within (0, 0)
  Require(profiles.DeleteProfile(p1.id), "deleting p1 must succeed");
  Require(profiles.DeleteProfile(p2.id), "deleting p2 must succeed");
  const prismd::QuotaStatus after_clear =
      prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
  Require(after_clear.within_quota,
          "cleared fleet must be within (0, 0) quota");
  Require(after_clear.profile_count == 0 && after_clear.snapshot_count == 0,
          "cleared fleet must report 0 active profiles and 0 active snapshots");
  Require(ApproxEqual(after_clear.profile_utilization_pct, 0.0) &&
              ApproxEqual(after_clear.snapshot_utilization_pct, 0.0),
          "cleared fleet with (0, 0) must report 0.0% utilization");
}

void TestQuotaGuardOverflowSafeLimits() {
  TempDirGuard tmp("prismd_quota_edge_max");
  prismd::ProfileStore profiles(tmp.path());
  prismd::SnapshotStore snapshots(tmp.path());

  constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();

  // Empty store with SIZE_MAX limits
  const prismd::QuotaStatus empty_max =
      prismd::CheckFleetQuota(profiles, snapshots, kMaxSize, kMaxSize);
  Require(empty_max.within_quota,
          "empty store with SIZE_MAX limits must be within quota");
  Require(empty_max.max_profiles == kMaxSize &&
              empty_max.max_snapshots == kMaxSize,
          "SIZE_MAX limits must be echoed without truncation");
  Require(ApproxEqual(empty_max.profile_utilization_pct, 0.0) &&
              ApproxEqual(empty_max.snapshot_utilization_pct, 0.0),
          "empty store with SIZE_MAX limits must have 0.0% utilization");

  // Populated store with SIZE_MAX limits: finite, non-negative, near 0%
  const prismd::ProfileRecord p =
      profiles.CreateProfile("MaxLimitProfile", "anchor-lin-01", "chromium");
  Require(snapshots.CreateSnapshot(p, "s-max").has_value(),
          "snapshot creation must succeed");

  const prismd::QuotaStatus populated_max =
      prismd::CheckFleetQuota(profiles, snapshots, kMaxSize, kMaxSize);
  Require(populated_max.within_quota,
          "populated store with SIZE_MAX limits must be within quota");
  Require(populated_max.profile_count == 1 && populated_max.snapshot_count == 1,
          "counts must remain exact with SIZE_MAX limits");
  Require(std::isfinite(populated_max.profile_utilization_pct) &&
              populated_max.profile_utilization_pct >= 0.0 &&
              populated_max.profile_utilization_pct < 1e-6,
          "1/SIZE_MAX profile utilization must be finite and near 0");
  Require(std::isfinite(populated_max.snapshot_utilization_pct) &&
              populated_max.snapshot_utilization_pct >= 0.0 &&
              populated_max.snapshot_utilization_pct < 1e-6,
          "1/SIZE_MAX snapshot utilization must be finite and near 0");
}

void TestStorageBudgetEmptyNonExistentAndZeroByteFiles() {
  TempDirGuard store_tmp("prismd_sb_edge_empty_store");
  prismd::ProfileStore store(store_tmp.path());
  prismd::SnapshotStore snapshots(store_tmp.path());

  // 1. Existing empty directory with nested empty subdirectories
  TempDirGuard empty_data("prismd_sb_edge_empty_data");
  std::error_code ec;
  Require(std::filesystem::create_directories(
              empty_data.path() / "profiles" / "nested_empty", ec) &&
              !ec,
          "creating nested empty dirs must succeed");
  Require(std::filesystem::create_directories(
              empty_data.path() / "snapshots" / "empty_snap", ec) &&
              !ec,
          "creating nested empty snapshots dir must succeed");

  const prismd::StorageBudgetReport empty_report =
      prismd::ComputeStorageBudget(empty_data.path(), store, snapshots);
  Require(empty_report.budget_bytes == 536870912ULL,
          "default budget_bytes must be 512 MiB");
  Require(empty_report.total_bytes == 0 && empty_report.file_count == 0,
          "directory with only empty subdirs must report 0 bytes and 0 files");
  Require(empty_report.profiles_bytes == 0 &&
              empty_report.snapshots_bytes == 0 &&
              empty_report.audit_bytes == 0 && empty_report.other_bytes == 0,
          "all category byte totals must be 0");
  Require(empty_report.profile_count == 0 && empty_report.snapshot_count == 0,
          "empty store must report 0 profiles and 0 snapshots");
  Require(ApproxEqual(empty_report.utilization_pct, 0.0),
          "empty directory utilization must be 0.0");
  Require(!empty_report.over_budget, "empty directory must not be over_budget");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(empty_report));

  // 2. Empty directory with budget_bytes == 0
  const prismd::StorageBudgetReport empty_zero_budget =
      prismd::ComputeStorageBudget(empty_data.path(), store, snapshots, 0ULL);
  Require(empty_zero_budget.budget_bytes == 0ULL,
          "zero budget must be preserved");
  Require(ApproxEqual(empty_zero_budget.utilization_pct, 0.0),
          "zero budget on empty dir must yield 0.0% utilization");
  Require(!empty_zero_budget.over_budget,
          "zero budget on empty dir must set over_budget=false");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(empty_zero_budget));

  // 3. Regular file passed as data_dir (not a directory)
  const std::filesystem::path single_file =
      empty_data.path() / "not_a_directory.bin";
  WriteBytes(single_file, 128);
  const prismd::StorageBudgetReport file_as_dir =
      prismd::ComputeStorageBudget(single_file, store, snapshots, 64ULL);
  Require(file_as_dir.total_bytes == 0 && file_as_dir.file_count == 0,
          "regular file path passed as data_dir must report 0 bytes/files");
  Require(!file_as_dir.over_budget,
          "regular file path passed as data_dir must not be over_budget");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(file_as_dir));

  // 4. Non-existent directory with budget_bytes == 0
  const prismd::StorageBudgetReport missing_zero =
      prismd::ComputeStorageBudget(empty_data.path() / "missing_dir", store,
                                   snapshots, 0ULL);
  Require(missing_zero.total_bytes == 0 && missing_zero.file_count == 0,
          "non-existent dir must report 0 bytes and 0 files");
  Require(!missing_zero.over_budget &&
              ApproxEqual(missing_zero.utilization_pct, 0.0),
          "non-existent dir with zero budget must not be over_budget");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(missing_zero));

  // 5. Zero-byte regular files across all four categories
  TempDirGuard zero_files_dir("prismd_sb_edge_zero_files");
  WriteBytes(zero_files_dir.path() / "profiles" / "empty_p.json", 0);
  WriteBytes(zero_files_dir.path() / "snapshots" / "empty_s.bin", 0);
  WriteBytes(zero_files_dir.path() / "audit_empty.log", 0);
  WriteBytes(zero_files_dir.path() / "misc.dat", 0);

  const prismd::StorageBudgetReport zero_files_report =
      prismd::ComputeStorageBudget(zero_files_dir.path(), store, snapshots,
                                   1ULL);
  Require(zero_files_report.file_count == 4,
          "four 0-byte files must still increment file_count to 4");
  Require(zero_files_report.total_bytes == 0,
          "four 0-byte files must sum to 0 total_bytes");
  Require(ApproxEqual(zero_files_report.utilization_pct, 0.0),
          "0 total_bytes with budget=1 must yield 0.0%");
  Require(!zero_files_report.over_budget,
          "0 total_bytes with budget=1 must not be over_budget");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(zero_files_report));
}

void TestStorageBudgetExactBoundariesAndRounding() {
  TempDirGuard store_tmp("prismd_sb_edge_bounds_store");
  prismd::ProfileStore store(store_tmp.path());
  prismd::SnapshotStore snapshots(store_tmp.path());

  const prismd::ProfileRecord p1 =
      store.CreateProfile("BudgetOne", "anchor-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("BudgetTwo", "anchor-02", "gecko");
  Require(snapshots.CreateSnapshot(p1, "snap-a").has_value(),
          "snap-a must succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-b").has_value(),
          "snap-b must succeed");
  // Delete p2 to confirm StorageBudget only counts active profiles/snapshots
  Require(store.DeleteProfile(p2.id), "deleting p2 must succeed");

  TempDirGuard data_dir("prismd_sb_edge_bounds_data");
  // Category precedence & case-insensitivity:
  // "SNAPSHOT" takes priority over "audit" and "profile"
  WriteBytes(data_dir.path() / "PROFILES" / "profile_1.json", 250);
  WriteBytes(data_dir.path() / "SNAPSHOTS" / "audit_profile_snap.bin", 300);
  WriteBytes(data_dir.path() / "AUDIT" / "profile_audit.jsonl", 200);
  WriteBytes(data_dir.path() / "misc" / "blob.bin", 250);
  // Total = 1000 bytes across 4 files

  // 1. Just under boundary: 1000 / 1001 -> 99.90%, not over_budget
  const prismd::StorageBudgetReport under_by_one =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 1001ULL);
  Require(under_by_one.total_bytes == 1000ULL, "total_bytes must be 1000");
  Require(under_by_one.profiles_bytes == 250ULL, "profiles_bytes must be 250");
  Require(under_by_one.snapshots_bytes == 300ULL,
          "snapshots_bytes must be 300 (snapshot precedence)");
  Require(under_by_one.audit_bytes == 200ULL,
          "audit_bytes must be 200 (audit over profile precedence)");
  Require(under_by_one.other_bytes == 250ULL, "other_bytes must be 250");
  Require(under_by_one.profiles_bytes + under_by_one.snapshots_bytes +
                  under_by_one.audit_bytes + under_by_one.other_bytes ==
              under_by_one.total_bytes,
          "category bytes must sum strictly to total_bytes");
  Require(under_by_one.file_count == 4, "file_count must be 4");
  Require(under_by_one.profile_count == 1 && under_by_one.snapshot_count == 1,
          "counts must reflect only active profiles and their snapshots");
  Require(!under_by_one.over_budget, "1000/1001 must not be over_budget");
  Require(ApproxEqual(under_by_one.utilization_pct, 99.90),
          "1000/1001 must round to 99.90%");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(under_by_one));

  // 2. Exact boundary: 1000 / 1000 -> 100.00%, NOT over_budget
  const prismd::StorageBudgetReport exact =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 1000ULL);
  Require(!exact.over_budget,
          "total_bytes == budget_bytes must NOT be over_budget");
  Require(ApproxEqual(exact.utilization_pct, 100.0),
          "1000/1000 must yield 100.00%");
  const std::string exact_json = prismd::StorageBudgetToJson(exact);
  ValidateStorageBudgetJson(exact_json);
  Require(exact_json.find(R"("utilization_pct":100.00,"over_budget":false)") !=
              std::string::npos,
          "exact boundary JSON must show 100.00 and over_budget=false");

  // 3. Just over boundary: 1000 / 999 -> 100.10%, over_budget == true
  const prismd::StorageBudgetReport over_by_one =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 999ULL);
  Require(over_by_one.over_budget,
          "total_bytes == budget_bytes + 1 must be over_budget");
  Require(ApproxEqual(over_by_one.utilization_pct, 100.10),
          "1000/999 must round to 100.10%");
  const std::string over_json = prismd::StorageBudgetToJson(over_by_one);
  ValidateStorageBudgetJson(over_json);
  Require(over_json.find(R"("utilization_pct":100.10,"over_budget":true)") !=
              std::string::npos,
          "over-by-one JSON must show 100.10 and over_budget=true");

  // 4. Zero budget with non-empty data: utilization 0.00, over_budget == false
  const prismd::StorageBudgetReport zero_budget =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 0ULL);
  Require(zero_budget.total_bytes == 1000ULL,
          "total_bytes must still be computed when budget_bytes == 0");
  Require(ApproxEqual(zero_budget.utilization_pct, 0.0),
          "budget_bytes == 0 must yield 0.00% utilization");
  Require(!zero_budget.over_budget,
          "budget_bytes == 0 must set over_budget == false");
  const std::string zero_json = prismd::StorageBudgetToJson(zero_budget);
  ValidateStorageBudgetJson(zero_json);
  Require(zero_json.find(R"("budget_bytes":0,"total_bytes":1000)") !=
              std::string::npos,
          "zero budget JSON must record budget_bytes=0 and total_bytes=1000");

  // 5. Rounding check: 1000 / 3000 -> 33.33, 1000 / 1500 -> 66.67
  const prismd::StorageBudgetReport third =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 3000ULL);
  Require(ApproxEqual(third.utilization_pct, 33.33),
          "1000/3000 must round to 33.33%");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(third));

  const prismd::StorageBudgetReport two_thirds =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 1500ULL);
  Require(ApproxEqual(two_thirds.utilization_pct, 66.67),
          "1000/1500 must round to 66.67%");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(two_thirds));
}

void TestStorageBudgetOverflowSafeAndJsonSanitization() {
  TempDirGuard store_tmp("prismd_sb_edge_overflow_store");
  prismd::ProfileStore store(store_tmp.path());
  prismd::SnapshotStore snapshots(store_tmp.path());

  TempDirGuard data_dir("prismd_sb_edge_overflow_data");
  WriteBytes(data_dir.path() / "profiles" / "p.bin", 512);

  constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
  constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();

  // 1. Live ComputeStorageBudget with UINT64_MAX budget
  const prismd::StorageBudgetReport max_budget = prismd::ComputeStorageBudget(
      data_dir.path(), store, snapshots, kMaxU64);
  Require(max_budget.budget_bytes == kMaxU64,
          "UINT64_MAX budget_bytes must be preserved exactly");
  Require(max_budget.total_bytes == 512ULL, "total_bytes must be 512");
  Require(!max_budget.over_budget,
          "512 bytes under UINT64_MAX budget must not be over_budget");
  Require(ApproxEqual(max_budget.utilization_pct, 0.0),
          "512 / UINT64_MAX utilization must round cleanly to 0.0");
  const std::string max_budget_json = prismd::StorageBudgetToJson(max_budget);
  ValidateStorageBudgetJson(max_budget_json);
  Require(max_budget_json.find(R"("budget_bytes":18446744073709551615,)") !=
              std::string::npos,
          "UINT64_MAX must serialize as exact unsigned 64-bit decimal");

  // 2. Live ComputeStorageBudget with budget_bytes == 1
  const prismd::StorageBudgetReport one_byte_budget =
      prismd::ComputeStorageBudget(data_dir.path(), store, snapshots, 1ULL);
  Require(one_byte_budget.over_budget, "512/1 must be over_budget");
  Require(ApproxEqual(one_byte_budget.utilization_pct, 51200.0),
          "512/1 must report 51200.00%");
  ValidateStorageBudgetJson(prismd::StorageBudgetToJson(one_byte_budget));

  // 3. Synthetic extreme report serialization (UINT64_MAX / SIZE_MAX fields)
  prismd::StorageBudgetReport extreme;
  extreme.budget_bytes = kMaxU64;
  extreme.total_bytes = kMaxU64;
  extreme.profiles_bytes = kMaxU64;
  extreme.snapshots_bytes = 0;
  extreme.audit_bytes = 0;
  extreme.other_bytes = 0;
  extreme.file_count = kMaxSize;
  extreme.profile_count = kMaxSize;
  extreme.snapshot_count = kMaxSize;
  extreme.utilization_pct = 100.0;
  extreme.over_budget = false;
  const std::string extreme_json = prismd::StorageBudgetToJson(extreme);
  ValidateStorageBudgetJson(extreme_json);
  Require(extreme_json.find(R"("total_bytes":18446744073709551615,)") !=
              std::string::npos,
          "extreme total_bytes must serialize without signed wraparound");

  // 4. Non-finite utilization_pct values (NaN, +Inf, -Inf) must sanitize to 0.00
  const std::vector<double> non_finite_values = {
      std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity(),
      -std::numeric_limits<double>::infinity(),
  };
  for (double bad_pct : non_finite_values) {
    prismd::StorageBudgetReport bad = max_budget;
    bad.utilization_pct = bad_pct;
    const std::string sanitized = prismd::StorageBudgetToJson(bad);
    ValidateStorageBudgetJson(sanitized);
    Require(sanitized.find(R"("utilization_pct":0.00,)") != std::string::npos,
            "non-finite utilization_pct must sanitize to 0.00 in JSON");
  }
}

}  // namespace

int main() {
  TestQuotaGuardEmptyStoreAndZeroLimits();
  TestQuotaGuardExactBoundariesAndMixedZeroLimits();
  TestQuotaGuardOverflowSafeLimits();
  TestStorageBudgetEmptyNonExistentAndZeroByteFiles();
  TestStorageBudgetExactBoundariesAndRounding();
  TestStorageBudgetOverflowSafeAndJsonSanitization();

  std::cout << R"({"suite":"prismd_quota_and_storage_budget_edge_cases","status":"PASS"})"
            << "\n";
  return 0;
}
