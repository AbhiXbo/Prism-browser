// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Hygiene Score Calculator and Snapshot Diff

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "fleet_hygiene.h"
#include "snapshot_diff.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id,
                                  const std::string& engine_flavor = "chromium",
                                  bool deleted = false) {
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
                                 const std::string& os_family = "windows") {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = "ANGLE (NVIDIA RTX 4070)";
  anchor.timezone = "UTC";
  return anchor;
}

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 std::uint16_t local_port = 18080) {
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

prismd::SnapshotRecord MakeSnapshot(const std::string& snapshot_id,
                                    const std::string& profile_id,
                                    const std::string& label,
                                    const std::string& sha256,
                                    const std::string& created_at =
                                        "2026-12-07T00:00:00Z") {
  prismd::SnapshotRecord rec;
  rec.snapshot_id = snapshot_id;
  rec.profile_id = profile_id;
  rec.label = label;
  rec.created_at = created_at;
  rec.sha256 = sha256;
  return rec;
}

void TestFleetHygieneEmptyFleet() {
  const std::vector<prismd::ProfileRecord> profiles;
  const std::vector<prismd::AnchorSummary> anchors;
  const std::vector<prismd::ProxyRelayInfo> relays;

  const prismd::FleetHygieneReport report = prismd::ComputeFleetHygieneScore(
      profiles, anchors, relays, /*audit_chain_valid=*/true);

  Require(report.score == 100, "empty fleet with valid audit should score 100");
  Require(report.grade == "A", "empty fleet with valid audit should grade A");
  Require(report.total_profiles == 0, "empty fleet total_profiles should be 0");
  Require(report.valid_anchor_profiles == 0,
          "empty fleet valid_anchor_profiles should be 0");
  Require(report.proxied_profiles == 0,
          "empty fleet proxied_profiles should be 0");
  Require(report.audit_chain_valid,
          "empty fleet audit_chain_valid should be true");
  Require(report.recommendations.empty(),
          "empty healthy fleet should have no recommendations");

  const std::string json = prismd::FleetHygieneToJson(report);
  Require(
      json ==
          R"({"score":100,"grade":"A","total_profiles":0,"valid_anchor_profiles":0,"proxied_profiles":0,"audit_chain_valid":true,"recommendations":[]})",
      "empty fleet FleetHygieneToJson should match canonical output");
}

void TestFleetHygieneBrokenAuditChain() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-1", 18081),
  };
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "Alpha", "anchor-win-01"),
  };

  // Broken audit chain on an otherwise healthy fleet -> -40 penalty (60, D)
  const prismd::FleetHygieneReport report = prismd::ComputeFleetHygieneScore(
      profiles, anchors, relays, /*audit_chain_valid=*/false);

  Require(report.score == 60,
          "broken audit chain should apply exact -40 penalty");
  Require(report.grade == "D", "score 60 should map to grade D");
  Require(report.total_profiles == 1, "total_profiles should be 1");
  Require(report.valid_anchor_profiles == 1,
          "valid_anchor_profiles should be 1");
  Require(report.proxied_profiles == 1, "proxied_profiles should be 1");
  Require(!report.audit_chain_valid, "audit_chain_valid should be false");
  Require(report.recommendations.size() == 1,
          "broken audit chain should emit 1 recommendation");
  Require(report.recommendations[0] ==
              "Audit log hash chain integrity check failed; investigate immediately.",
          "broken audit chain recommendation text should match");

  // Broken audit chain on empty fleet also applies -40 penalty
  const prismd::FleetHygieneReport empty_broken =
      prismd::ComputeFleetHygieneScore({}, {}, {}, /*audit_chain_valid=*/false);
  Require(empty_broken.score == 60,
          "broken audit chain on empty fleet should score 60");
  Require(empty_broken.grade == "D",
          "broken audit chain on empty fleet should grade D");
  Require(empty_broken.recommendations.size() == 1,
          "broken audit chain on empty fleet should emit 1 recommendation");
}

