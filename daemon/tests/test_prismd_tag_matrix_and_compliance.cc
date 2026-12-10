// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Profile Tag Usage Matrix Aggregator and Fleet
// Compliance Evaluator

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "fleet_compliance.h"
#include "tag_matrix.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_tag_matrix_compliance_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id,
                                  bool deleted = false,
                                  const std::string& engine_flavor = "chromium") {
  prismd::ProfileRecord rec;
  rec.id = id;
  rec.name = name;
  rec.anchor_id = anchor_id;
  rec.engine_flavor = engine_flavor;
  rec.created_at = "2026-12-07T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::AnchorSummary MakeAnchor(const std::string& anchor_id,
                                 const std::string& os_family = "windows",
                                 const std::string& gpu_renderer =
                                     "NVIDIA GeForce RTX 4080",
                                 const std::string& timezone = "UTC") {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = timezone;
  return anchor;
}

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 std::uint16_t local_port = 18080) {
  prismd::ProxyRelayInfo relay;
  relay.profile_id = profile_id;
  relay.local_host = "127.0.0.1";
  relay.local_port = local_port;
  relay.upstream_scheme = "socks5";
  relay.upstream_host = "proxy.example.net";
  relay.upstream_port = 1080;
  relay.authenticated = true;
  return relay;
}

// Returns by value: GCC 13/14's -Wdangling-reference heuristic flags a
// reference return here as possibly bound to the temporary `id` argument.
// The item is tiny (id + bool + detail), so copying is free in practice.
prismd::ComplianceCheckItem FindCheck(
    const prismd::FleetComplianceReport& report, const std::string& id) {
  for (const auto& check : report.checks) {
    if (check.id == id) {
      return check;
    }
  }
  std::cerr << "FAIL: expected compliance check not found: " << id << "\n";
  std::exit(1);
}

void TestTagMatrixEmptyProfiles() {
  ScopedTempDir temp_dir("empty");
  prismd::ProfileMetaStore meta_store(temp_dir.path);
  meta_store.SetMeta("orphan-id", "OrphanGroup", "unused", "no profile record");

  const prismd::TagUsageMatrix matrix =
      prismd::BuildTagUsageMatrix({}, meta_store);

  Require(matrix.total_active_profiles == 0,
          "empty total_active_profiles should be 0");
  Require(matrix.tagged_profiles == 0, "empty tagged_profiles should be 0");
  Require(matrix.untagged_profiles == 0, "empty untagged_profiles should be 0");
  Require(matrix.group_count == 0, "empty group_count should be 0");
  Require(matrix.tag_count == 0, "empty tag_count should be 0");
  Require(matrix.by_group.empty(), "empty by_group should be empty");
  Require(matrix.by_tag.empty(), "empty by_tag should be empty");

  Require(
      prismd::TagUsageMatrixToJson(matrix) ==
          R"({"total_active_profiles":0,"tagged_profiles":0,"untagged_profiles":0,"group_count":0,"tag_count":0,"by_group":{},"by_tag":{}})",
      "empty TagUsageMatrixToJson should match canonical JSON");
}

