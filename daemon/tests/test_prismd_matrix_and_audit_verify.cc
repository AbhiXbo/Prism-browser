// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Anchor Coverage Matrix and Audit Verify Report

#include <unistd.h>

#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "anchor_matrix.h"
#include "audit_ledger.h"
#include "audit_verify_report.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

bool IsHex64(const std::string& value) {
  if (value.size() != 64) {
    return false;
  }
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    const bool is_digit = (uch >= '0' && uch <= '9');
    const bool is_lower_hex = (uch >= 'a' && uch <= 'f');
    if (!is_digit && !is_lower_hex) {
      return false;
    }
  }
  return true;
}

class ScopedTempDir {
 public:
  explicit ScopedTempDir(const std::string& suffix) {
    static std::size_t counter = 0;
    ++counter;
    path_ = std::filesystem::temp_directory_path() /
            ("prismd_test_mat_aud_" + std::to_string(::getpid()) + "_" +
             std::to_string(counter) + "_" + suffix);
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
    std::filesystem::create_directories(path_, ec);
    Require(!ec && std::filesystem::exists(path_),
            "failed to create temporary test directory");
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

prismd::AnchorSummary MakeAnchor(const std::string& anchor_id,
                                 const std::string& os_family,
                                 const std::string& gpu_renderer) {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = "UTC";
  return anchor;
}

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id,
                                  bool deleted = false) {
  prismd::ProfileRecord rec;
  rec.id = id;
  rec.name = name;
  rec.anchor_id = anchor_id;
  rec.engine_flavor = "chromium";
  rec.created_at = "2026-12-07T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

void TestAnchorMatrixEmptyInputs() {
  const std::vector<prismd::AnchorSummary> anchors;
  const std::vector<prismd::ProfileRecord> profiles;

  const prismd::AnchorCoverageMatrix matrix =
      prismd::BuildAnchorCoverageMatrix(anchors, profiles);

  Require(matrix.total_anchors == 0, "empty matrix total_anchors should be 0");
  Require(matrix.total_active_profiles == 0,
          "empty matrix total_active_profiles should be 0");
  Require(matrix.bound_active_profiles == 0,
          "empty matrix bound_active_profiles should be 0");
  Require(matrix.unbound_active_profiles == 0,
          "empty matrix unbound_active_profiles should be 0");
  Require(matrix.rows.empty(), "empty matrix rows should be empty");

  const std::string json = prismd::AnchorCoverageMatrixToJson(matrix);
  Require(
      json ==
          R"({"total_anchors":0,"total_active_profiles":0,"bound_active_profiles":0,"unbound_active_profiles":0,"rows":[]})",
      "empty AnchorCoverageMatrixToJson should match canonical output");
}

void TestAnchorMatrixGpuVendorClassification() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("a-nv", "windows", "ANGLE (NVIDIA GeForce RTX 4080)"),
      MakeAnchor("a-amd1", "windows", "AMD Radeon RX 7900 XTX"),
      MakeAnchor("a-amd2", "linux", "Mesa radeon RX 6700 XT"),
      MakeAnchor("a-intel", "linux", "Mesa Intel(R) Iris(R) Xe Graphics"),
      MakeAnchor("a-apple", "macos", "Apple M3 Max"),
      MakeAnchor("a-adreno1", "android", "Adreno (TM) 750"),
      MakeAnchor("a-adreno2", "android", "QUALCOMM Mobile GPU"),
      MakeAnchor("a-mali1", "android", "Mali-G715 Immortalis"),
      MakeAnchor("a-mali2", "android", "ARM Immortalis-G720"),
      MakeAnchor("a-other1", "linux", "Google SwiftShader"),
      MakeAnchor("a-other2", "linux", ""),
  };

  const prismd::AnchorCoverageMatrix matrix =
      prismd::BuildAnchorCoverageMatrix(anchors, {});

  Require(matrix.total_anchors == 11, "total_anchors should be 11");
  Require(matrix.rows.size() == 4, "should produce 4 OS rows");

