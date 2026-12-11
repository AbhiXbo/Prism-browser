// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Profile Tag Usage Matrix Aggregator
// and Fleet Compliance Evaluator

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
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
           ("prismd_tag_matrix_compliance_hardening_" + suffix + "_" +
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
  rec.created_at = "2026-12-08T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::AnchorSummary MakeAnchor(const std::string& anchor_id,
                                 const std::string& os_family = "linux",
                                 const std::string& gpu_renderer =
                                     "AMD Radeon RX 7900 XTX",
                                 const std::string& timezone = "UTC") {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = timezone;
  return anchor;
}

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 std::uint16_t local_port = 18100) {
  prismd::ProxyRelayInfo relay;
  relay.profile_id = profile_id;
  relay.local_host = "127.0.0.1";
  relay.local_port = local_port;
  relay.upstream_scheme = "socks5";
  relay.upstream_host = "relay.example.net";
  relay.upstream_port = 1080;
  relay.authenticated = true;
  return relay;
}

bool HasNoRawControlChars(const std::string& json) {
  for (char c : json) {
    if (static_cast<unsigned char>(c) < 0x20U) {
      return false;
    }
  }
  return true;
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

void TestEmptyStoresAndAllDeletedProfiles() {
  // 1. Completely empty meta store and empty profiles
  {
    ScopedTempDir temp_dir("empty_both");
    prismd::ProfileMetaStore meta_store(temp_dir.path);

    const prismd::TagUsageMatrix matrix =
        prismd::BuildTagUsageMatrix({}, meta_store);
    Require(matrix.total_active_profiles == 0,
            "empty store total_active_profiles must be 0");
    Require(matrix.tagged_profiles == 0,
            "empty store tagged_profiles must be 0");
    Require(matrix.untagged_profiles == 0,
            "empty store untagged_profiles must be 0");
    Require(matrix.group_count == 0, "empty store group_count must be 0");
    Require(matrix.tag_count == 0, "empty store tag_count must be 0");
    Require(matrix.by_group.empty(), "empty store by_group must be empty");
    Require(matrix.by_tag.empty(), "empty store by_tag must be empty");
    Require(
        prismd::TagUsageMatrixToJson(matrix) ==
            R"({"total_active_profiles":0,"tagged_profiles":0,"untagged_profiles":0,"group_count":0,"tag_count":0,"by_group":{},"by_tag":{}})",
        "empty store TagUsageMatrixToJson mismatch");
  }

  // 2. All profiles deleted (even when meta store has entries for them)
  {
    ScopedTempDir temp_dir("all_deleted");
    prismd::ProfileMetaStore meta_store(temp_dir.path);
    meta_store.SetMeta("del-1", "TeamA", "alpha,beta", "archived");
    meta_store.SetMeta("del-2", "TeamB", "gamma", "archived");

    const std::vector<prismd::ProfileRecord> deleted_profiles = {
        MakeProfile("del-1", "SameName", "", true),
        MakeProfile("del-2", "SameName", "missing-anchor", true),
    };

    const prismd::TagUsageMatrix matrix =
        prismd::BuildTagUsageMatrix(deleted_profiles, meta_store);
    Require(matrix.total_active_profiles == 0,
            "all-deleted total_active_profiles must be 0");
    Require(matrix.tagged_profiles == 0 && matrix.untagged_profiles == 0,
            "all-deleted tagged/untagged counts must be 0");
    Require(matrix.group_count == 0 && matrix.tag_count == 0,
            "all-deleted group/tag counts must be 0");

    // Compliance with all-deleted profiles and no relays is fully compliant
    const prismd::FleetComplianceReport ok_report =
        prismd::EvaluateFleetCompliance(deleted_profiles, {}, {}, true);
    Require(ok_report.compliant,
            "all-deleted fleet with no relays should be compliant");
    Require(ok_report.total_checks == 4 && ok_report.passed_checks == 4 &&
                ok_report.failed_checks == 0,
            "all-deleted fleet with no relays should pass 4/4 checks");

    // Compliance with relays pointing to deleted profiles fails only
    // ZERO_ORPHANED_RELAYS
    const std::vector<prismd::ProxyRelayInfo> stale_relays = {
        MakeRelay("del-1", 18101),
        MakeRelay("del-2", 18102),
    };
    const prismd::FleetComplianceReport orphan_report =
        prismd::EvaluateFleetCompliance(deleted_profiles, {}, stale_relays,
                                        true);
    Require(!orphan_report.compliant,
            "relays referencing deleted profiles must fail compliance");
    Require(orphan_report.passed_checks == 3 &&
                orphan_report.failed_checks == 1,
            "only ZERO_ORPHANED_RELAYS should fail for deleted-profile relays");
    Require(!FindCheck(orphan_report, "ZERO_ORPHANED_RELAYS").passed,
            "ZERO_ORPHANED_RELAYS must fail");
    Require(FindCheck(orphan_report, "ALL_PROFILES_ANCHORED").passed,
            "ALL_PROFILES_ANCHORED must pass when 0 active profiles");
    Require(FindCheck(orphan_report, "ZERO_DUPLICATE_NAMES").passed,
            "ZERO_DUPLICATE_NAMES must pass when 0 active profiles");
  }

  // 3. Empty compliance inputs with valid vs invalid audit chain
  {
    const prismd::FleetComplianceReport valid_empty =
        prismd::EvaluateFleetCompliance({}, {}, {}, true);
    Require(valid_empty.compliant && valid_empty.total_checks == 4 &&
                valid_empty.passed_checks == 4 &&
                valid_empty.failed_checks == 0,
            "empty fleet with intact audit chain must pass 4/4");

    const prismd::FleetComplianceReport broken_empty =
        prismd::EvaluateFleetCompliance({}, {}, {}, false);
    Require(!broken_empty.compliant && broken_empty.total_checks == 4 &&
                broken_empty.passed_checks == 3 &&
                broken_empty.failed_checks == 1,
            "empty fleet with broken audit chain must pass 3/4");
  }
}

void TestPopulatedProfilesWithSpecialTagsAndSanitization() {
  ScopedTempDir temp_dir("special_tags");
  prismd::ProfileMetaStore meta_store(temp_dir.path);

  const std::string exact_max_tag(prismd::ProfileMetaStore::kMaxTagBytes, 'x');
  const std::string over_max_tag(prismd::ProfileMetaStore::kMaxTagBytes + 1,
                                 'y');
  std::string control_tag = "bad";
  control_tag.push_back('\x07');
  control_tag += "tag";

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-special-1", "Special One", "anc-1", false),
      MakeProfile("p-special-2", "Special Two", "anc-1", false),
      MakeProfile("p-bounds", "Bounds Profile", "anc-1", false),
      MakeProfile("p-rejected", "Rejected Tags Only", "anc-1", false),
      MakeProfile("../invalid-id", "Invalid Id Profile", "anc-1", false),
  };

  // Quotes, backslashes, colons, slashes, plus signs, UTF-8, duplicates,
  // and case-distinct tags
  meta_store.SetMeta(
      "p-special-1", "  \"Ops\\Core\"  ",
      "env=\"prod\", path\\win, tier:gold, region/eu-west-1, env=\"prod\", "
      "Alpha, alpha",
      "special chars");
  meta_store.SetMeta(
      "p-special-2", "\"Ops\\Core\"",
      "tier:gold, utf8:日本語, v2.1+hotfix, ,   ", "utf8 and shared group");
  // Boundary: exact 64-byte tag kept; 65-byte and control-char tags dropped
  meta_store.SetMeta(
      "p-bounds", "BoundsGroup",
      exact_max_tag + "," + over_max_tag + "," + control_tag, "boundary test");
  // Only rejected tags (over-length + control-char) -> becomes untagged
  meta_store.SetMeta("p-rejected", "RejectedGroup",
                     over_max_tag + "," + control_tag, "all tags sanitized");
  // Invalid profile ID ignored by ProfileMetaStore -> untagged
  meta_store.SetMeta("../invalid-id", "IgnoredGroup", "ignored", "bad id");

  const prismd::TagUsageMatrix matrix =
      prismd::BuildTagUsageMatrix(profiles, meta_store);

  Require(matrix.total_active_profiles == 5,
          "expected 5 active profiles in special-tags test");
  Require(matrix.tagged_profiles == 3,
          "expected 3 tagged profiles (p-special-1, p-special-2, p-bounds)");
  Require(matrix.untagged_profiles == 2,
          "expected 2 untagged profiles (p-rejected, ../invalid-id)");
  Require(matrix.tagged_profiles + matrix.untagged_profiles ==
              matrix.total_active_profiles,
          "tagged + untagged must equal total_active_profiles");
  Require(matrix.group_count == matrix.by_group.size() &&
              matrix.group_count == 3,
          "group_count must match by_group.size() == 3");
  Require(matrix.tag_count == matrix.by_tag.size() && matrix.tag_count == 9,
          "tag_count must match by_tag.size() == 9");

  Require(matrix.by_group.at("\"Ops\\Core\"") == 2,
          "quoted/backslash group should have count 2");
  Require(matrix.by_group.at("BoundsGroup") == 1,
          "BoundsGroup should have count 1");
  Require(matrix.by_group.at("RejectedGroup") == 1,
          "RejectedGroup should have count 1");
  Require(!matrix.by_group.contains("IgnoredGroup"),
          "invalid profile id group must not be stored");

  Require(matrix.by_tag.at("env=\"prod\"") == 1,
          "duplicate special tag per profile must be deduplicated");
  Require(matrix.by_tag.at("path\\win") == 1,
          "backslash tag must be preserved");
  Require(matrix.by_tag.at("tier:gold") == 2,
          "shared special tag must aggregate to 2");
  Require(matrix.by_tag.at("region/eu-west-1") == 1,
          "slash tag must be preserved");
  Require(matrix.by_tag.at("Alpha") == 1 && matrix.by_tag.at("alpha") == 1,
          "tags must remain case-sensitive");
  Require(matrix.by_tag.at("utf8:日本語") == 1,
          "UTF-8 tag must be preserved");
  Require(matrix.by_tag.at("v2.1+hotfix") == 1,
          "plus/dot tag must be preserved");
  Require(matrix.by_tag.at(exact_max_tag) == 1,
          "exact kMaxTagBytes tag must be preserved");
  Require(!matrix.by_tag.contains(over_max_tag),
          "over-max-length tag must be filtered out");
  Require(!matrix.by_tag.contains(control_tag),
          "control-char tag must be filtered out");

  for (const auto& [group, count] : matrix.by_group) {
    (void)group;
    Require(count >= 1 && count <= matrix.total_active_profiles,
            "by_group count must be within [1, total_active_profiles]");
  }
  for (const auto& [tag, count] : matrix.by_tag) {
    (void)tag;
    Require(count >= 1 && count <= matrix.total_active_profiles,
            "by_tag count must be within [1, total_active_profiles]");
  }

  const std::string json = prismd::TagUsageMatrixToJson(matrix);
  Require(HasNoRawControlChars(json),
          "TagUsageMatrixToJson output must not contain raw control chars");
  Require(json.find(R"("\"Ops\\Core\"":2)") != std::string::npos,
          "escaped special group key missing from JSON");
  Require(json.find(R"("env=\"prod\"":1)") != std::string::npos,
          "escaped quoted tag key missing from JSON");
  Require(json.find(R"("path\\win":1)") != std::string::npos,
          "escaped backslash tag key missing from JSON");
  Require(json.find(R"("utf8:日本語":1)") != std::string::npos,
          "UTF-8 tag key missing from JSON");
}

