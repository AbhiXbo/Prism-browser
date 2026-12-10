// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Profile Drift Analyzer and Fleet
// Hygiene Score Calculator

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "fleet_hygiene.h"
#include "profile_drift.h"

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
  rec.created_at = "2026-12-08T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::HardwareAnchor MakeAnchor(const std::string& anchor_id,
                                  const std::string& os_family,
                                  const std::string& gpu_renderer = "ANGLE",
                                  const std::string& timezone = "UTC") {
  prismd::HardwareAnchor anchor;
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
  relay.upstream_host = "relay.example.net";
  relay.upstream_port = 1080;
  relay.authenticated = true;
  return relay;
}

bool HasRawControlChars(const std::string& json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

std::string MakeAllControlCharsString() {
  std::string out;
  out.reserve(34);
  for (unsigned int code = 0x00U; code < 0x20U; ++code) {
    out.push_back(static_cast<char>(code));
  }
  out.push_back('"');
  out.push_back('\\');
  return out;
}

std::string ExpectedAllControlCharsEscaped() {
  return R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r\u000e\u000f\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f\"\\)";
}

void TestDriftEmptyStoresAndDeletedOnly() {
  // Both stores completely empty
  const prismd::ProfileDriftReport both_empty =
      prismd::AnalyzeProfileDrift({}, {});
  Require(both_empty.total_profiles == 0, "both-empty total_profiles == 0");
  Require(both_empty.clean_profiles == 0, "both-empty clean_profiles == 0");
  Require(both_empty.drifted_profiles == 0, "both-empty drifted_profiles == 0");
  Require(both_empty.unknown_anchor_count == 0,
          "both-empty unknown_anchor_count == 0");
  Require(both_empty.os_mismatch_count == 0,
          "both-empty os_mismatch_count == 0");
  Require(both_empty.duplicate_seed_count == 0,
          "both-empty duplicate_seed_count == 0");
  Require(both_empty.findings.empty(), "both-empty findings must be empty");
  Require(
      prismd::ProfileDriftReportToJson(both_empty) ==
          R"({"total_profiles":0,"clean_profiles":0,"drifted_profiles":0,"unknown_anchor_count":0,"os_mismatch_count":0,"duplicate_seed_count":0,"findings":[]})",
      "both-empty drift JSON must match canonical schema");

  // All-deleted profiles with broken/duplicate/mismatched anchors
  const std::vector<prismd::ProfileRecord> deleted_only = {
      MakeProfile("d-1", "macOS Deleted", "anchor-win-01", "chromium", true),
      MakeProfile("d-2", "Win Deleted", "anchor-win-01", "chromium", true),
      MakeProfile("d-3", "Ghost Deleted", "anchor-ghost", "gecko", true),
  };
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-win-01", "windows"),
  };
  const prismd::ProfileDriftReport del_report =
      prismd::AnalyzeProfileDrift(deleted_only, anchors);
  Require(del_report.total_profiles == 0,
          "all-deleted store must report 0 total_profiles");
  Require(del_report.clean_profiles == 0 && del_report.drifted_profiles == 0,
          "all-deleted store must report 0 clean and 0 drifted");
  Require(del_report.findings.empty(),
          "all-deleted store must emit no findings");

  // Multiple active profiles with empty anchor_id must NOT trigger
  // UNKNOWN_ANCHOR or DUPLICATE_HARDWARE_SEED
  const std::vector<prismd::ProfileRecord> unbound_profiles = {
      MakeProfile("u-1", "Windows Unbound", ""),
      MakeProfile("u-2", "macOS Unbound", ""),
      MakeProfile("u-3", "Linux Unbound", ""),
  };
  const prismd::ProfileDriftReport unbound_report =
      prismd::AnalyzeProfileDrift(unbound_profiles, {});
  Require(unbound_report.total_profiles == 3,
          "unbound store total_profiles == 3");
  Require(unbound_report.clean_profiles == 3,
          "unbound profiles must be counted clean by drift analyzer");
  Require(unbound_report.drifted_profiles == 0,
          "empty anchor_id must not trigger duplicate seed or unknown anchor");
  Require(unbound_report.findings.empty(),
          "unbound profiles must emit no drift findings");
}