  // Rows are sorted lexicographically: android, linux, macos, windows
  const auto& android_row = matrix.rows[0];
  Require(android_row.os_family == "android", "row 0 should be android");
  Require(android_row.available_anchors == 4,
          "android should have 4 available anchors");
  Require(android_row.by_gpu_vendor.size() == 2,
          "android should have 2 GPU vendor buckets");
  Require(android_row.by_gpu_vendor.at("adreno") == 2,
          "android adreno/qualcomm count should be 2");
  Require(android_row.by_gpu_vendor.at("mali") == 2,
          "android mali/arm count should be 2");

  const auto& linux_row = matrix.rows[1];
  Require(linux_row.os_family == "linux", "row 1 should be linux");
  Require(linux_row.available_anchors == 4,
          "linux should have 4 available anchors");
  Require(linux_row.by_gpu_vendor.size() == 3,
          "linux should have 3 GPU vendor buckets");
  Require(linux_row.by_gpu_vendor.at("amd") == 1,
          "linux radeon should classify as amd");
  Require(linux_row.by_gpu_vendor.at("intel") == 1,
          "linux intel count should be 1");
  Require(linux_row.by_gpu_vendor.at("other") == 2,
          "linux swiftshader and empty renderer should classify as other");

  const auto& macos_row = matrix.rows[2];
  Require(macos_row.os_family == "macos", "row 2 should be macos");
  Require(macos_row.available_anchors == 1,
          "macos should have 1 available anchor");
  Require(macos_row.by_gpu_vendor.size() == 1 &&
              macos_row.by_gpu_vendor.at("apple") == 1,
          "macos apple count should be 1");

  const auto& windows_row = matrix.rows[3];
  Require(windows_row.os_family == "windows", "row 3 should be windows");
  Require(windows_row.available_anchors == 2,
          "windows should have 2 available anchors");
  Require(windows_row.by_gpu_vendor.size() == 2,
          "windows should have 2 GPU vendor buckets");
  Require(windows_row.by_gpu_vendor.at("amd") == 1,
          "windows amd count should be 1");
  Require(windows_row.by_gpu_vendor.at("nvidia") == 1,
          "windows nvidia count should be 1");
}

void TestAnchorMatrixBoundUnboundAndDeletedProfiles() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-1", "windows", "NVIDIA RTX 4070"),
      MakeAnchor("anc-mac-1", "macos", "Apple M2 Pro"),
      MakeAnchor("", "linux", "Intel UHD"),  // empty anchor_id must not bind
  };

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "WinBoundA", "anc-win-1", false),
      MakeProfile("p-2", "WinBoundB", "anc-win-1", false),
      MakeProfile("p-3", "MacBound", "anc-mac-1", false),
      MakeProfile("p-4", "UnboundEmpty", "", false),
      MakeProfile("p-5", "UnboundMissing", "anc-nonexistent", false),
      MakeProfile("p-del-bound", "DeletedBound", "anc-win-1", true),
      MakeProfile("p-del-unbound", "DeletedUnbound", "", true),
  };

  const prismd::AnchorCoverageMatrix matrix =
      prismd::BuildAnchorCoverageMatrix(anchors, profiles);

  Require(matrix.total_anchors == 3, "total_anchors should be 3");
  Require(matrix.total_active_profiles == 5,
          "deleted profiles must be excluded from total_active_profiles");
  Require(matrix.bound_active_profiles == 3,
          "bound_active_profiles should count only active bound profiles");
  Require(matrix.unbound_active_profiles == 2,
          "unbound_active_profiles should count empty and unknown anchors");

  Require(matrix.rows.size() == 3, "should have linux, macos, windows rows");
  Require(matrix.rows[0].os_family == "linux" &&
              matrix.rows[0].bound_profiles == 0,
          "linux row with empty anchor_id must have 0 bound profiles");
  Require(matrix.rows[1].os_family == "macos" &&
              matrix.rows[1].bound_profiles == 1,
          "macos row must have 1 bound profile");
  Require(matrix.rows[2].os_family == "windows" &&
              matrix.rows[2].bound_profiles == 2,
          "windows row must have 2 active bound profiles (excluding deleted)");
}