void TestTagMatrixTrimmingDedupUntaggedAndDeletedExclusion() {
  ScopedTempDir temp_dir("matrix");
  prismd::ProfileMetaStore meta_store(temp_dir.path);

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p1", "Alpha", "anc-1", false),
      MakeProfile("p2", "Beta", "anc-1", false),
      MakeProfile("p3", "Gamma", "anc-1", false),
      MakeProfile("p4", "Delta", "anc-1", false),
      MakeProfile("p5", "Epsilon", "anc-1", false),
      MakeProfile("p-del-1", "DeletedTagged", "anc-1", true),
      MakeProfile("p-del-2", "DeletedNoMeta", "anc-1", true),
  };

  // p1: surrounding whitespace on group & CSV tags, duplicate tags, empty slots
  meta_store.SetMeta("p1", "  CoreQA \t ",
                     "  smoke , nightly\t, smoke , ,  nightly , regression  ",
                     "primary QA");
  // p2: shares group CoreQA and tag smoke; adds tag canary
  meta_store.SetMeta("p2", "CoreQA", "smoke,canary,canary", "secondary QA");
  // p3: valid group after trimming, but whitespace/comma-only tags -> untagged
  meta_store.SetMeta("p3", "\tOps ", " , \t ,  ", "group without tags");
  // p4: whitespace-only group, valid tag -> tagged, no group counted
  meta_store.SetMeta("p4", "   \t ", "  canary ", "tag without group");
  // p5: intentionally has no entry in meta_store -> untagged
  // p-del-1: deleted profile with metadata -> must be excluded entirely
  meta_store.SetMeta("p-del-1", "GhostGroup", "ghost,smoke", "deleted");

  const prismd::TagUsageMatrix matrix =
      prismd::BuildTagUsageMatrix(profiles, meta_store);

  Require(matrix.total_active_profiles == 5,
          "total_active_profiles should exclude deleted profiles (expected 5)");
  Require(matrix.tagged_profiles == 3,
          "tagged_profiles should count p1, p2, p4 (expected 3)");
  Require(matrix.untagged_profiles == 2,
          "untagged_profiles should count p3 and p5 (expected 2)");
  Require(matrix.group_count == 2,
          "group_count should be 2 (CoreQA, Ops; GhostGroup excluded)");
  Require(matrix.tag_count == 4,
          "tag_count should be 4 (canary, nightly, regression, smoke)");

  Require(matrix.by_group.size() == 2, "by_group should contain 2 entries");
  Require(matrix.by_group.at("CoreQA") == 2, "CoreQA count should be 2");
  Require(matrix.by_group.at("Ops") == 1, "Ops count should be 1");
  Require(!matrix.by_group.contains("GhostGroup"),
          "deleted profile group must not appear in by_group");

  Require(matrix.by_tag.size() == 4, "by_tag should contain 4 entries");
  Require(matrix.by_tag.at("canary") == 2,
          "canary count should be 2 (deduplicated per profile)");
  Require(matrix.by_tag.at("nightly") == 1,
          "nightly count should be 1 (deduplicated per profile)");
  Require(matrix.by_tag.at("regression") == 1, "regression count should be 1");
  Require(matrix.by_tag.at("smoke") == 2,
          "smoke count should be 2 (deleted profile excluded, p1 deduplicated)");
  Require(!matrix.by_tag.contains("ghost"),
          "deleted profile tag must not appear in by_tag");

  Require(
      prismd::TagUsageMatrixToJson(matrix) ==
          R"({"total_active_profiles":5,"tagged_profiles":3,"untagged_profiles":2,"group_count":2,"tag_count":4,"by_group":{"CoreQA":2,"Ops":1},"by_tag":{"canary":2,"nightly":1,"regression":1,"smoke":2}})",
      "TagUsageMatrixToJson should emit canonical sorted JSON");
}

void TestTagMatrixToJsonEscaping() {
  prismd::TagUsageMatrix custom{};
  custom.total_active_profiles = 1;
  custom.tagged_profiles = 1;
  custom.untagged_profiles = 0;
  custom.group_count = 1;
  custom.tag_count = 1;

  std::string weird_group = "grp\"\\\b\f\n\r\t";
  weird_group.push_back('\x01');
  std::string weird_tag = "tag\"\\";
  weird_tag.push_back('\x1f');

  custom.by_group[weird_group] = 1;
  custom.by_tag[weird_tag] = 2;

  Require(
      prismd::TagUsageMatrixToJson(custom) ==
          R"({"total_active_profiles":1,"tagged_profiles":1,"untagged_profiles":0,"group_count":1,"tag_count":1,"by_group":{"grp\"\\\b\f\n\r\t\u0001":1},"by_tag":{"tag\"\\\u001f":2}})",
      "TagUsageMatrixToJson must escape quotes, backslashes, and control chars");
}

