// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Quota Guard and Audit NDJSON Exporter

#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "audit_export.h"
#include "audit_ledger.h"
#include "crypto_vault.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "quota_guard.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

bool ApproxEqual(double actual, double expected, double eps = 1e-6) {
  return std::fabs(actual - expected) <= eps;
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
  Require(std::filesystem::create_directories(dir),
          "failed to create temporary test directory");
  return dir;
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  if (text.empty()) {
    return lines;
  }
  std::size_t start = 0;
  while (true) {
    const std::size_t pos = text.find('\n', start);
    if (pos == std::string::npos) {
      lines.push_back(text.substr(start));
      break;
    }
    lines.push_back(text.substr(start, pos - start));
    start = pos + 1;
  }
  return lines;
}

void TestQuotaGuardEmptyFleet() {
  TempDirGuard tmp(MakeTempDir("prismd_quota_empty"));
  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);

  const prismd::QuotaStatus default_status =
      prismd::CheckFleetQuota(profiles, snapshots);
  Require(default_status.within_quota,
          "empty fleet should be within default quota");
  Require(default_status.profile_count == 0,
          "empty fleet profile_count should be 0");
  Require(default_status.max_profiles == 250,
          "default max_profiles should be 250");
  Require(default_status.snapshot_count == 0,
          "empty fleet snapshot_count should be 0");
  Require(default_status.max_snapshots == 2500,
          "default max_snapshots should be 2500");
  Require(ApproxEqual(default_status.profile_utilization_pct, 0.0),
          "empty fleet profile_utilization_pct should be 0.0");
  Require(ApproxEqual(default_status.snapshot_utilization_pct, 0.0),
          "empty fleet snapshot_utilization_pct should be 0.0");

  const prismd::QuotaStatus zero_limit =
      prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
  Require(zero_limit.within_quota,
          "empty fleet should be within zero-limit quota");
  Require(ApproxEqual(zero_limit.profile_utilization_pct, 0.0),
          "empty fleet with max_profiles=0 should report 0% utilization");
  Require(ApproxEqual(zero_limit.snapshot_utilization_pct, 0.0),
          "empty fleet with max_snapshots=0 should report 0% utilization");
}

void TestQuotaGuardBoundariesAndCustomLimits() {
  TempDirGuard tmp(MakeTempDir("prismd_quota_bounds"));
  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);

  const prismd::ProfileRecord p1 =
      profiles.CreateProfile("Alpha", "anchor-001", "chromium");
  const prismd::ProfileRecord p2 =
      profiles.CreateProfile("Beta", "anchor-002", "gecko");
  Require(!p1.id.empty() && !p2.id.empty(), "created profiles must have IDs");

  const std::optional<prismd::SnapshotRecord> s1 =
      snapshots.CreateSnapshot(p1, "snap-1");
  const std::optional<prismd::SnapshotRecord> s2 =
      snapshots.CreateSnapshot(p1, "snap-2");
  const std::optional<prismd::SnapshotRecord> s3 =
      snapshots.CreateSnapshot(p2, "snap-3");
  Require(s1.has_value() && s2.has_value() && s3.has_value(),
          "snapshot creation should succeed");

  // Under custom limits: 2/4 profiles (50%), 3/6 snapshots (50%)
  const prismd::QuotaStatus under =
      prismd::CheckFleetQuota(profiles, snapshots, 4, 6);
  Require(under.within_quota, "fleet under custom limits should be within quota");
  Require(under.profile_count == 2, "profile_count should be 2");
  Require(under.max_profiles == 4, "max_profiles should match custom limit 4");
  Require(under.snapshot_count == 3, "snapshot_count should be 3");
  Require(under.max_snapshots == 6, "max_snapshots should match custom limit 6");
  Require(ApproxEqual(under.profile_utilization_pct, 50.0),
          "profile_utilization_pct should be 50.0%");
  Require(ApproxEqual(under.snapshot_utilization_pct, 50.0),
          "snapshot_utilization_pct should be 50.0%");

  // Exact at-limit boundary: 2/2 profiles (100%), 3/3 snapshots (100%)
  const prismd::QuotaStatus at_limit =
      prismd::CheckFleetQuota(profiles, snapshots, 2, 3);
  Require(at_limit.within_quota,
          "fleet exactly at profile and snapshot limits should be within quota");
  Require(ApproxEqual(at_limit.profile_utilization_pct, 100.0),
          "at-limit profile_utilization_pct should be 100.0%");
  Require(ApproxEqual(at_limit.snapshot_utilization_pct, 100.0),
          "at-limit snapshot_utilization_pct should be 100.0%");

  // Over-limit profiles only: 2/1 profiles (200%), 3/10 snapshots (30%)
  const prismd::QuotaStatus over_profiles =
      prismd::CheckFleetQuota(profiles, snapshots, 1, 10);
  Require(!over_profiles.within_quota,
          "exceeding max_profiles should mark within_quota == false");
  Require(ApproxEqual(over_profiles.profile_utilization_pct, 200.0),
          "2/1 profiles should report 200.0% utilization");
  Require(ApproxEqual(over_profiles.snapshot_utilization_pct, 30.0),
          "3/10 snapshots should report 30.0% utilization");

  // Over-limit snapshots only: 2/10 profiles (20%), 3/2 snapshots (150%)
  const prismd::QuotaStatus over_snapshots =
      prismd::CheckFleetQuota(profiles, snapshots, 10, 2);
  Require(!over_snapshots.within_quota,
          "exceeding max_snapshots should mark within_quota == false");
  Require(ApproxEqual(over_snapshots.profile_utilization_pct, 20.0),
          "2/10 profiles should report 20.0% utilization");
  Require(ApproxEqual(over_snapshots.snapshot_utilization_pct, 150.0),
          "3/2 snapshots should report 150.0% utilization");

  // Zero-limit with non-empty fleet
  const prismd::QuotaStatus zero_over =
      prismd::CheckFleetQuota(profiles, snapshots, 0, 0);
  Require(!zero_over.within_quota,
          "non-empty fleet with zero limits should exceed quota");
  Require(ApproxEqual(zero_over.profile_utilization_pct, 100.0),
          "non-empty profiles with max_profiles=0 should report 100.0%");
  Require(ApproxEqual(zero_over.snapshot_utilization_pct, 100.0),
          "non-empty snapshots with max_snapshots=0 should report 100.0%");

  // Deleting a profile reduces active profile and counted snapshot totals
  Require(profiles.DeleteProfile(p2.id), "deleting profile p2 should succeed");
  const prismd::QuotaStatus after_delete =
      prismd::CheckFleetQuota(profiles, snapshots, 1, 2);
  Require(after_delete.within_quota,
          "fleet should return within quota after deleting p2");
  Require(after_delete.profile_count == 1, "profile_count should be 1");
  Require(after_delete.snapshot_count == 2,
          "snapshot_count should count only active profile snapshots");
}