void TestDriftOsAliasesTokenizationAndFallback() {
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("a-win", "WIN64"),
      MakeAnchor("a-mac", "OSX"),
      MakeAnchor("a-lin", "Fedora"),
      MakeAnchor("a-and", "Android"),
      MakeAnchor("a-ios", "iPadOS"),
      MakeAnchor("a-empty-os", ""),
      MakeAnchor("a-custom", "FreeBSD"),
      // Duplicate anchor_id with conflicting OS: first catalog entry must win
      MakeAnchor("a-win", "macos"),
      // Empty anchor_id in catalog must be ignored
      MakeAnchor("", "linux"),
  };

  // All valid matches + non-matching substring tokens ("windowed", "macaroni")
  const std::vector<prismd::ProfileRecord> valid_profiles = {
      MakeProfile("v-1", "win32_worker", "a-win"),
      MakeProfile("v-2", "DARWIN-studio", "a-mac"),
      MakeProfile("v-3", "debian/node", "a-lin"),
      MakeProfile("v-4", "ANDROID.phone", "a-and"),
      MakeProfile("v-5", "ios tablet", "a-ios"),
      MakeProfile("v-6", "macOS on empty anchor OS", "a-empty-os"),
      MakeProfile("v-7", "windowed macaroni arch", "a-custom"),
  };
  const prismd::ProfileDriftReport valid_report =
      prismd::AnalyzeProfileDrift(valid_profiles, anchors);
  Require(valid_report.total_profiles == 7, "valid_report total_profiles == 7");
  Require(valid_report.clean_profiles == 7,
          "all 7 alias/non-token/empty-os profiles must be clean");
  Require(valid_report.drifted_profiles == 0,
          "valid_report drifted_profiles == 0");
  Require(valid_report.findings.empty(), "valid_report must have no findings");

  // Name precedence over anchor_id vs fallback to anchor_id when name is neutral
  const std::vector<prismd::HardwareAnchor> fallback_anchors = {
      MakeAnchor("anchor-mac-01", "windows"),
      MakeAnchor("anchor-ios-02", "android"),
  };
  const std::vector<prismd::ProfileRecord> fallback_profiles = {
      // Name says "win10" -> overrides "mac" token in anchor_id -> matches
      // anchor's "windows" OS -> clean
      MakeProfile("f-1", "win10_override", "anchor-mac-01"),
      // Neutral name -> falls back to anchor_id ("ios") -> differs from
      // anchor's "android" OS -> OS_MISMATCH
      MakeProfile("f-2", "Neutral Fleet Node", "anchor-ios-02"),
  };
  const prismd::ProfileDriftReport fb_report =
      prismd::AnalyzeProfileDrift(fallback_profiles, fallback_anchors);
  Require(fb_report.total_profiles == 2, "fallback total_profiles == 2");
  Require(fb_report.clean_profiles == 1,
          "name OS token must take precedence over anchor_id token");
  Require(fb_report.drifted_profiles == 1,
          "neutral name must fall back to anchor_id OS token");
  Require(fb_report.os_mismatch_count == 1, "expected 1 OS_MISMATCH");
  Require(fb_report.findings.size() == 1 &&
              fb_report.findings[0].profile_id == "f-2" &&
              fb_report.findings[0].code == "OS_MISMATCH" &&
              fb_report.findings[0].detail.find("'ios'") != std::string::npos &&
              fb_report.findings[0].detail.find("'android'") !=
                  std::string::npos,
          "fallback finding should report 'ios' vs 'android'");
}