void TestAnchorMatrixDeterministicOsRowSorting() {
  // Supply anchors in reverse/unsorted OS order and verify deterministic sorting
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("a-z", "windows", "NVIDIA RTX 4060"),
      MakeAnchor("a-m", "macos", "Apple M1"),
      MakeAnchor("a-l", "linux", "AMD Radeon Vega"),
      MakeAnchor("a-a", "android", "Adreno 740"),
      MakeAnchor("a-z2", "windows", "Intel Arc A770"),
  };

  const prismd::AnchorCoverageMatrix matrix =
      prismd::BuildAnchorCoverageMatrix(anchors, {});

  Require(matrix.rows.size() == 4, "should have 4 sorted OS rows");
  Require(matrix.rows[0].os_family == "android", "rows[0] must be android");
  Require(matrix.rows[1].os_family == "linux", "rows[1] must be linux");
  Require(matrix.rows[2].os_family == "macos", "rows[2] must be macos");
  Require(matrix.rows[3].os_family == "windows", "rows[3] must be windows");
  Require(matrix.rows[3].available_anchors == 2,
          "windows row should aggregate both windows anchors");
}

void TestAnchorMatrixToJsonFormattingAndEscaping() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("a-win", "windows", "NVIDIA GeForce RTX 4090"),
      MakeAnchor("a-mac", "macos", "Apple M3"),
  };
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "Bound", "a-win", false),
      MakeProfile("p-2", "Unbound", "missing", false),
  };

  const prismd::AnchorCoverageMatrix matrix =
      prismd::BuildAnchorCoverageMatrix(anchors, profiles);
  const std::string json = prismd::AnchorCoverageMatrixToJson(matrix);

  Require(
      json ==
          R"({"total_anchors":2,"total_active_profiles":2,"bound_active_profiles":1,"unbound_active_profiles":1,"rows":[{"os_family":"macos","available_anchors":1,"bound_profiles":0,"by_gpu_vendor":{"apple":1}},{"os_family":"windows","available_anchors":1,"bound_profiles":1,"by_gpu_vendor":{"nvidia":1}}]})",
      "AnchorCoverageMatrixToJson should match canonical JSON output");

  // Test JSON escaping of quotes, backslashes, and control characters
  prismd::AnchorCoverageMatrix custom;
  custom.total_anchors = 1;
  custom.total_active_profiles = 0;
  custom.bound_active_profiles = 0;
  custom.unbound_active_profiles = 0;

  prismd::AnchorMatrixRow row;
  row.os_family = "os\"\\name\b\f\n\r\t";
  row.os_family.push_back('\x07');
  row.available_anchors = 1;
  row.bound_profiles = 0;
  row.by_gpu_vendor["gpu\"\\x\n"] = 1;
  custom.rows.push_back(row);

  const std::string escaped = prismd::AnchorCoverageMatrixToJson(custom);
  Require(
      escaped ==
          R"({"total_anchors":1,"total_active_profiles":0,"bound_active_profiles":0,"unbound_active_profiles":0,"rows":[{"os_family":"os\"\\name\b\f\n\r\t\u0007","available_anchors":1,"bound_profiles":0,"by_gpu_vendor":{"gpu\"\\x\n":1}}]})",
      "AnchorCoverageMatrixToJson must escape quotes, backslashes, and control chars");
}

void TestAuditVerifyReportEmptyLedger() {
  ScopedTempDir tmp("empty");
  const prismd::AuditLedger ledger(tmp.path());

  const prismd::AuditVerifyReport report =
      prismd::BuildAuditVerifyReport(ledger);

  Require(report.chain_valid, "empty ledger chain_valid should be true");
  Require(report.total_entries == 0, "empty ledger total_entries should be 0");
  Require(report.first_timestamp.empty(),
          "empty ledger first_timestamp should be empty");
  Require(report.last_timestamp.empty(),
          "empty ledger last_timestamp should be empty");
  Require(report.head_hash.empty(), "empty ledger head_hash should be empty");
  Require(report.distinct_event_types == 0,
          "empty ledger distinct_event_types should be 0");
  Require(report.event_type_counts.empty(),
          "empty ledger event_type_counts should be empty");

  const std::string json = prismd::AuditVerifyReportToJson(report);
  Require(
      json ==
          R"({"chain_valid":true,"total_entries":0,"first_timestamp":"","last_timestamp":"","head_hash":"","distinct_event_types":0,"event_type_counts":{}})",
      "empty AuditVerifyReportToJson should match canonical output");
}