void TestFleetComplianceAllPassing() {
  // Empty fleet with valid audit chain is compliant
  {
    const prismd::FleetComplianceReport empty_report =
        prismd::EvaluateFleetCompliance({}, {}, {}, true);
    Require(empty_report.compliant, "empty fleet should be compliant");
    Require(empty_report.total_checks == 4, "total_checks should be 4");
    Require(empty_report.passed_checks == 4, "passed_checks should be 4");
    Require(empty_report.failed_checks == 0, "failed_checks should be 0");
    Require(empty_report.checks.size() == 4, "checks size should be 4");
  }

  // Populated compliant fleet (deleted profile with missing anchor and
  // duplicate name must be ignored by active-profile checks)
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p1", "Vault Alpha", "anc-win-01", false),
      MakeProfile("p2", "Vault Beta", "anc-mac-01", false),
      MakeProfile("p-del", "Vault Alpha", "anc-missing", true),
  };
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-01", "windows", "NVIDIA GeForce RTX 4080"),
      MakeAnchor("anc-mac-01", "macos", "Apple M3 Max"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p1", 18081),
      MakeRelay("p2", 18082),
  };

  const prismd::FleetComplianceReport report =
      prismd::EvaluateFleetCompliance(profiles, anchors, relays, true);

  Require(report.compliant, "healthy fleet should be compliant");
  Require(report.total_checks == 4, "total_checks should be 4");
  Require(report.passed_checks == 4, "passed_checks should be 4");
  Require(report.failed_checks == 0, "failed_checks should be 0");
  Require(report.checks.size() == 4, "checks should have 4 items");

  const auto& c1 = FindCheck(report, "AUDIT_CHAIN_INTACT");
  Require(c1.passed && c1.detail == "Audit log hash chain verified intact.",
          "AUDIT_CHAIN_INTACT should pass");

  const auto& c2 = FindCheck(report, "ALL_PROFILES_ANCHORED");
  Require(
      c2.passed &&
          c2.detail ==
              "All 2 active profile(s) reference valid hardware anchors.",
      "ALL_PROFILES_ANCHORED should pass");

  const auto& c3 = FindCheck(report, "ZERO_ORPHANED_RELAYS");
  Require(
      c3.passed &&
          c3.detail == "All 2 proxy relay(s) reference active profiles.",
      "ZERO_ORPHANED_RELAYS should pass");

  const auto& c4 = FindCheck(report, "ZERO_DUPLICATE_NAMES");
  Require(
      c4.passed &&
          c4.detail == "All 2 active profile(s) have unique names.",
      "ZERO_DUPLICATE_NAMES should pass");

  Require(
      prismd::FleetComplianceToJson(report) ==
          R"({"compliant":true,"total_checks":4,"passed_checks":4,"failed_checks":0,"checks":[{"id":"AUDIT_CHAIN_INTACT","passed":true,"detail":"Audit log hash chain verified intact."},{"id":"ALL_PROFILES_ANCHORED","passed":true,"detail":"All 2 active profile(s) reference valid hardware anchors."},{"id":"ZERO_ORPHANED_RELAYS","passed":true,"detail":"All 2 proxy relay(s) reference active profiles."},{"id":"ZERO_DUPLICATE_NAMES","passed":true,"detail":"All 2 active profile(s) have unique names."}]})",
      "compliant FleetComplianceToJson should match canonical JSON");
}