void TestDriftCompoundUnknownDuplicateAndSelfPeerEdgeCase() {
  // Two profiles sharing the SAME unknown anchor_id -> each gets both
  // UNKNOWN_ANCHOR and DUPLICATE_HARDWARE_SEED, but drifted_profiles counts
  // each profile only once.
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-b", "Node B", "anchor-unknown-z"),
      MakeProfile("p-a", "Node A", "anchor-unknown-z"),
      // Two records with identical profile_id sharing an anchor: peer list is
      // empty because JoinPeerIds skips self_id.
      MakeProfile("dup-id", "Twin 1", "anchor-known-a"),
      MakeProfile("dup-id", "Twin 2", "anchor-known-a"),
  };
  const std::vector<prismd::HardwareAnchor> anchors = {
      MakeAnchor("anchor-known-a", "linux"),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, anchors);
  Require(report.total_profiles == 4, "compound total_profiles == 4");
  Require(report.clean_profiles == 0, "compound clean_profiles == 0");
  Require(report.drifted_profiles == 4,
          "drifted_profiles must deduplicate multi-finding profiles");
  Require(report.clean_profiles + report.drifted_profiles ==
              report.total_profiles,
          "clean + drifted must equal total_profiles");
  Require(report.unknown_anchor_count == 2,
          "2 profiles with unknown anchor -> unknown_anchor_count == 2");
  Require(report.os_mismatch_count == 0, "os_mismatch_count == 0");
  Require(report.duplicate_seed_count == 4,
          "two groups of 2 -> duplicate_seed_count == 4");
  Require(report.findings.size() == 6,
          "2 UNKNOWN_ANCHOR + 4 DUPLICATE_HARDWARE_SEED == 6 findings");

  // Verify duplicate findings are emitted in anchor_id ascending order
  // ("anchor-known-a" before "anchor-unknown-z") and self-peer omits "(peers:"
  std::vector<prismd::DriftFinding> dup_findings;
  for (const auto& f : report.findings) {
    if (f.code == "DUPLICATE_HARDWARE_SEED") {
      dup_findings.push_back(f);
    }
  }
  Require(dup_findings.size() == 4, "expected 4 duplicate findings");
  Require(dup_findings[0].detail ==
              "Hardware anchor/seed 'anchor-known-a' is shared across 2 profiles.",
          "identical profile_id twins must omit empty peer list");
  Require(dup_findings[1].detail ==
              "Hardware anchor/seed 'anchor-known-a' is shared across 2 profiles.",
          "second twin must also omit empty peer list");
  Require(dup_findings[2].detail.find("anchor-unknown-z") != std::string::npos &&
              dup_findings[2].detail.find("(peers: p-a)") != std::string::npos,
          "p-b duplicate finding must list p-a as peer");
  Require(dup_findings[3].detail.find("anchor-unknown-z") != std::string::npos &&
              dup_findings[3].detail.find("(peers: p-b)") != std::string::npos,
          "p-a duplicate finding must list p-b as peer");
}

void TestDriftControlCharJsonEscaping() {
  const std::string all_ctrl = MakeAllControlCharsString();
  const std::string expected_esc = ExpectedAllControlCharsEscaped();

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("id-" + all_ctrl, "name-" + all_ctrl, "anc-" + all_ctrl),
  };

  const prismd::ProfileDriftReport report =
      prismd::AnalyzeProfileDrift(profiles, {});
  Require(report.findings.size() == 1, "expected 1 UNKNOWN_ANCHOR finding");

  const std::string json = prismd::ProfileDriftReportToJson(report);
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "drift JSON must be wrapped in braces");
  Require(!HasRawControlChars(json),
          "ProfileDriftReportToJson must never emit raw control chars < 0x20");
  Require(json.find("\"profile_id\":\"id-") != std::string::npos,
          "profile_id must be present and sanitized/escaped in drift JSON");
  Require(json.find("\"profile_name\":\"name-") != std::string::npos,
          "profile_name must be present and sanitized/escaped in drift JSON");
  Require(json.find("\\\"") != std::string::npos &&
              json.find("\\\\") != std::string::npos,
          "drift JSON must escape quotes and backslashes");

  // Also verify ProfileDriftReportToJson directly escapes raw control bytes.
  prismd::ProfileDriftReport direct_report;
  prismd::DriftFinding raw_finding;
  raw_finding.profile_id = "id-" + all_ctrl;
  raw_finding.profile_name = "name-" + all_ctrl;
  raw_finding.code = "UNKNOWN_ANCHOR";
  raw_finding.detail = "anc-" + all_ctrl;
  direct_report.findings.push_back(raw_finding);
  const std::string direct_json = prismd::ProfileDriftReportToJson(direct_report);
  Require(!HasRawControlChars(direct_json) && direct_json.find(expected_esc) != std::string::npos,
          "ProfileDriftReportToJson must escape all control chars on direct struct");
}

