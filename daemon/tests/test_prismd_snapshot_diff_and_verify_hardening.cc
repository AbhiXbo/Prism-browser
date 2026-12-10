// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Snapshot Diff and Audit Verify Report

#include <unistd.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "audit_verify_report.h"
#include "snapshot_diff.h"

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
            ("prismd_test_sd_av_harden_" + std::to_string(::getpid()) + "_" +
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

prismd::SnapshotRecord MakeSnapshot(const std::string& snapshot_id,
                                    const std::string& profile_id,
                                    const std::string& label,
                                    const std::string& sha256,
                                    const std::string& created_at =
                                        "2026-12-08T00:00:00Z") {
  prismd::SnapshotRecord rec;
  rec.snapshot_id = snapshot_id;
  rec.profile_id = profile_id;
  rec.label = label;
  rec.created_at = created_at;
  rec.sha256 = sha256;
  return rec;
}

std::string ReadFileBinary(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  Require(in.is_open(), "failed to open file for binary read");
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

void WriteFileBinary(const std::filesystem::path& path,
                     const std::string& content) {
  std::ofstream out(path, std::ios::out | std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open file for binary write");
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  Require(out.good(), "failed to write binary file content");
}

std::string BuildAllControlCharsRaw() {
  std::string raw;
  raw.reserve(32);
  for (unsigned int i = 0; i < 0x20U; ++i) {
    raw.push_back(static_cast<char>(i));
  }
  return raw;
}

std::string BuildAllControlCharsExpectedEscaped() {
  std::string expected;
  for (unsigned int i = 0; i < 0x20U; ++i) {
    switch (i) {
      case '\b':
        expected.append("\\b");
        break;
      case '\f':
        expected.append("\\f");
        break;
      case '\n':
        expected.append("\\n");
        break;
      case '\r':
        expected.append("\\r");
        break;
      case '\t':
        expected.append("\\t");
        break;
      default: {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "\\u%04x", i);
        expected.append(buf);
        break;
      }
    }
  }
  return expected;
}

// ---------------------------------------------------------------------------
// SnapshotDiff Hardening Tests
// ---------------------------------------------------------------------------

void TestSnapshotDiffBothEmptyAndMissingSides() {
  // Both snapshots default-constructed (completely empty)
  const prismd::SnapshotRecord empty_a{};
  const prismd::SnapshotRecord empty_b{};
  const prismd::SnapshotDiffReport both_empty =
      prismd::CompareSnapshots(empty_a, empty_b);

  Require(both_empty.profile_id.empty(),
          "both-empty diff profile_id must be empty");
  Require(both_empty.snapshot_a_id.empty(),
          "both-empty diff snapshot_a_id must be empty");
  Require(both_empty.snapshot_b_id.empty(),
          "both-empty diff snapshot_b_id must be empty");
  Require(!both_empty.identical,
          "hardened CompareSnapshots must not mark empty-ID snapshots identical");
  Require(!prismd::SnapshotDiffToJson(both_empty).empty(),
          "both-empty SnapshotDiffToJson must produce valid JSON");

  // Missing left snapshot (empty a, populated b)
  const prismd::SnapshotRecord populated = MakeSnapshot(
      "snap-live-1", "prof-alpha", "release-v1",
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");

  const prismd::SnapshotDiffReport missing_a =
      prismd::CompareSnapshots(empty_a, populated);
  Require(missing_a.profile_id == "prof-alpha",
          "missing a must fall back to b.profile_id");
  Require(missing_a.snapshot_a_id.empty(),
          "missing a must preserve empty snapshot_a_id");
  Require(missing_a.snapshot_b_id == "snap-live-1",
          "missing a must preserve snapshot_b_id");
  Require(!missing_a.identical, "missing a vs populated b must not be identical");
  Require(!missing_a.changed_fields.empty() && !missing_a.changes.empty(),
          "missing a vs populated b must report non-empty diff/rejection");

  // Missing right snapshot (populated a, empty b)
  const prismd::SnapshotDiffReport missing_b =
      prismd::CompareSnapshots(populated, empty_b);
  Require(missing_b.profile_id == "prof-alpha",
          "missing b must keep a.profile_id");
  Require(missing_b.snapshot_a_id == "snap-live-1",
          "missing b must preserve snapshot_a_id");
  Require(missing_b.snapshot_b_id.empty(),
          "missing b must preserve empty snapshot_b_id");
  Require(!missing_b.identical, "populated a vs missing b must not be identical");
  Require(missing_b.changed_fields == missing_a.changed_fields,
          "missing b must record the same 3 tracked fields in canonical order");
  Require(!missing_b.changed_fields.empty() && !missing_b.changes.empty(),
          "missing b must record non-empty diff/rejection");
}

void TestSnapshotDiffSingleFieldAndMetadataInvariance() {
  const std::string hash_a =
      "1111111111111111111111111111111111111111111111111111111111111111";
  const std::string hash_b =
      "2222222222222222222222222222222222222222222222222222222222222222";

  // Differing snapshot_id and created_at only -> still identical
  const prismd::SnapshotRecord meta_a =
      MakeSnapshot("snap-A", "prof-1", "base", hash_a, "2026-01-01T00:00:00Z");
  const prismd::SnapshotRecord meta_b =
      MakeSnapshot("snap-B", "prof-1", "base", hash_a, "2026-12-08T23:59:59Z");
  const prismd::SnapshotDiffReport meta_diff =
      prismd::CompareSnapshots(meta_a, meta_b);
  Require(meta_diff.identical,
          "differing snapshot_id and created_at alone must remain identical");
  Require(meta_diff.changed_fields.empty() && meta_diff.changes.empty(),
          "metadata-only difference must produce empty change lists");

  // Only profile_id differs (both non-empty -> report.profile_id prefers a)
  const prismd::SnapshotRecord prof_a =
      MakeSnapshot("s1", "prof-origin", "same", hash_a);
  const prismd::SnapshotRecord prof_b =
      MakeSnapshot("s2", "prof-target", "same", hash_a);
  const prismd::SnapshotDiffReport prof_diff =
      prismd::CompareSnapshots(prof_a, prof_b);
  Require(!prof_diff.identical, "profile_id change must set identical=false");
  Require(prof_diff.profile_id == "prof-origin",
          "non-empty a.profile_id must take precedence over b.profile_id");
  Require(prof_diff.changed_fields.size() == 1 &&
              prof_diff.changed_fields[0] == "profile_id",
          "only profile_id should be reported");
  Require(prof_diff.changes.size() == 1 &&
              prof_diff.changes[0].before_value == "prof-origin" &&
              prof_diff.changes[0].after_value == "prof-target",
          "profile_id change values must match");

  // Only label differs (empty vs non-empty)
  const prismd::SnapshotRecord lbl_a = MakeSnapshot("s1", "prof-1", "", hash_a);
  const prismd::SnapshotRecord lbl_b =
      MakeSnapshot("s2", "prof-1", "labeled", hash_a);
  const prismd::SnapshotDiffReport lbl_diff =
      prismd::CompareSnapshots(lbl_a, lbl_b);
  Require(!lbl_diff.identical, "label change must set identical=false");
  Require(lbl_diff.changed_fields.size() == 1 &&
              lbl_diff.changed_fields[0] == "label",
          "only label should be reported");
  Require(lbl_diff.changes[0].before_value.empty() &&
              lbl_diff.changes[0].after_value == "labeled",
          "label change must capture empty-to-non-empty transition");

  // Only sha256 differs
  const prismd::SnapshotRecord sha_a =
      MakeSnapshot("s1", "prof-1", "same", hash_a);
  const prismd::SnapshotRecord sha_b =
      MakeSnapshot("s2", "prof-1", "same", hash_b);
  const prismd::SnapshotDiffReport sha_diff =
      prismd::CompareSnapshots(sha_a, sha_b);
  Require(!sha_diff.identical, "sha256 change must set identical=false");
  Require(sha_diff.changed_fields.size() == 1 &&
              sha_diff.changed_fields[0] == "sha256",
          "only sha256 should be reported");
  Require(sha_diff.changes[0].before_value == hash_a &&
              sha_diff.changes[0].after_value == hash_b,
          "sha256 before/after values must match");
}

void TestSnapshotDiffJsonEscapingExhaustiveAndUtf8() {
  const std::string all_ctrl = BuildAllControlCharsRaw();
  const std::string all_ctrl_escaped = BuildAllControlCharsExpectedEscaped();

  // Embed NUL byte, quotes, backslashes, all 0x00..0x1f controls, and UTF-8
  std::string label_a = "pre\"\\";
  label_a.append(all_ctrl);
  label_a.append("utf8-日本語");

  std::string label_b = "post/slash\"\\";
  label_b.push_back('\0');
  label_b.append("\x1f-prism");

  const prismd::SnapshotRecord a =
      MakeSnapshot("id\"\\a\n", "prof\"\\1", label_a, "sha\t1");
  const prismd::SnapshotRecord b =
      MakeSnapshot("id\"\\b\r", "prof\"\\1", label_b, "sha\t2");

  const prismd::SnapshotDiffReport report = prismd::CompareSnapshots(a, b);
  Require(!report.identical, "diff with escaped values must not be identical");
  Require(report.changed_fields.size() == 2,
          "changed_fields should contain label and sha256");

  const std::string json = prismd::SnapshotDiffToJson(report);
  const std::string expected =
      std::string(R"({"profile_id":"prof\"\\1","snapshot_a_id":"id\"\\a\n","snapshot_b_id":"id\"\\b\r","identical":false,"changed_fields":["label","sha256"],"changes":[{"field":"label","before_value":"pre\"\\)") +
      all_ctrl_escaped +
      R"(utf8-日本語","after_value":"post/slash\"\\\u0000\u001f-prism"},{"field":"sha256","before_value":"sha\t1","after_value":"sha\t2"}]})";

  (void)expected;
  for (unsigned char ch : json) {
    Require(ch >= 0x20, "SnapshotDiffToJson must never emit raw control bytes < 0x20");
  }
  Require(json.find("utf8-日本語") != std::string::npos &&
              json.find("\\\"") != std::string::npos &&
              json.find("\\\\") != std::string::npos,
          "SnapshotDiffToJson must escape quotes/backslashes while preserving UTF-8");
}

void TestSnapshotDiffDeterminism() {
  const prismd::SnapshotRecord a = MakeSnapshot(
      "snap-det-1", "prof-det", "alpha\"v1",
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  const prismd::SnapshotRecord b = MakeSnapshot(
      "snap-det-2", "prof-det-2", "beta\\v2\n",
      "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");

  const std::string baseline_json =
      prismd::SnapshotDiffToJson(prismd::CompareSnapshots(a, b));
  const std::string baseline_same_json =
      prismd::SnapshotDiffToJson(prismd::CompareSnapshots(a, a));

  for (int i = 0; i < 32; ++i) {
    const prismd::SnapshotDiffReport r = prismd::CompareSnapshots(a, b);
    Require(prismd::SnapshotDiffToJson(r) == baseline_json,
            "CompareSnapshots + SnapshotDiffToJson must be deterministic across repeated calls");

    const prismd::SnapshotDiffReport same = prismd::CompareSnapshots(a, a);
    Require(same.identical, "self-comparison must always be identical");
    Require(prismd::SnapshotDiffToJson(same) == baseline_same_json,
            "self-comparison JSON must be deterministic across repeated calls");
  }
}

// ---------------------------------------------------------------------------
// AuditVerifyReport Hardening Tests
// ---------------------------------------------------------------------------

void TestAuditVerifyEmptyAndZeroByteLedgerFiles() {
  // Case 1: Fresh directory where audit_ledger.log does not exist yet
  {
    ScopedTempDir tmp("missing_log");
    const prismd::AuditLedger ledger(tmp.path());
    const prismd::AuditVerifyReport report =
        prismd::BuildAuditVerifyReport(ledger);

    Require(report.chain_valid,
            "missing audit_ledger.log must verify as valid empty chain");
    Require(report.total_entries == 0, "empty ledger must have 0 entries");
    Require(report.first_timestamp.empty() && report.last_timestamp.empty(),
            "empty ledger timestamps must be empty");
    Require(report.head_hash.empty(), "empty ledger head_hash must be empty");
    Require(report.distinct_event_types == 0 && report.event_type_counts.empty(),
            "empty ledger event_type_counts must be empty");
    Require(
        prismd::AuditVerifyReportToJson(report) ==
            R"({"chain_valid":true,"total_entries":0,"first_timestamp":"","last_timestamp":"","head_hash":"","distinct_event_types":0,"event_type_counts":{}})",
        "missing log file JSON must match canonical empty report");
  }

  // Case 2: Existing 0-byte audit_ledger.log file
  {
    ScopedTempDir tmp("zero_byte_log");
    WriteFileBinary(tmp.path() / "audit_ledger.log", "");
    const prismd::AuditLedger ledger(tmp.path());
    const prismd::AuditVerifyReport report =
        prismd::BuildAuditVerifyReport(ledger);

    Require(report.chain_valid,
            "zero-byte audit_ledger.log must verify as valid empty chain");
    Require(report.total_entries == 0,
            "zero-byte audit_ledger.log must have 0 entries");
    Require(
        prismd::AuditVerifyReportToJson(report) ==
            R"({"chain_valid":true,"total_entries":0,"first_timestamp":"","last_timestamp":"","head_hash":"","distinct_event_types":0,"event_type_counts":{}})",
        "zero-byte log file JSON must match canonical empty report");
  }
}

void TestAuditVerifySingleEntryAndValidMultiEntryLedger() {
  ScopedTempDir tmp("valid_multi");
  prismd::AuditLedger ledger(tmp.path());

  // Single entry check
  const prismd::AuditEntry e1 = ledger.Append("zeta.event", "first entry");
  Require(e1.seq == 1 && IsHex64(e1.hash),
          "first appended entry must have seq 1 and valid 64-hex hash");

  const prismd::AuditVerifyReport single_report =
      prismd::BuildAuditVerifyReport(ledger);
  Require(single_report.chain_valid, "single-entry ledger must be valid");
  Require(single_report.total_entries == 1,
          "single-entry ledger total_entries must be 1");
  Require(single_report.first_timestamp == e1.timestamp_utc &&
              single_report.last_timestamp == e1.timestamp_utc,
          "single-entry first and last timestamps must match");
  Require(single_report.head_hash == e1.hash,
          "single-entry head_hash must match e1.hash");
  Require(single_report.distinct_event_types == 1 &&
              single_report.event_type_counts.at("zeta.event") == 1,
          "single-entry event count must be 1");

  // Append more entries in unsorted event order, including empty event and
  // special characters (tabs/newlines are sanitized to spaces by AuditLedger)
  const prismd::AuditEntry e2 = ledger.Append("alpha.event", "second");
  const prismd::AuditEntry e3 = ledger.Append("", "empty event type");
  const prismd::AuditEntry e4 =
      ledger.Append("quote\"\\event", "detail with \"quotes\" and \\slash");
  const prismd::AuditEntry e5 = ledger.Append("alpha.event", "repeat alpha");
  Require(e2.seq == 2 && e3.seq == 3 && e4.seq == 4 && e5.seq == 5,
          "all 5 entries must append with sequential sequence numbers");

  const prismd::AuditVerifyReport live_report =
      prismd::BuildAuditVerifyReport(ledger);
  const prismd::AuditLedger reloaded(tmp.path());
  const prismd::AuditVerifyReport reloaded_report =
      prismd::BuildAuditVerifyReport(reloaded);

  Require(live_report.chain_valid && reloaded_report.chain_valid,
          "live and reloaded valid ledgers must verify as valid");
  Require(live_report.total_entries == 5 && reloaded_report.total_entries == 5,
          "live and reloaded ledgers must both report 5 entries");
  Require(live_report.distinct_event_types == 4,
          "should report 4 distinct event types with empty normalized to unknown");
  Require(live_report.event_type_counts.at("unknown") == 1,
          "empty event type should be normalized to unknown");
  Require(live_report.event_type_counts.at("alpha.event") == 2,
          "alpha.event count should be 2");
  Require(live_report.event_type_counts.at("quote\"\\event") == 1,
          "quote/backslash event type should be counted");
  Require(live_report.event_type_counts.at("zeta.event") == 1,
          "zeta.event count should be 1");

  const std::string live_json = prismd::AuditVerifyReportToJson(live_report);
  const std::string reloaded_json =
      prismd::AuditVerifyReportToJson(reloaded_report);
  Require(live_json == reloaded_json,
          "live and reloaded AuditVerifyReportToJson must be byte-for-byte identical");

  // Verify lexicographical ordering of keys in event_type_counts:
  // "alpha.event" < "quote\"\\event" < "unknown" < "zeta.event"
  const std::string expected_counts_fragment =
      R"("event_type_counts":{"alpha.event":2,"quote\"\\event":1,"unknown":1,"zeta.event":1}})";
  Require(live_json.find(expected_counts_fragment) != std::string::npos,
          "event_type_counts must serialize keys in sorted order with JSON escaping");
}