void TestFleetHygieneInvalidAnchorPenalty() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
      MakeAnchor("", "linux"),  // empty anchor_id in catalog must be ignored
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-1", 18081),
      MakeRelay("p-2", 18082),
  };

  // 1 of 2 profiles has an unknown anchor -> penalty = (40 * 1) / 2 = 20
  const std::vector<prismd::ProfileRecord> half_invalid = {
      MakeProfile("p-1", "Valid", "anchor-win-01"),
      MakeProfile("p-2", "UnknownAnchor", "anchor-missing-99"),
  };
  const prismd::FleetHygieneReport half_report =
      prismd::ComputeFleetHygieneScore(half_invalid, anchors, relays,
                                       /*audit_chain_valid=*/true);
  Require(half_report.score == 80,
          "half invalid anchors should apply -20 penalty");
  Require(half_report.grade == "B", "score 80 should grade B");
  Require(half_report.total_profiles == 2, "total_profiles should be 2");
  Require(half_report.valid_anchor_profiles == 1,
          "valid_anchor_profiles should be 1");
  Require(half_report.proxied_profiles == 2, "proxied_profiles should be 2");
  Require(half_report.recommendations.size() == 1,
          "invalid anchors should emit 1 recommendation");
  Require(half_report.recommendations[0] ==
              "Bind all active profiles to verified real-device hardware anchors.",
          "invalid anchor recommendation text should match");

  // All profiles have empty or unknown anchors -> full -40 penalty
  const std::vector<prismd::ProfileRecord> all_invalid = {
      MakeProfile("p-1", "EmptyAnchor", ""),
      MakeProfile("p-2", "BadAnchor", "anchor-ghost"),
  };
  const prismd::FleetHygieneReport full_report =
      prismd::ComputeFleetHygieneScore(all_invalid, anchors, relays,
                                       /*audit_chain_valid=*/true);
  Require(full_report.score == 60,
          "all invalid anchors should apply full -40 penalty");
  Require(full_report.grade == "D", "score 60 should grade D");
  Require(full_report.valid_anchor_profiles == 0,
          "valid_anchor_profiles should be 0 when all anchors are invalid");
  Require(full_report.recommendations.size() == 1,
          "all invalid anchors should emit 1 recommendation");
}

void TestFleetHygieneUnproxiedProfilePenalty() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-1", 18081),
      MakeRelay("", 18089),          // empty profile_id must be ignored
      MakeRelay("p-unrelated", 18090),
  };

  // 1 of 2 profiles unproxied -> penalty = (20 * 1) / 2 = 10 -> score 90 (A)
  const std::vector<prismd::ProfileRecord> half_unproxied = {
      MakeProfile("p-1", "Proxied", "anchor-win-01"),
      MakeProfile("p-2", "Direct", "anchor-win-01"),
  };
  const prismd::FleetHygieneReport half_report =
      prismd::ComputeFleetHygieneScore(half_unproxied, anchors, relays,
                                       /*audit_chain_valid=*/true);
  Require(half_report.score == 90,
          "half unproxied profiles should apply -10 penalty");
  Require(half_report.grade == "A", "score 90 should still grade A");
  Require(half_report.total_profiles == 2, "total_profiles should be 2");
  Require(half_report.valid_anchor_profiles == 2,
          "valid_anchor_profiles should be 2");
  Require(half_report.proxied_profiles == 1, "proxied_profiles should be 1");
  Require(half_report.recommendations.size() == 1,
          "unproxied profiles should emit 1 recommendation");
  Require(half_report.recommendations[0] ==
              "Route active profiles through dedicated loopback proxy relays.",
          "unproxied profile recommendation text should match");

  // All profiles unproxied -> full -20 penalty -> score 80 (B)
  const std::vector<prismd::ProfileRecord> all_unproxied = {
      MakeProfile("p-2", "DirectA", "anchor-win-01"),
      MakeProfile("p-3", "DirectB", "anchor-win-01"),
  };
  const prismd::FleetHygieneReport full_report =
      prismd::ComputeFleetHygieneScore(all_unproxied, anchors, relays,
                                       /*audit_chain_valid=*/true);
  Require(full_report.score == 80,
          "all unproxied profiles should apply full -20 penalty");
  Require(full_report.grade == "B", "score 80 should grade B");
  Require(full_report.proxied_profiles == 0, "proxied_profiles should be 0");
  Require(full_report.recommendations.size() == 1,
          "all unproxied profiles should emit 1 recommendation");
}