void TestDriftDeterminism() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-3", "macOS Shared", "anchor-win-01"),
      MakeProfile("p-1", "Windows Shared", "anchor-win-01"),
      MakeProfile("p-2", "Ghost Node", "anchor-missing-02"),
      MakeProfile("p-4", "Ubuntu Clean", "anchor-lin-03"),
      MakeProfile("p-del", "Deleted Noise", "anchor-win-01", "gecko", true),
  };

  const std::vector<prismd::HardwareAnchor> anchors_a = {
      MakeAnchor("anchor-win-01", "windows"),
      MakeAnchor("anchor-lin-03", "linux"),
  };
  const std::vector<prismd::HardwareAnchor> anchors_b = {
      MakeAnchor("anchor-lin-03", "linux"),
      MakeAnchor("anchor-win-01", "windows"),
  };

  const std::string json_1 = prismd::ProfileDriftReportToJson(
      prismd::AnalyzeProfileDrift(profiles, anchors_a));
  const std::string json_2 = prismd::ProfileDriftReportToJson(
      prismd::AnalyzeProfileDrift(profiles, anchors_a));
  const std::string json_3 = prismd::ProfileDriftReportToJson(
      prismd::AnalyzeProfileDrift(profiles, anchors_b));

  Require(json_1 == json_2,
          "repeated AnalyzeProfileDrift calls must be byte-for-byte identical");
  Require(json_1 == json_3,
          "anchor catalog ordering (unique IDs) must not affect drift output");
}

void TestHygieneEmptyStoresAndDeduplication() {
  // Empty profiles with valid/invalid audit and extraneous anchors/relays
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-1", "windows"),
      MakeAnchor("anchor-1", "windows"),  // duplicate
      MakeAnchor("", "linux"),            // empty ignored
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-ghost", 18081),
      MakeRelay("", 18082),
  };

  const prismd::FleetHygieneReport empty_ok = prismd::ComputeFleetHygieneScore(
      {}, anchors, relays, /*audit_chain_valid=*/true);
  Require(empty_ok.score == 100 && empty_ok.grade == "A",
          "empty fleet with valid audit must score 100 (A)");
  Require(empty_ok.total_profiles == 0 && empty_ok.valid_anchor_profiles == 0 &&
              empty_ok.proxied_profiles == 0,
          "empty fleet counts must all be 0");
  Require(empty_ok.recommendations.empty(),
          "empty healthy fleet must have no recommendations");

  const prismd::FleetHygieneReport empty_bad = prismd::ComputeFleetHygieneScore(
      {}, anchors, relays, /*audit_chain_valid=*/false);
  Require(empty_bad.score == 60 && empty_bad.grade == "D",
          "empty fleet with broken audit must score 60 (D)");
  Require(empty_bad.recommendations.size() == 1,
          "empty fleet with broken audit must emit 1 recommendation");

  // Duplicate relays for same profile_id must not over-count proxied_profiles,
  // and empty profile.id must not match empty relay.profile_id.
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "Active One", "anchor-1"),
      MakeProfile("", "Empty Id Profile", "anchor-1"),
      MakeProfile("p-del", "Deleted Profile", "anchor-missing", "gecko", true),
  };
  const std::vector<prismd::ProxyRelayInfo> dup_relays = {
      MakeRelay("p-1", 18081),
      MakeRelay("p-1", 18082),
      MakeRelay("p-1", 18083),
      MakeRelay("", 18084),
      MakeRelay("p-del", 18085),
  };

  const prismd::FleetHygieneReport dedup = prismd::ComputeFleetHygieneScore(
      profiles, anchors, dup_relays, /*audit_chain_valid=*/true);
  Require(dedup.total_profiles == 2, "deleted profile must be excluded");
  Require(dedup.valid_anchor_profiles == 2, "both active profiles have valid anchor");
  Require(dedup.proxied_profiles == 1,
          "duplicate relays must not double-count and empty profile.id must not match");
  Require(dedup.proxied_profiles <= dedup.total_profiles,
          "proxied_profiles must never exceed total_profiles");
  Require(dedup.score == 90 && dedup.grade == "A",
          "1 of 2 unproxied -> -10 penalty -> score 90 (A)");
  Require(dedup.recommendations.size() == 1,
          "expected 1 proxy recommendation");
}