void TestFleetComplianceIndividualFailures() {
  const std::vector<prismd::ProfileRecord> base_profiles = {
      MakeProfile("p1", "Vault Alpha", "anc-1", false),
      MakeProfile("p2", "Vault Beta", "anc-2", false),
  };
  const std::vector<prismd::AnchorSummary> base_anchors = {
      MakeAnchor("anc-1"),
      MakeAnchor("anc-2"),
  };
  const std::vector<prismd::ProxyRelayInfo> base_relays = {
      MakeRelay("p1", 18081),
      MakeRelay("p2", 18082),
  };

  // 1. Only AUDIT_CHAIN_INTACT fails
  {
    const prismd::FleetComplianceReport r = prismd::EvaluateFleetCompliance(
        base_profiles, base_anchors, base_relays, false);
    Require(!r.compliant, "broken audit chain must make fleet non-compliant");
    Require(r.total_checks == 4 && r.passed_checks == 3 && r.failed_checks == 1,
            "exactly 1 check should fail for broken audit chain");
    const auto& c = FindCheck(r, "AUDIT_CHAIN_INTACT");
    Require(!c.passed &&
                c.detail == "Audit log hash chain integrity check failed.",
            "AUDIT_CHAIN_INTACT should fail with expected detail");
    Require(FindCheck(r, "ALL_PROFILES_ANCHORED").passed,
            "ALL_PROFILES_ANCHORED should still pass");
    Require(FindCheck(r, "ZERO_ORPHANED_RELAYS").passed,
            "ZERO_ORPHANED_RELAYS should still pass");
    Require(FindCheck(r, "ZERO_DUPLICATE_NAMES").passed,
            "ZERO_DUPLICATE_NAMES should still pass");
  }

  // 2. Only ALL_PROFILES_ANCHORED fails (missing anchor_id & empty anchor_id)
  {
    const std::vector<prismd::ProfileRecord> unanchored = {
        MakeProfile("p1", "Vault Alpha", "anc-1", false),
        MakeProfile("p2", "Vault Beta", "anc-unknown", false),
    };
    const prismd::FleetComplianceReport r = prismd::EvaluateFleetCompliance(
        unanchored, base_anchors, base_relays, true);
    Require(!r.compliant, "unanchored profile must make fleet non-compliant");
    Require(r.total_checks == 4 && r.passed_checks == 3 && r.failed_checks == 1,
            "exactly 1 check should fail for unanchored profile");
    const auto& c = FindCheck(r, "ALL_PROFILES_ANCHORED");
    Require(!c.passed &&
                c.detail ==
                    "1 of 2 active profile(s) missing a valid hardware anchor.",
            "ALL_PROFILES_ANCHORED should fail with expected detail");
    Require(FindCheck(r, "AUDIT_CHAIN_INTACT").passed,
            "AUDIT_CHAIN_INTACT should still pass");
    Require(FindCheck(r, "ZERO_ORPHANED_RELAYS").passed,
            "ZERO_ORPHANED_RELAYS should still pass");
    Require(FindCheck(r, "ZERO_DUPLICATE_NAMES").passed,
            "ZERO_DUPLICATE_NAMES should still pass");
  }
  {
    // Empty anchor_id must fail even if an AnchorSummary has empty anchor_id
    const std::vector<prismd::ProfileRecord> empty_anchor_profiles = {
        MakeProfile("p1", "Vault Alpha", "", false),
    };
    const std::vector<prismd::AnchorSummary> empty_id_anchors = {
        MakeAnchor(""),
    };
    const prismd::FleetComplianceReport r = prismd::EvaluateFleetCompliance(
        empty_anchor_profiles, empty_id_anchors, {}, true);
    Require(!r.compliant && !FindCheck(r, "ALL_PROFILES_ANCHORED").passed,
            "empty anchor_id must never count as a valid hardware anchor");
  }

  // 3. Only ZERO_ORPHANED_RELAYS fails (missing profile & deleted profile)
  {
    const std::vector<prismd::ProfileRecord> profiles_with_deleted = {
        MakeProfile("p1", "Vault Alpha", "anc-1", false),
        MakeProfile("p-del", "Archived", "anc-2", true),
    };
    const std::vector<prismd::ProxyRelayInfo> relays_with_orphans = {
        MakeRelay("p1", 18081),
        MakeRelay("p-del", 18082),
        MakeRelay("p-missing", 18083),
    };
    const prismd::FleetComplianceReport r = prismd::EvaluateFleetCompliance(
        profiles_with_deleted, base_anchors, relays_with_orphans, true);
    Require(!r.compliant, "orphaned relays must make fleet non-compliant");
    Require(r.total_checks == 4 && r.passed_checks == 3 && r.failed_checks == 1,
            "exactly 1 check should fail for orphaned relays");
    const auto& c = FindCheck(r, "ZERO_ORPHANED_RELAYS");
    Require(!c.passed &&
                c.detail ==
                    "2 of 3 proxy relay(s) reference missing or deleted profiles.",
            "ZERO_ORPHANED_RELAYS should fail with expected detail");
    Require(FindCheck(r, "AUDIT_CHAIN_INTACT").passed,
            "AUDIT_CHAIN_INTACT should still pass");
    Require(FindCheck(r, "ALL_PROFILES_ANCHORED").passed,
            "ALL_PROFILES_ANCHORED should still pass");
    Require(FindCheck(r, "ZERO_DUPLICATE_NAMES").passed,
            "ZERO_DUPLICATE_NAMES should still pass");
  }
  {
    // Empty relay profile_id must be treated as orphaned even if an active
    // profile has empty id
    const std::vector<prismd::ProfileRecord> empty_id_profiles = {
        MakeProfile("", "Nameless", "anc-1", false),
    };
    const std::vector<prismd::ProxyRelayInfo> empty_id_relays = {
        MakeRelay("", 18084),
    };
    const prismd::FleetComplianceReport r = prismd::EvaluateFleetCompliance(
        empty_id_profiles, base_anchors, empty_id_relays, true);
    Require(!r.compliant && !FindCheck(r, "ZERO_ORPHANED_RELAYS").passed,
            "empty relay profile_id must be flagged as orphaned");
  }

  // 4. Only ZERO_DUPLICATE_NAMES fails
  {
    const std::vector<prismd::ProfileRecord> dup_profiles = {
        MakeProfile("p1", "SharedName", "anc-1", false),
        MakeProfile("p2", "SharedName", "anc-2", false),
        MakeProfile("p3", "UniqueName", "anc-1", false),
    };
    const prismd::FleetComplianceReport r = prismd::EvaluateFleetCompliance(
        dup_profiles, base_anchors, base_relays, true);
    Require(!r.compliant, "duplicate names must make fleet non-compliant");
    Require(r.total_checks == 4 && r.passed_checks == 3 && r.failed_checks == 1,
            "exactly 1 check should fail for duplicate names");
    const auto& c = FindCheck(r, "ZERO_DUPLICATE_NAMES");
    Require(!c.passed &&
                c.detail ==
                    "1 duplicate profile name(s) detected across active profiles.",
            "ZERO_DUPLICATE_NAMES should fail with expected detail");
    Require(FindCheck(r, "AUDIT_CHAIN_INTACT").passed,
            "AUDIT_CHAIN_INTACT should still pass");
    Require(FindCheck(r, "ALL_PROFILES_ANCHORED").passed,
            "ALL_PROFILES_ANCHORED should still pass");
    Require(FindCheck(r, "ZERO_ORPHANED_RELAYS").passed,
            "ZERO_ORPHANED_RELAYS should still pass");
  }
}