void TestFleetHygieneDeletedProfileExclusion() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-active", 18081),
  };

  // Deleted profiles with bad anchors and no relays must not penalize the fleet
  const std::vector<prismd::ProfileRecord> mixed_profiles = {
      MakeProfile("p-active", "Active", "anchor-win-01", "chromium", false),
      MakeProfile("p-del-1", "DeletedBadAnchor", "anchor-nonexistent", "chromium",
                  true),
      MakeProfile("p-del-2", "DeletedEmptyAnchor", "", "gecko", true),
  };

  const prismd::FleetHygieneReport report = prismd::ComputeFleetHygieneScore(
      mixed_profiles, anchors, relays, /*audit_chain_valid=*/true);

  Require(report.score == 100,
          "deleted profiles must be excluded from hygiene penalties");
  Require(report.grade == "A", "clean active profile should grade A");
  Require(report.total_profiles == 1,
          "total_profiles must exclude deleted profiles");
  Require(report.valid_anchor_profiles == 1,
          "valid_anchor_profiles must count only active profiles");
  Require(report.proxied_profiles == 1,
          "proxied_profiles must count only active profiles");
  Require(report.recommendations.empty(),
          "no recommendations should be emitted for deleted profiles");

  // Fleet containing only deleted profiles behaves like an empty fleet
  const std::vector<prismd::ProfileRecord> only_deleted = {
      MakeProfile("p-del-only", "Gone", "anchor-missing", "chromium", true),
  };
  const prismd::FleetHygieneReport deleted_only_report =
      prismd::ComputeFleetHygieneScore(only_deleted, {}, {},
                                       /*audit_chain_valid=*/true);
  Require(deleted_only_report.total_profiles == 0,
          "all-deleted fleet should report 0 total_profiles");
  Require(deleted_only_report.score == 100,
          "all-deleted fleet with valid audit should score 100");
  Require(deleted_only_report.grade == "A",
          "all-deleted fleet with valid audit should grade A");
  Require(deleted_only_report.recommendations.empty(),
          "all-deleted fleet should emit no recommendations");
}

void TestFleetHygieneGradeThresholds() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-valid", "windows"),
  };

  // Helper to build a 10-profile fleet with exact invalid_anchors and unproxied counts:
  // anchor_penalty = 4 * invalid_anchors, proxy_penalty = 2 * unproxied
  auto evaluate_ten = [&](std::size_t invalid_anchors, std::size_t unproxied,
                          bool audit_valid) {
    std::vector<prismd::ProfileRecord> profiles;
    std::vector<prismd::ProxyRelayInfo> relays;
    profiles.reserve(10);
    for (std::size_t i = 0; i < 10; ++i) {
      const std::string pid = "p-" + std::to_string(i);
      const std::string aid =
          (i < invalid_anchors) ? "anchor-invalid" : "anchor-valid";
      profiles.push_back(MakeProfile(pid, "Profile " + std::to_string(i), aid));
      if (i >= unproxied) {
        relays.push_back(
            MakeRelay(pid, static_cast<std::uint16_t>(18100 + i)));
      }
    }
    return prismd::ComputeFleetHygieneScore(profiles, anchors, relays,
                                            audit_valid);
  };

  // Grade A: 90..100
  const auto score_100 = evaluate_ten(0, 0, true);
  Require(score_100.score == 100 && score_100.grade == "A",
          "score 100 must map to grade A");

  const auto score_90 = evaluate_ten(2, 1, true);  // 100 - 8 - 2 = 90
  Require(score_90.score == 90 && score_90.grade == "A",
          "score 90 boundary must map to grade A");

  // Grade B: 80..89
  const auto score_88 = evaluate_ten(2, 2, true);  // 100 - 8 - 4 = 88
  Require(score_88.score == 88 && score_88.grade == "B",
          "score 88 must map to grade B");

  const auto score_80 = evaluate_ten(5, 0, true);  // 100 - 20 = 80
  Require(score_80.score == 80 && score_80.grade == "B",
          "score 80 boundary must map to grade B");

  // Grade C: 70..79
  const auto score_78 = evaluate_ten(5, 1, true);  // 100 - 20 - 2 = 78
  Require(score_78.score == 78 && score_78.grade == "C",
          "score 78 must map to grade C");

  const auto score_70 = evaluate_ten(5, 5, true);  // 100 - 20 - 10 = 70
  Require(score_70.score == 70 && score_70.grade == "C",
          "score 70 boundary must map to grade C");

  // Grade D: 60..69
  const auto score_68 = evaluate_ten(5, 6, true);  // 100 - 20 - 12 = 68
  Require(score_68.score == 68 && score_68.grade == "D",
          "score 68 must map to grade D");

  const auto score_60 = evaluate_ten(10, 0, true);  // 100 - 40 = 60
  Require(score_60.score == 60 && score_60.grade == "D",
          "score 60 boundary must map to grade D");

  // Grade F: 0..59
  const auto score_58 = evaluate_ten(10, 1, true);  // 100 - 40 - 2 = 58
  Require(score_58.score == 58 && score_58.grade == "F",
          "score 58 must map to grade F");

  const auto score_0 = evaluate_ten(10, 10, false);  // 100 - 40 - 40 - 20 = 0
  Require(score_0.score == 0 && score_0.grade == "F",
          "score 0 must map to grade F");
  Require(score_0.recommendations.size() == 3,
          "all three penalties combined should emit 3 recommendations");
}