void TestHygieneScoreClampingTruncationAndExactGradeBoundaries() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anchor-ok", "windows"),
  };

  // Build an N-profile fleet with exact invalid_anchors and unproxied counts
  auto eval_fleet = [&](std::size_t count, std::size_t invalid_anchors,
                        std::size_t unproxied, bool audit_valid) {
    std::vector<prismd::ProfileRecord> profiles;
    std::vector<prismd::ProxyRelayInfo> relays;
    profiles.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
      const std::string pid = "p-" + std::to_string(i);
      const std::string aid =
          (i < invalid_anchors) ? "anchor-bad" : "anchor-ok";
      profiles.push_back(MakeProfile(pid, "Prof " + std::to_string(i), aid));
      if (i >= unproxied) {
        relays.push_back(
            MakeRelay(pid, static_cast<std::uint16_t>(20000U + (i % 1000U))));
      }
    }
    return prismd::ComputeFleetHygieneScore(profiles, anchors, relays,
                                            audit_valid);
  };

  // Exact grade transitions using 100 profiles:
  // anchor_penalty = (40 * invalid) / 100, proxy_penalty = (20 * unproxied) / 100
  const auto r100 = eval_fleet(100, 0, 0, true);
  Require(r100.score == 100 && r100.grade == "A", "100 -> A");

  const auto r90 = eval_fleet(100, 25, 0, true);  // 100 - 10 = 90
  Require(r90.score == 90 && r90.grade == "A", "90 -> A");

  const auto r89 = eval_fleet(100, 28, 0, true);  // 100 - 11 = 89
  Require(r89.score == 89 && r89.grade == "B", "89 -> B");

  const auto r80 = eval_fleet(100, 50, 0, true);  // 100 - 20 = 80
  Require(r80.score == 80 && r80.grade == "B", "80 -> B");

  const auto r79 = eval_fleet(100, 53, 0, true);  // 100 - 21 = 79
  Require(r79.score == 79 && r79.grade == "C", "79 -> C");

  const auto r70 = eval_fleet(100, 75, 0, true);  // 100 - 30 = 70
  Require(r70.score == 70 && r70.grade == "C", "70 -> C");

  const auto r69 = eval_fleet(100, 78, 0, true);  // 100 - 31 = 69
  Require(r69.score == 69 && r69.grade == "D", "69 -> D");

  const auto r60 = eval_fleet(100, 100, 0, true);  // 100 - 40 = 60
  Require(r60.score == 60 && r60.grade == "D", "60 -> D");

  const auto r59 = eval_fleet(100, 100, 5, true);  // 100 - 40 - 1 = 59
  Require(r59.score == 59 && r59.grade == "F", "59 -> F");

  // Worst case on large fleet (500 profiles): 100 - 40 - 40 - 20 = 0, clamped
  // within [0, 100]
  const auto r0 = eval_fleet(500, 500, 500, false);
  Require(r0.score == 0 && r0.grade == "F", "worst-case large fleet -> 0 (F)");
  Require(r0.score >= 0 && r0.score <= 100, "score must stay clamped in [0,100]");
  Require(r0.recommendations.size() == 3,
          "worst-case fleet must emit all 3 recommendations");

  // Integer truncation edge case: 1 of 100 invalid anchor & 1 of 100 unproxied
  // truncates both penalties to 0, yet still emits both recommendations!
  const auto trunc_zero = eval_fleet(100, 1, 1, true);
  Require(trunc_zero.score == 100 && trunc_zero.grade == "A",
          "1% invalid/unproxied truncates integer penalties to 0 -> score 100 (A)");
  Require(trunc_zero.recommendations.size() == 2,
          "non-zero invalid/unproxied counts must still emit recommendations even when penalty truncates to 0");

  // 3-profile integer truncation: (40*1)/3 = 13, (20*1)/3 = 6 -> 100 - 19 = 81
  const auto trunc_three = eval_fleet(3, 1, 1, true);
  Require(trunc_three.score == 81 && trunc_three.grade == "B",
          "3-profile integer truncation should yield exact score 81 (B)");
}