void TestJsonEscapingHardening() {
  // Build a string containing every control byte 0x00..0x1f plus quotes &
  // backslashes and JSON-structure injection characters
  std::string all_controls;
  for (unsigned int b = 0x00U; b < 0x20U; ++b) {
    all_controls.push_back(static_cast<char>(b));
  }
  all_controls += R"("injected":999,\})";

  std::string expected_escaped;
  for (unsigned int b = 0x00U; b < 0x20U; ++b) {
    switch (b) {
      case '\b':
        expected_escaped += "\\b";
        break;
      case '\f':
        expected_escaped += "\\f";
        break;
      case '\n':
        expected_escaped += "\\n";
        break;
      case '\r':
        expected_escaped += "\\r";
        break;
      case '\t':
        expected_escaped += "\\t";
        break;
      default: {
        char buf[7];
        std::snprintf(buf, sizeof(buf), "\\u%04x", b);
        expected_escaped += buf;
        break;
      }
    }
  }
  expected_escaped += R"(\"injected\":999,\\})";

  // 1. TagUsageMatrixToJson full 0x00..0x1f + injection escaping
  {
    prismd::TagUsageMatrix matrix{};
    matrix.total_active_profiles = 2;
    matrix.tagged_profiles = 2;
    matrix.untagged_profiles = 0;
    matrix.group_count = 1;
    matrix.tag_count = 1;
    matrix.by_group[all_controls] = 2;
    matrix.by_tag[all_controls] = 1;

    const std::string json = prismd::TagUsageMatrixToJson(matrix);
    Require(HasNoRawControlChars(json),
            "TagUsageMatrixToJson leaked raw control byte");
    const std::string expected =
        R"({"total_active_profiles":2,"tagged_profiles":2,"untagged_profiles":0,"group_count":1,"tag_count":1,"by_group":{")" +
        expected_escaped + R"(":2},"by_tag":{")" + expected_escaped +
        R"(":1}})";
    Require(json == expected,
            "TagUsageMatrixToJson full control-byte escaping mismatch");
  }

  // 2. End-to-end ProfileMetaStore escaping: quotes/backslashes preserved and
  // escaped; group names with embedded control bytes filtered out safely
  {
    ScopedTempDir temp_dir("e2e_escape");
    prismd::ProfileMetaStore meta_store(temp_dir.path);
    meta_store.SetMeta("p1", R"(Grp "A"\B)", R"(tag"1,tag\2)", "notes");
    meta_store.SetMeta("p2", "Ctrl\nGroup", R"(tag"1)", "notes");

    const std::vector<prismd::ProfileRecord> profiles = {
        MakeProfile("p1", "P1", "anc-1", false),
        MakeProfile("p2", "P2", "anc-1", false),
    };
    const prismd::TagUsageMatrix matrix =
        prismd::BuildTagUsageMatrix(profiles, meta_store);
    const std::string json = prismd::TagUsageMatrixToJson(matrix);
    Require(HasNoRawControlChars(json),
            "end-to-end TagUsageMatrixToJson leaked raw control byte");
    Require(
        json ==
            R"({"total_active_profiles":2,"tagged_profiles":2,"untagged_profiles":0,"group_count":1,"tag_count":2,"by_group":{"Grp \"A\"\\B":1},"by_tag":{"tag\"1":2,"tag\\2":1}})",
        "end-to-end escaped TagUsageMatrixToJson mismatch");
  }

  // 3. FleetComplianceToJson full 0x00..0x1f + injection escaping & empty checks
  {
    prismd::FleetComplianceReport custom{};
    custom.compliant = false;
    custom.total_checks = 1;
    custom.passed_checks = 0;
    custom.failed_checks = 1;
    custom.checks.push_back(
        prismd::ComplianceCheckItem{all_controls, false, all_controls});

    const std::string json = prismd::FleetComplianceToJson(custom);
    Require(HasNoRawControlChars(json),
            "FleetComplianceToJson leaked raw control byte");
    const std::string expected =
        R"({"compliant":false,"total_checks":1,"passed_checks":0,"failed_checks":1,"checks":[{"id":")" +
        expected_escaped + R"(","passed":false,"detail":")" +
        expected_escaped + R"("}]})";
    Require(json == expected,
            "FleetComplianceToJson full control-byte escaping mismatch");

    prismd::FleetComplianceReport empty_checks{};
    empty_checks.compliant = true;
    empty_checks.total_checks = 0;
    empty_checks.passed_checks = 0;
    empty_checks.failed_checks = 0;
    Require(
        prismd::FleetComplianceToJson(empty_checks) ==
            R"({"compliant":true,"total_checks":0,"passed_checks":0,"failed_checks":0,"checks":[]})",
        "FleetComplianceToJson empty checks serialization mismatch");
  }
}