void TestAuditVerifyReportPopulatedLedger() {
  ScopedTempDir tmp("populated");
  prismd::AuditLedger ledger(tmp.path());

  const prismd::AuditEntry e1 =
      ledger.Append("profile.create", "created profile p-1");
  const prismd::AuditEntry e2 =
      ledger.Append("proxy.bind", "bound relay 127.0.0.1:18081");
  const prismd::AuditEntry e3 =
      ledger.Append("profile.create", "created profile p-2");
  const prismd::AuditEntry e4 =
      ledger.Append("snapshot.take", "snapshot snap-1");
  const prismd::AuditEntry e5 =
      ledger.Append("snapshot.take", "snapshot snap-2");

  Require(e1.seq == 1 && e5.seq == 5,
          "appended audit entries should have sequential sequence numbers");

  const prismd::AuditVerifyReport report =
      prismd::BuildAuditVerifyReport(ledger);

  Require(report.chain_valid, "populated ledger chain_valid should be true");
  Require(report.total_entries == 5, "total_entries should be 5");
  Require(!report.first_timestamp.empty() &&
              report.first_timestamp == e1.timestamp_utc,
          "first_timestamp should match first entry timestamp");
  Require(!report.last_timestamp.empty() &&
              report.last_timestamp == e5.timestamp_utc,
          "last_timestamp should match last entry timestamp");
  Require(report.head_hash == e5.hash,
          "head_hash should match last entry hash");
  Require(IsHex64(report.head_hash),
          "head_hash should be a 64-character lowercase hex SHA-256 digest");
  Require(report.distinct_event_types == 3,
          "distinct_event_types should be 3");
  Require(report.event_type_counts.size() == 3,
          "event_type_counts map should contain 3 keys");
  Require(report.event_type_counts.at("profile.create") == 2,
          "profile.create count should be 2");
  Require(report.event_type_counts.at("proxy.bind") == 1,
          "proxy.bind count should be 1");
  Require(report.event_type_counts.at("snapshot.take") == 2,
          "snapshot.take count should be 2");

  const std::string expected_json =
      "{\"chain_valid\":true,\"total_entries\":5,\"first_timestamp\":\"" +
      e1.timestamp_utc + "\",\"last_timestamp\":\"" + e5.timestamp_utc +
      "\",\"head_hash\":\"" + e5.hash +
      "\",\"distinct_event_types\":3,\"event_type_counts\":{\"profile.create\":2,\"proxy.bind\":1,\"snapshot.take\":2}}";

  const std::string json = prismd::AuditVerifyReportToJson(report);
  Require(json == expected_json,
          "populated AuditVerifyReportToJson should match canonical output");
}