void TestFleetHygieneToJsonFormattingAndEscaping() {
  // Combined worst-case report JSON serialization
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-bad", "Bad", "anchor-missing"),
  };
  const prismd::FleetHygieneReport worst = prismd::ComputeFleetHygieneScore(
      profiles, {}, {}, /*audit_chain_valid=*/false);

  const std::string worst_json = prismd::FleetHygieneToJson(worst);
  Require(
      worst_json ==
          R"({"score":0,"grade":"F","total_profiles":1,"valid_anchor_profiles":0,"proxied_profiles":0,"audit_chain_valid":false,"recommendations":["Audit log hash chain integrity check failed; investigate immediately.","Bind all active profiles to verified real-device hardware anchors.","Route active profiles through dedicated loopback proxy relays."]})",
      "worst-case FleetHygieneToJson should match canonical JSON output");

  // Escaping of special & control characters in grade and recommendations
  prismd::FleetHygieneReport custom;
  custom.score = 75;
  custom.grade = "C\"\\";
  custom.total_profiles = 4;
  custom.valid_anchor_profiles = 3;
  custom.proxied_profiles = 2;
  custom.audit_chain_valid = true;
  std::string tricky = "Fix \"anchor\"\\relay\b\f\n\r\t";
  tricky.push_back('\x07');
  custom.recommendations.push_back(tricky);

  const std::string escaped_json = prismd::FleetHygieneToJson(custom);
  Require(
      escaped_json ==
          R"({"score":75,"grade":"C\"\\","total_profiles":4,"valid_anchor_profiles":3,"proxied_profiles":2,"audit_chain_valid":true,"recommendations":["Fix \"anchor\"\\relay\b\f\n\r\t\u0007"]})",
      "FleetHygieneToJson must escape quotes, backslashes, and control chars");
}

void TestSnapshotDiffIdenticalSnapshots() {
  const prismd::SnapshotRecord a = MakeSnapshot(
      "snap-001", "prof-42", "baseline",
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      "2026-12-07T01:00:00Z");
  const prismd::SnapshotRecord b = MakeSnapshot(
      "snap-002", "prof-42", "baseline",
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      "2026-12-07T02:30:00Z");

  const prismd::SnapshotDiffReport report = prismd::CompareSnapshots(a, b);

  Require(report.profile_id == "prof-42",
          "identical diff should preserve profile_id");
  Require(report.snapshot_a_id == "snap-001",
          "identical diff should preserve snapshot_a_id");
  Require(report.snapshot_b_id == "snap-002",
          "identical diff should preserve snapshot_b_id");
  Require(report.identical, "identical snapshots must set identical=true");
  Require(report.changed_fields.empty(),
          "identical snapshots must have empty changed_fields");
  Require(report.changes.empty(),
          "identical snapshots must have empty changes");

  const std::string json = prismd::SnapshotDiffToJson(report);
  Require(
      json ==
          R"({"profile_id":"prof-42","snapshot_a_id":"snap-001","snapshot_b_id":"snap-002","identical":true,"changed_fields":[],"changes":[]})",
      "identical SnapshotDiffToJson should match canonical output");
}