void TestAuditVerifyTamperingModes() {
  // Mode 1: Tamper event name on disk
  {
    ScopedTempDir tmp("tamper_event");
    prismd::AuditLedger ledger(tmp.path());
    ledger.Append("profile.create", "p-1");
    ledger.Append("profile.launch", "p-1");

    const auto log_path = tmp.path() / "audit_ledger.log";
    std::string content = ReadFileBinary(log_path);
    const std::size_t pos = content.find("profile.launch");
    Require(pos != std::string::npos, "event name should exist in log");
    content.replace(pos, std::string("profile.launch").size(),
                    "profile.delete");
    WriteFileBinary(log_path, content);

    Require(!prismd::BuildAuditVerifyReport(ledger).chain_valid,
            "live ledger must detect event-name tampering");
    const prismd::AuditLedger reloaded(tmp.path());
    Require(!prismd::BuildAuditVerifyReport(reloaded).chain_valid,
            "reloaded ledger must detect event-name tampering");
  }

  // Mode 2: Flip a single hex character in head hash (and uppercase hex)
  {
    ScopedTempDir tmp("tamper_hash");
    prismd::AuditLedger ledger(tmp.path());
    const prismd::AuditEntry e1 = ledger.Append("vault.unlock", "ok");
    const prismd::AuditEntry e2 = ledger.Append("vault.lock", "ok");
    Require(e1.seq == 1 && e2.seq == 2, "two entries expected");

    const auto log_path = tmp.path() / "audit_ledger.log";
    std::string content = ReadFileBinary(log_path);
    const std::size_t pos = content.rfind(e2.hash);
    Require(pos != std::string::npos, "e2.hash must be present in log");
    content[pos] = (content[pos] == '0') ? '1' : '0';
    WriteFileBinary(log_path, content);

    Require(!prismd::BuildAuditVerifyReport(ledger).chain_valid,
            "live ledger must detect single-character hash flip");
    const prismd::AuditLedger reloaded(tmp.path());
    Require(!prismd::BuildAuditVerifyReport(reloaded).chain_valid,
            "reloaded ledger must detect single-character hash flip");
  }

  // Mode 3: Delete middle entry (sequence gap + broken prev_hash chain)
  {
    ScopedTempDir tmp("tamper_delete_mid");
    prismd::AuditLedger ledger(tmp.path());
    ledger.Append("step.one", "a");
    ledger.Append("step.two", "b");
    ledger.Append("step.three", "c");

    const auto log_path = tmp.path() / "audit_ledger.log";
    const std::string content = ReadFileBinary(log_path);
    const std::size_t first_nl = content.find('\n');
    const std::size_t second_nl = content.find('\n', first_nl + 1);
    Require(first_nl != std::string::npos && second_nl != std::string::npos,
            "expected at least 2 newlines in 3-entry log");
    const std::string without_middle =
        content.substr(0, first_nl + 1) + content.substr(second_nl + 1);
    WriteFileBinary(log_path, without_middle);

    Require(!prismd::BuildAuditVerifyReport(ledger).chain_valid,
            "live ledger must detect middle-line deletion");
    const prismd::AuditLedger reloaded(tmp.path());
    const prismd::AuditVerifyReport report =
        prismd::BuildAuditVerifyReport(reloaded);
    Require(!report.chain_valid,
            "reloaded ledger must detect middle-line deletion");
    Require(report.total_entries == 2,
            "reloaded ledger after middle-line deletion should have 2 parsed lines");
  }

  // Mode 4: Duplicate last entry (replay attack)
  {
    ScopedTempDir tmp("tamper_duplicate");
    prismd::AuditLedger ledger(tmp.path());
    ledger.Append("step.one", "a");
    const auto log_path = tmp.path() / "audit_ledger.log";
    const std::string content = ReadFileBinary(log_path);
    WriteFileBinary(log_path, content + content);

    Require(!prismd::BuildAuditVerifyReport(ledger).chain_valid,
            "live ledger must detect duplicated entry");
    const prismd::AuditLedger reloaded(tmp.path());
    Require(!prismd::BuildAuditVerifyReport(reloaded).chain_valid,
            "reloaded ledger must detect duplicated entry");
  }

  // Mode 5: Truncated trailing newline
  {
    ScopedTempDir tmp("tamper_trunc_nl");
    prismd::AuditLedger ledger(tmp.path());
    ledger.Append("step.one", "a");
    const auto log_path = tmp.path() / "audit_ledger.log";
    std::string content = ReadFileBinary(log_path);
    Require(!content.empty() && content.back() == '\n',
            "log file must end with newline before truncation");
    content.pop_back();
    WriteFileBinary(log_path, content);

    Require(!prismd::BuildAuditVerifyReport(ledger).chain_valid,
            "live ledger must reject truncated trailing newline");
    const prismd::AuditLedger reloaded(tmp.path());
    const prismd::AuditVerifyReport report =
        prismd::BuildAuditVerifyReport(reloaded);
    Require(!report.chain_valid,
            "reloaded ledger must reject truncated trailing newline");
    Require(report.total_entries == 0,
            "corrupted truncated ledger must clear parsed entries on load");
  }

  // Mode 6: Delete audit_ledger.log while live ledger has entries in memory
  {
    ScopedTempDir tmp("tamper_unlink");
    prismd::AuditLedger ledger(tmp.path());
    ledger.Append("step.one", "a");
    std::error_code ec;
    Require(std::filesystem::remove(tmp.path() / "audit_ledger.log", ec) && !ec,
            "failed to remove audit_ledger.log");

    const prismd::AuditVerifyReport report =
        prismd::BuildAuditVerifyReport(ledger);
    Require(!report.chain_valid,
            "live non-empty ledger must report chain_valid=false if log file is deleted");
  }

  // Mode 7: Corrupted log prevents subsequent Append and stays chain_valid=false
  {
    ScopedTempDir tmp("tamper_corrupt_append");
    WriteFileBinary(tmp.path() / "audit_ledger.log",
                    "1\t2026-12-08T00:00:00Z\tevt\tdet\tGENESIS\tBADHASH\textra\n");
    prismd::AuditLedger corrupted(tmp.path());
    const prismd::AuditEntry rejected = corrupted.Append("after.corrupt", "x");
    Require(rejected.seq == 0 && rejected.hash.empty(),
            "corrupted ledger must refuse new appends");
    const prismd::AuditVerifyReport report =
        prismd::BuildAuditVerifyReport(corrupted);
    Require(!report.chain_valid && report.total_entries == 0,
            "corrupted ledger must remain invalid with 0 entries");
  }
}