void TestAuditVerifyReportTamperedLedger() {
  ScopedTempDir tmp("tampered");
  prismd::AuditLedger ledger(tmp.path());

  const prismd::AuditEntry e1 =
      ledger.Append("profile.create", "initial profile");
  const prismd::AuditEntry e2 =
      ledger.Append("anchor.bind", "bound hardware anchor");
  const prismd::AuditEntry e3 =
      ledger.Append("profile.launch", "launched browser");
  Require(e1.seq == 1 && e2.seq == 2 && e3.seq == 3,
          "three entries should be appended before tampering");
  Require(prismd::BuildAuditVerifyReport(ledger).chain_valid,
          "untampered ledger should verify as valid");

  // Tamper with audit_ledger.log on disk by altering entry 2's detail text
  const std::filesystem::path log_path = tmp.path() / "audit_ledger.log";
  std::string content;
  {
    std::ifstream in(log_path, std::ios::in | std::ios::binary);
    Require(in.is_open(), "audit_ledger.log should exist on disk");
    std::ostringstream oss;
    oss << in.rdbuf();
    content = oss.str();
  }

  const std::string needle = "bound hardware anchor";
  const std::size_t pos = content.find(needle);
  Require(pos != std::string::npos,
          "expected entry detail should be present in audit_ledger.log");
  content.replace(pos, needle.size(), "TAMPERED hardware anchor");

  {
    std::ofstream out(log_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    Require(out.is_open(), "failed to open audit_ledger.log for tampering");
    out << content;
  }

  // Live ledger detects disk tampering via VerifyChain()
  const prismd::AuditVerifyReport live_report =
      prismd::BuildAuditVerifyReport(ledger);
  Require(!live_report.chain_valid,
          "tampered ledger file must produce chain_valid == false on live ledger");
  Require(live_report.total_entries == 3,
          "live tampered report should still reflect 3 entries");

  // Reloaded ledger from tampered file also reports chain_valid == false
  const prismd::AuditLedger reloaded(tmp.path());
  const prismd::AuditVerifyReport reloaded_report =
      prismd::BuildAuditVerifyReport(reloaded);
  Require(!reloaded_report.chain_valid,
          "reloaded tampered ledger must produce chain_valid == false");
  Require(reloaded_report.total_entries == 3,
          "reloaded tampered ledger should parse all 3 entries");
  Require(reloaded_report.distinct_event_types == 3,
          "reloaded tampered ledger should report 3 distinct event types");
  Require(reloaded_report.head_hash == e3.hash,
          "reloaded tampered ledger head_hash should match last entry hash");

  const std::string json = prismd::AuditVerifyReportToJson(reloaded_report);
  Require(json.find("\"chain_valid\":false") == 1,
          "tampered AuditVerifyReportToJson must serialize chain_valid as false");

  // Structurally malformed ledger file also reports chain_valid == false
  {
    std::ofstream out(log_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    Require(out.is_open(), "failed to open audit_ledger.log for corruption");
    out << "not-a-valid-tab-delimited-line\n";
  }
  const prismd::AuditLedger corrupted(tmp.path());
  const prismd::AuditVerifyReport corrupted_report =
      prismd::BuildAuditVerifyReport(corrupted);
  Require(!corrupted_report.chain_valid,
          "corrupted ledger file must produce chain_valid == false");
}

void TestAuditVerifyReportToJsonEscaping() {
  prismd::AuditVerifyReport custom;
  custom.chain_valid = false;
  custom.total_entries = 2;
  custom.first_timestamp = "2026-12-07T00:00:00Z";
  custom.last_timestamp = "2026-12-07T01:00:00Z";
  custom.head_hash = "deadbeef\"\\";
  custom.distinct_event_types = 1;

  std::string tricky_event = "evt\"\\name\b\f\n\r\t";
  tricky_event.push_back('\x03');
  custom.event_type_counts[tricky_event] = 2;

  const std::string json = prismd::AuditVerifyReportToJson(custom);
  Require(
      json ==
          R"({"chain_valid":false,"total_entries":2,"first_timestamp":"2026-12-07T00:00:00Z","last_timestamp":"2026-12-07T01:00:00Z","head_hash":"deadbeef\"\\","distinct_event_types":1,"event_type_counts":{"evt\"\\name\b\f\n\r\t\u0003":2}})",
      "AuditVerifyReportToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestAnchorMatrixEmptyInputs();
  TestAnchorMatrixGpuVendorClassification();
  TestAnchorMatrixBoundUnboundAndDeletedProfiles();
  TestAnchorMatrixDeterministicOsRowSorting();
  TestAnchorMatrixToJsonFormattingAndEscaping();

  TestAuditVerifyReportEmptyLedger();
  TestAuditVerifyReportPopulatedLedger();
  TestAuditVerifyReportTamperedLedger();
  TestAuditVerifyReportToJsonEscaping();

  std::cout << R"({"suite":"prismd_matrix_and_audit_verify","status":"PASS"})"
            << "\n";
  return 0;
}