void TestComplianceRatioBoundsAndAllSixteenStates() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-1"),
      MakeAnchor("anc-1"),  // duplicate anchor entry should be harmless
      MakeAnchor("anc-2"),
  };

  // Exhaustively test all 16 combinations of the 4 compliance checks:
  // bit 0: audit_chain_valid
  // bit 1: all_profiles_anchored
  // bit 2: zero_orphaned_relays
  // bit 3: zero_duplicate_names
  for (unsigned int mask = 0; mask < 16U; ++mask) {
    const bool audit_ok = (mask & 1U) != 0U;
    const bool anchor_ok = (mask & 2U) != 0U;
    const bool relay_ok = (mask & 4U) != 0U;
    const bool names_ok = (mask & 8U) != 0U;

    const std::vector<prismd::ProfileRecord> profiles = {
        MakeProfile("p1", "Alpha", "anc-1", false),
        MakeProfile("p2", names_ok ? "Beta" : "Alpha",
                    anchor_ok ? "anc-2" : "anc-missing", false),
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        MakeRelay("p1", 18201),
        MakeRelay(relay_ok ? "p1" : "p-orphan", 18202),  // multiple relays on p1
    };

    const prismd::FleetComplianceReport report =
        prismd::EvaluateFleetCompliance(profiles, anchors, relays, audit_ok);

    const std::size_t expected_passed =
        static_cast<std::size_t>(audit_ok) +
        static_cast<std::size_t>(anchor_ok) +
        static_cast<std::size_t>(relay_ok) +
        static_cast<std::size_t>(names_ok);
    const std::size_t expected_failed = 4U - expected_passed;

    Require(report.total_checks == 4U, "total_checks must always be 4");
    Require(report.checks.size() == report.total_checks,
            "checks.size() must equal total_checks");
    Require(report.passed_checks == expected_passed,
            "passed_checks mismatch in 16-state sweep");
    Require(report.failed_checks == expected_failed,
            "failed_checks mismatch in 16-state sweep");
    Require(report.passed_checks + report.failed_checks == report.total_checks,
            "passed_checks + failed_checks must equal total_checks");
    Require(report.passed_checks <= report.total_checks &&
                report.failed_checks <= report.total_checks,
            "check counts must not exceed total_checks");
    Require(report.compliant == (expected_failed == 0U),
            "compliant flag must equal (failed_checks == 0)");

    const double ratio = static_cast<double>(report.passed_checks) /
                         static_cast<double>(report.total_checks);
    const double expected_ratio = static_cast<double>(expected_passed) / 4.0;
    Require(ratio >= 0.0 && ratio <= 1.0,
            "compliance ratio must be bounded in [0.0, 1.0]");
    Require(std::fabs(ratio - expected_ratio) < 1e-12,
            "compliance ratio must equal expected fraction");

    Require(FindCheck(report, "AUDIT_CHAIN_INTACT").passed == audit_ok,
            "AUDIT_CHAIN_INTACT state mismatch");
    Require(FindCheck(report, "ALL_PROFILES_ANCHORED").passed == anchor_ok,
            "ALL_PROFILES_ANCHORED state mismatch");
    Require(FindCheck(report, "ZERO_ORPHANED_RELAYS").passed == relay_ok,
            "ZERO_ORPHANED_RELAYS state mismatch");
    Require(FindCheck(report, "ZERO_DUPLICATE_NAMES").passed == names_ok,
            "ZERO_DUPLICATE_NAMES state mismatch");
  }

  // Multiple duplicate name groups including triple collision and empty names
  {
    const std::vector<prismd::ProfileRecord> multi_dup = {
        MakeProfile("p1", "DupA", "anc-1", false),
        MakeProfile("p2", "DupA", "anc-1", false),
        MakeProfile("p3", "DupA", "anc-2", false),
        MakeProfile("p4", "", "anc-1", false),
        MakeProfile("p5", "", "anc-2", false),
        MakeProfile("p6", "Unique", "anc-2", false),
    };
    const prismd::FleetComplianceReport report =
        prismd::EvaluateFleetCompliance(multi_dup, anchors, {}, true);
    Require(!report.compliant && report.passed_checks == 3 &&
                report.failed_checks == 1,
            "multi-duplicate names should fail only ZERO_DUPLICATE_NAMES");
    const auto dup_check = FindCheck(report, "ZERO_DUPLICATE_NAMES");
    Require(!dup_check.passed &&
                dup_check.detail ==
                    "2 duplicate profile name(s) detected across active profiles.",
            "expected exactly 2 duplicate name groups (DupA and empty string)");
  }
}