void TestSnapshotDiffLabelAndSha256Changes() {
  const prismd::SnapshotRecord a = MakeSnapshot(
      "snap-010", "prof-99", "pre-upgrade",
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  const prismd::SnapshotRecord b = MakeSnapshot(
      "snap-011", "prof-99", "post-upgrade",
      "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");

  const prismd::SnapshotDiffReport report = prismd::CompareSnapshots(a, b);

  Require(report.profile_id == "prof-99", "profile_id should match");
  Require(report.snapshot_a_id == "snap-010", "snapshot_a_id should match");
  Require(report.snapshot_b_id == "snap-011", "snapshot_b_id should match");
  Require(!report.identical,
          "differing label and sha256 must set identical=false");
  Require(report.changed_fields.size() == 2,
          "changed_fields should have 2 entries");
  Require(report.changed_fields[0] == "label",
          "first changed field should be label");
  Require(report.changed_fields[1] == "sha256",
          "second changed field should be sha256");

  Require(report.changes.size() == 2, "changes should have 2 entries");
  Require(report.changes[0].field == "label", "changes[0].field should be label");
  Require(report.changes[0].before_value == "pre-upgrade",
          "changes[0].before_value should match snapshot a label");
  Require(report.changes[0].after_value == "post-upgrade",
          "changes[0].after_value should match snapshot b label");

  Require(report.changes[1].field == "sha256",
          "changes[1].field should be sha256");
  Require(
      report.changes[1].before_value ==
          "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
      "changes[1].before_value should match snapshot a sha256");
  Require(
      report.changes[1].after_value ==
          "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
      "changes[1].after_value should match snapshot b sha256");

  const std::string json = prismd::SnapshotDiffToJson(report);
  Require(
      json ==
          R"({"profile_id":"prof-99","snapshot_a_id":"snap-010","snapshot_b_id":"snap-011","identical":false,"changed_fields":["label","sha256"],"changes":[{"field":"label","before_value":"pre-upgrade","after_value":"post-upgrade"},{"field":"sha256","before_value":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","after_value":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"}]})",
      "differing SnapshotDiffToJson should match canonical JSON output");
}

void TestSnapshotDiffProfileIdFallbackAndJsonEscaping() {
  // When a.profile_id is empty, report.profile_id falls back to b.profile_id,
  // and profile_id difference is still recorded.
  std::string label_a = "v1 \"alpha\"\\x\n";
  label_a.push_back('\x02');
  const prismd::SnapshotRecord a =
      MakeSnapshot("snap-\"a\"", "", label_a, "hash-same");
  const prismd::SnapshotRecord b =
      MakeSnapshot("snap-\\b", "prof-fallback", "v2\tbeta\r", "hash-same");

  const prismd::SnapshotDiffReport report = prismd::CompareSnapshots(a, b);

  Require(report.profile_id == "prof-fallback",
          "report.profile_id should fall back to b.profile_id when a is empty");
  Require(!report.identical, "profile_id and label diff must set identical=false");
  Require(report.changed_fields.size() == 2,
          "changed_fields should record profile_id and label");
  Require(report.changed_fields[0] == "profile_id",
          "changed_fields[0] should be profile_id");
  Require(report.changed_fields[1] == "label",
          "changed_fields[1] should be label");
  Require(report.changes[0].before_value.empty() &&
              report.changes[0].after_value == "prof-fallback",
          "profile_id change should capture empty before_value and fallback after_value");

  const std::string json = prismd::SnapshotDiffToJson(report);
  Require(
      json ==
          R"({"profile_id":"prof-fallback","snapshot_a_id":"snap-\"a\"","snapshot_b_id":"snap-\\b","identical":false,"changed_fields":["profile_id","label"],"changes":[{"field":"profile_id","before_value":"","after_value":"prof-fallback"},{"field":"label","before_value":"v1 \"alpha\"\\x\n\u0002","after_value":"v2\tbeta\r"}]})",
      "SnapshotDiffToJson must properly escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestFleetHygieneEmptyFleet();
  TestFleetHygieneBrokenAuditChain();
  TestFleetHygieneInvalidAnchorPenalty();
  TestFleetHygieneUnproxiedProfilePenalty();
  TestFleetHygieneDeletedProfileExclusion();
  TestFleetHygieneGradeThresholds();
  TestFleetHygieneToJsonFormattingAndEscaping();

  TestSnapshotDiffIdenticalSnapshots();
  TestSnapshotDiffLabelAndSha256Changes();
  TestSnapshotDiffProfileIdFallbackAndJsonEscaping();

  std::cout << R"({"suite":"prismd_hygiene_and_snapshot_diff","status":"PASS"})"
            << "\n";
  return 0;
}