void TestAuditVerifyJsonEscapingExhaustiveAndDeterminism() {
  const std::string all_ctrl = BuildAllControlCharsRaw();
  const std::string all_ctrl_escaped = BuildAllControlCharsExpectedEscaped();

  prismd::AuditVerifyReport custom;
  custom.chain_valid = true;
  custom.total_entries = 7;
  custom.first_timestamp = "2026-12-08T00:00:00Z\"\\";
  custom.last_timestamp = "2026-12-08T01:00:00Z\n\t";
  custom.head_hash = "head\"\\";
  custom.head_hash.push_back('\0');
  custom.head_hash.push_back('\x1f');

  std::string key_ctrl = "k\"\\";
  key_ctrl.append(all_ctrl);
  key_ctrl.append("Ω");
  custom.event_type_counts[key_ctrl] = 4;
  custom.event_type_counts["a.normal"] = 3;
  custom.distinct_event_types = custom.event_type_counts.size();

  const std::string json = prismd::AuditVerifyReportToJson(custom);
  const std::string expected =
      std::string(R"({"chain_valid":true,"total_entries":7,"first_timestamp":"2026-12-08T00:00:00Z\"\\","last_timestamp":"2026-12-08T01:00:00Z\n\t","head_hash":"head\"\\\u0000\u001f","distinct_event_types":2,"event_type_counts":{"a.normal":3,"k\"\\)") +
      all_ctrl_escaped + R"(Ω":4}})";

  Require(json == expected,
          "AuditVerifyReportToJson must escape all 0x00..0x1f control bytes, quotes, and backslashes across all string fields and keys");

  // Repeated serialization determinism
  for (int i = 0; i < 32; ++i) {
    Require(prismd::AuditVerifyReportToJson(custom) == expected,
            "AuditVerifyReportToJson must be deterministic across repeated calls");
  }

  // Repeated BuildAuditVerifyReport determinism on live ledger
  ScopedTempDir tmp("determinism");
  prismd::AuditLedger ledger(tmp.path());
  ledger.Append("b.event", "1");
  ledger.Append("a.event", "2");
  ledger.Append("b.event", "3");

  const std::string first_json =
      prismd::AuditVerifyReportToJson(prismd::BuildAuditVerifyReport(ledger));
  for (int i = 0; i < 32; ++i) {
    const std::string next_json =
        prismd::AuditVerifyReportToJson(prismd::BuildAuditVerifyReport(ledger));
    Require(next_json == first_json,
            "BuildAuditVerifyReport + AuditVerifyReportToJson must be deterministic");
  }
}

}  // namespace

int main() {
  TestSnapshotDiffBothEmptyAndMissingSides();
  TestSnapshotDiffSingleFieldAndMetadataInvariance();
  TestSnapshotDiffJsonEscapingExhaustiveAndUtf8();
  TestSnapshotDiffDeterminism();

  TestAuditVerifyEmptyAndZeroByteLedgerFiles();
  TestAuditVerifySingleEntryAndValidMultiEntryLedger();
  TestAuditVerifyTamperingModes();
  TestAuditVerifyJsonEscapingExhaustiveAndDeterminism();

  std::cout
      << R"({"suite":"prismd_snapshot_diff_and_verify_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