void TestHygieneControlCharJsonEscaping() {
  const std::string all_ctrl = MakeAllControlCharsString();
  const std::string expected_esc = ExpectedAllControlCharsEscaped();

  prismd::FleetHygieneReport custom;
  custom.score = 42;
  custom.grade = "G-" + all_ctrl;
  custom.total_profiles = 7;
  custom.valid_anchor_profiles = 5;
  custom.proxied_profiles = 3;
  custom.audit_chain_valid = false;
  custom.recommendations.push_back("rec1-" + all_ctrl);
  custom.recommendations.push_back("rec2-plain");

  const std::string json = prismd::FleetHygieneToJson(custom);
  Require(!json.empty() && json.front() == '{' && json.back() == '}',
          "hygiene JSON must be wrapped in braces");
  Require(!HasRawControlChars(json),
          "FleetHygieneToJson must never emit raw control chars < 0x20");
  Require(json == "{\"score\":42,\"grade\":\"G-" + expected_esc +
                      "\",\"total_profiles\":7,\"valid_anchor_profiles\":5,"
                      "\"proxied_profiles\":3,\"audit_chain_valid\":false,"
                      "\"recommendations\":[\"rec1-" +
                      expected_esc + "\",\"rec2-plain\"]}",
          "FleetHygieneToJson must escape all 0x00..0x1f control chars, quote, and backslash");
}

void TestHygieneDeterminismAcrossInputPermutations() {
  const std::vector<prismd::ProfileRecord> profiles_a = {
      MakeProfile("p-1", "One", "anchor-1"),
      MakeProfile("p-2", "Two", "anchor-missing"),
      MakeProfile("p-3", "Three", "anchor-2"),
      MakeProfile("p-4", "Four", ""),
      MakeProfile("p-del", "Five", "anchor-bad", "gecko", true),
  };
  std::vector<prismd::ProfileRecord> profiles_b = profiles_a;
  std::reverse(profiles_b.begin(), profiles_b.end());

  const std::vector<prismd::AnchorSummary> anchors_a = {
      MakeAnchor("anchor-1", "windows"),
      MakeAnchor("anchor-2", "macos"),
  };
  const std::vector<prismd::AnchorSummary> anchors_b = {
      MakeAnchor("anchor-2", "macos"),
      MakeAnchor("anchor-1", "windows"),
  };

  const std::vector<prismd::ProxyRelayInfo> relays_a = {
      MakeRelay("p-1", 18101),
      MakeRelay("p-3", 18103),
  };
  const std::vector<prismd::ProxyRelayInfo> relays_b = {
      MakeRelay("p-3", 18103),
      MakeRelay("p-1", 18101),
  };

  const std::string json_a = prismd::FleetHygieneToJson(
      prismd::ComputeFleetHygieneScore(profiles_a, anchors_a, relays_a, false));
  const std::string json_b = prismd::FleetHygieneToJson(
      prismd::ComputeFleetHygieneScore(profiles_b, anchors_b, relays_b, false));
  const std::string json_c = prismd::FleetHygieneToJson(
      prismd::ComputeFleetHygieneScore(profiles_a, anchors_a, relays_a, false));

  Require(json_a == json_b,
          "FleetHygieneScore must be invariant to profile, anchor, and relay ordering");
  Require(json_a == json_c,
          "repeated ComputeFleetHygieneScore calls must be byte-for-byte identical");
}

}  // namespace

int main() {
  TestDriftEmptyStoresAndDeletedOnly();
  TestDriftOsAliasesTokenizationAndFallback();
  TestDriftCompoundUnknownDuplicateAndSelfPeerEdgeCase();
  TestDriftControlCharJsonEscaping();
  TestDriftDeterminism();

  TestHygieneEmptyStoresAndDeduplication();
  TestHygieneScoreClampingTruncationAndExactGradeBoundaries();
  TestHygieneControlCharJsonEscaping();
  TestHygieneDeterminismAcrossInputPermutations();

  std::cout << R"({"suite":"prismd_drift_and_hygiene_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