void TestFleetComplianceAllFailingAndJsonEscaping() {
  // All 4 invariants failing simultaneously
  const std::vector<prismd::ProfileRecord> bad_profiles = {
      MakeProfile("p1", "Dup", "anc-missing", false),
      MakeProfile("p2", "Dup", "", false),
  };
  const std::vector<prismd::ProxyRelayInfo> bad_relays = {
      MakeRelay("p-gone", 18090),
  };
  const prismd::FleetComplianceReport all_bad =
      prismd::EvaluateFleetCompliance(bad_profiles, {}, bad_relays, false);

  Require(!all_bad.compliant, "all-failing report must have compliant == false");
  Require(all_bad.total_checks == 4 && all_bad.passed_checks == 0 &&
              all_bad.failed_checks == 4,
          "all 4 checks should fail");
  Require(
      prismd::FleetComplianceToJson(all_bad) ==
          R"({"compliant":false,"total_checks":4,"passed_checks":0,"failed_checks":4,"checks":[{"id":"AUDIT_CHAIN_INTACT","passed":false,"detail":"Audit log hash chain integrity check failed."},{"id":"ALL_PROFILES_ANCHORED","passed":false,"detail":"2 of 2 active profile(s) missing a valid hardware anchor."},{"id":"ZERO_ORPHANED_RELAYS","passed":false,"detail":"1 of 1 proxy relay(s) reference missing or deleted profiles."},{"id":"ZERO_DUPLICATE_NAMES","passed":false,"detail":"1 duplicate profile name(s) detected across active profiles."}]})",
      "all-failing FleetComplianceToJson should match canonical JSON");

  // Verify JSON escaping for quotes, backslashes, and control characters
  prismd::FleetComplianceReport custom{};
  custom.compliant = false;
  custom.total_checks = 1;
  custom.passed_checks = 0;
  custom.failed_checks = 1;
  prismd::ComplianceCheckItem item{};
  item.id = "CHK\"\\1";
  item.passed = false;
  item.detail = "msg\b\f\n\r\t";
  item.detail.push_back('\x05');
  custom.checks.push_back(item);

  Require(
      prismd::FleetComplianceToJson(custom) ==
          R"({"compliant":false,"total_checks":1,"passed_checks":0,"failed_checks":1,"checks":[{"id":"CHK\"\\1","passed":false,"detail":"msg\b\f\n\r\t\u0005"}]})",
      "FleetComplianceToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestTagMatrixEmptyProfiles();
  TestTagMatrixTrimmingDedupUntaggedAndDeletedExclusion();
  TestTagMatrixToJsonEscaping();

  TestFleetComplianceAllPassing();
  TestFleetComplianceIndividualFailures();
  TestFleetComplianceAllFailingAndJsonEscaping();

  std::cout << R"({"suite":"prismd_tag_matrix_and_compliance","status":"PASS"})"
            << "\n";
  return 0;
}