void TestAuditExportEmptyLedger() {
  TempDirGuard tmp(MakeTempDir("prismd_audit_export_empty"));
  prismd::AuditLedger ledger(tmp.path);

  const prismd::AuditExportResult res = prismd::ExportAuditNdjson(ledger);
  Require(res.entry_count == 0, "empty ledger export should have 0 entries");
  Require(res.chain_valid, "empty ledger chain should be valid");
  Require(res.ndjson.empty(), "empty ledger ndjson should be empty");
  Require(res.sha256.size() == 64, "sha256 digest should be 64 hex chars");
  Require(res.sha256 == prismd::Sha256Hex(""),
          "empty ledger sha256 should match SHA-256 of empty string");
}

void TestAuditExportMultipleEntriesNdjson() {
  TempDirGuard tmp(MakeTempDir("prismd_audit_export_multi"));
  prismd::AuditLedger ledger(tmp.path);

  const prismd::AuditEntry e1 =
      ledger.Append("profile.create", "created profile p-001");
  const prismd::AuditEntry e2 =
      ledger.Append("snapshot.create", "created snapshot s-001");
  const prismd::AuditEntry e3 =
      ledger.Append("engine.register", "registered chromium 135");
  Require(e1.seq == 1 && e2.seq == 2 && e3.seq == 3,
          "audit entries should have sequential seq numbers");

  const prismd::AuditExportResult res = prismd::ExportAuditNdjson(ledger);
  Require(res.entry_count == 3, "export should contain 3 entries");
  Require(res.chain_valid, "unmodified ledger chain should be valid");
  Require(!res.ndjson.empty() && res.ndjson.back() != '\n',
          "ndjson should not have a trailing newline");
  Require(res.sha256 == prismd::Sha256Hex(res.ndjson),
          "export sha256 must match Sha256Hex(ndjson)");

  const std::vector<std::string> lines = SplitLines(res.ndjson);
  Require(lines.size() == 3, "3 entries must produce 3 NDJSON lines");

  const std::vector<prismd::AuditEntry> expected = {e1, e2, e3};
  for (std::size_t i = 0; i < expected.size(); ++i) {
    const std::string& line = lines[i];
    const prismd::AuditEntry& entry = expected[i];
    Require(!line.empty() && line.front() == '{' && line.back() == '}',
            "each NDJSON line should be a JSON object");
    Require(line.find("\"seq\":" + std::to_string(entry.seq) + ",") !=
                std::string::npos,
            "NDJSON line should contain matching seq");
    Require(line.find("\"timestamp_utc\":\"" + entry.timestamp_utc + "\"") !=
                std::string::npos,
            "NDJSON line should contain matching timestamp_utc");
    Require(line.find("\"event\":\"" + entry.event + "\"") != std::string::npos,
            "NDJSON line should contain matching event");
    Require(line.find("\"detail\":\"" + entry.detail + "\"") !=
                std::string::npos,
            "NDJSON line should contain matching detail");
    Require(line.find("\"hash\":\"" + entry.hash + "\"}") != std::string::npos,
            "NDJSON line should contain matching hash");
  }
}