void TestDeterminismAcrossRunsPermutationsAndReload() {
  ScopedTempDir temp_dir("determinism");
  {
    prismd::ProfileMetaStore writer(temp_dir.path);
    writer.SetMeta("p1", "GroupZ", "z-tag,a-tag,m-tag", "one");
    writer.SetMeta("p2", "GroupA", "m-tag,b-tag", "two");
    writer.SetMeta("p3", "GroupM", "a-tag,z-tag", "three");
    writer.SetMeta("p4", "GroupA", "", "four");
  }

  // Reload from disk in a fresh ProfileMetaStore instance
  prismd::ProfileMetaStore store_a(temp_dir.path);
  prismd::ProfileMetaStore store_b(temp_dir.path);

  std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p1", "Alpha", "anc-1", false),
      MakeProfile("p2", "Beta", "anc-2", false),
      MakeProfile("p3", "Gamma", "anc-missing", false),
      MakeProfile("p4", "Alpha", "anc-1", false),
      MakeProfile("p5", "Deleted", "anc-none", true),
  };
  std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-1"),
      MakeAnchor("anc-2"),
  };
  std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p1", 18301),
      MakeRelay("p2", 18302),
      MakeRelay("p-missing", 18303),
  };

  const std::string baseline_matrix_json =
      prismd::TagUsageMatrixToJson(prismd::BuildTagUsageMatrix(profiles, store_a));
  const std::string baseline_compliance_json = prismd::FleetComplianceToJson(
      prismd::EvaluateFleetCompliance(profiles, anchors, relays, false));

  // Verify reload produces identical matrix JSON
  const std::string reloaded_matrix_json =
      prismd::TagUsageMatrixToJson(prismd::BuildTagUsageMatrix(profiles, store_b));
  Require(reloaded_matrix_json == baseline_matrix_json,
          "reloaded ProfileMetaStore must produce identical TagUsageMatrix JSON");

  // Repeat across multiple input permutations and iterations
  for (int iter = 0; iter < 16; ++iter) {
    std::rotate(profiles.begin(), profiles.begin() + 1, profiles.end());
    std::reverse(anchors.begin(), anchors.end());
    std::rotate(relays.begin(), relays.begin() + 1, relays.end());

    const std::string matrix_json = prismd::TagUsageMatrixToJson(
        prismd::BuildTagUsageMatrix(profiles, store_a));
    Require(matrix_json == baseline_matrix_json,
            "TagUsageMatrix JSON must be deterministic across profile permutations");

    const std::string compliance_json = prismd::FleetComplianceToJson(
        prismd::EvaluateFleetCompliance(profiles, anchors, relays, false));
    Require(compliance_json == baseline_compliance_json,
            "FleetCompliance JSON must be deterministic across input permutations");
  }
}

}  // namespace

int main() {
  TestEmptyStoresAndAllDeletedProfiles();
  TestPopulatedProfilesWithSpecialTagsAndSanitization();
  TestJsonEscapingHardening();
  TestComplianceRatioBoundsAndAllSixteenStates();
  TestDeterminismAcrossRunsPermutationsAndReload();

  std::cout
      << R"({"suite":"prismd_tag_matrix_and_compliance_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