void TestAuditExportJsonEscaping() {
  TempDirGuard tmp(MakeTempDir("prismd_audit_export_escape"));
  prismd::AuditLedger ledger(tmp.path);

  std::string special_detail = "quote=\"hello\" path=C:\\prism\\bin ";
  special_detail.push_back('\b');
  special_detail.push_back('\f');
  special_detail.push_back('\x01');
  special_detail.append(" line1\nline2\tcol");

  const prismd::AuditEntry entry =
      ledger.Append("security.\"escape\"\\test", special_detail);
  Require(entry.seq == 1, "escaped audit entry should be appended");

  const prismd::AuditExportResult res = prismd::ExportAuditNdjson(ledger);
  Require(res.entry_count == 1, "escaped export should have 1 entry");
  Require(res.chain_valid, "escaped ledger chain should be valid");
  Require(res.ndjson.find('\n') == std::string::npos,
          "single escaped entry must stay on a single NDJSON line");
  Require(res.ndjson.find(R"("event":"security.\"escape\"\\test")") !=
              std::string::npos,
          "event quotes and backslashes must be JSON-escaped");
  Require(res.ndjson.find(R"(quote=\"hello\" path=C:\\prism\\bin)") !=
              std::string::npos,
          "detail quotes and backslashes must be JSON-escaped");
  for (unsigned char c : res.ndjson) {
    Require(c >= 0x20, "NDJSON export must contain no raw control chars");
  }
  Require(res.sha256 == prismd::Sha256Hex(res.ndjson),
          "escaped export sha256 must match Sha256Hex(ndjson)");
}

void TestAuditExportLimitTruncationAndTamperDetection() {
  TempDirGuard tmp(MakeTempDir("prismd_audit_export_limit"));
  prismd::AuditLedger ledger(tmp.path);

  for (int i = 1; i <= 5; ++i) {
    ledger.Append("event.step", "step-" + std::to_string(i));
  }

  // Limit truncation returns the tail entries
  const prismd::AuditExportResult tail2 = prismd::ExportAuditNdjson(ledger, 2);
  Require(tail2.entry_count == 2, "limit=2 should return 2 entries");
  Require(tail2.chain_valid, "truncated export should keep chain_valid == true");
  const std::vector<std::string> lines = SplitLines(tail2.ndjson);
  Require(lines.size() == 2, "limit=2 should produce 2 NDJSON lines");
  Require(lines[0].find("\"seq\":4,") != std::string::npos,
          "first truncated line should be seq 4");
  Require(lines[1].find("\"seq\":5,") != std::string::npos,
          "second truncated line should be seq 5");
  Require(tail2.sha256 == prismd::Sha256Hex(tail2.ndjson),
          "truncated export sha256 must match Sha256Hex(ndjson)");

  // Zero limit returns empty output
  const prismd::AuditExportResult zero = prismd::ExportAuditNdjson(ledger, 0);
  Require(zero.entry_count == 0, "limit=0 should return 0 entries");
  Require(zero.ndjson.empty(), "limit=0 should return empty ndjson");
  Require(zero.chain_valid, "limit=0 should still report valid chain");
  Require(zero.sha256 == prismd::Sha256Hex(""),
          "limit=0 sha256 should match empty string digest");

  // Tampering with persisted ledger file must flip chain_valid to false
  const std::filesystem::path log_file = tmp.path / "audit_ledger.log";
  std::ifstream in(log_file, std::ios::in | std::ios::binary);
  Require(in.is_open(), "audit_ledger.log should exist on disk");
  std::ostringstream buffer;
  buffer << in.rdbuf();
  in.close();

  std::string content = buffer.str();
  const std::size_t pos = content.find("step-3");
  Require(pos != std::string::npos, "audit_ledger.log should contain step-3");
  content.replace(pos, 6, "TAMPER");

  std::ofstream out(log_file, std::ios::out | std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "should be able to overwrite audit_ledger.log for tamper test");
  out << content;
  out.close();

  const prismd::AuditExportResult tampered = prismd::ExportAuditNdjson(ledger, 5);
  Require(!tampered.chain_valid,
          "tampered ledger file must report chain_valid == false");
  Require(tampered.sha256 == prismd::Sha256Hex(tampered.ndjson),
          "tampered export sha256 must still match Sha256Hex(ndjson)");
}

}  // namespace

int main() {
  TestQuotaGuardEmptyFleet();
  TestQuotaGuardBoundariesAndCustomLimits();
  TestAuditExportEmptyLedger();
  TestAuditExportMultipleEntriesNdjson();
  TestAuditExportJsonEscaping();
  TestAuditExportLimitTruncationAndTamperDetection();
  std::cout << R"({"suite":"prismd_quota_and_audit_export","status":"PASS"})"
            << "\n";
  return 0;
}
