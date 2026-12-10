// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Profile Health Score Calculator and Hardware
// Capture Matrix Aggregator

#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "capture_matrix.h"
#include "profile_health_score.h"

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
                                 const std::string& os_family,
                                 const std::string& gpu_renderer,
                                 const std::string& timezone = "UTC") {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = timezone;
  return anchor;
}

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 uint16_t local_port = 18080) {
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

prismd::SnapshotRecord MakeSnapshot(const std::string& snapshot_id,
                                    const std::string& profile_id,
                                    const std::string& label) {
  prismd::SnapshotRecord snap;
  snap.snapshot_id = snapshot_id;
  snap.profile_id = profile_id;
  snap.label = label;
  snap.created_at = "2026-12-07T00:00:00Z";
  snap.sha256 =
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  return snap;
}

void TestProfileHealthScorePerfectProfile() {
  const prismd::ProfileRecord profile =
      MakeProfile("p-perf-1", "Vault Alpha", "anc-win-01", false, "chromium");
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-mac-01", "macos", "Apple M3 Max"),
      MakeAnchor("anc-win-01", "windows", "NVIDIA GeForce RTX 4080"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-other", 18081),
      MakeRelay("p-perf-1", 18082),
  };
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("snap-1", "p-perf-1", "baseline"),
  };

  const prismd::ProfileHealthScore report = prismd::ComputeProfileHealthScore(
      profile, anchors, relays, snapshots, true);

  Require(report.profile_id == "p-perf-1", "profile_id should match");
  Require(report.profile_name == "Vault Alpha", "profile_name should match");
  Require(report.score == 100, "perfect profile score should be 100");
  Require(report.grade == "A", "perfect profile grade should be A");
  Require(report.anchor_valid, "perfect profile anchor_valid should be true");
  Require(report.relay_active, "perfect profile relay_active should be true");
  Require(report.has_snapshot, "perfect profile has_snapshot should be true");
  Require(report.engine_registered,
          "perfect profile engine_registered should be true");
  Require(report.factors.empty(),
          "perfect profile should have zero penalty factors");
}

void TestProfileHealthScoreDeletedProfile() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-01", "windows", "NVIDIA GeForce RTX 4080"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-del-1", 18083),
  };
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("snap-1", "p-del-1", "pre-delete"),
  };

  // Deleted profile with all other health signals intact
  const prismd::ProfileRecord deleted_clean =
      MakeProfile("p-del-1", "Archived", "anc-win-01", true, "chromium");
  const prismd::ProfileHealthScore report = prismd::ComputeProfileHealthScore(
      deleted_clean, anchors, relays, snapshots, true);

  Require(report.score == 0, "deleted profile score should be 0");
  Require(report.grade == "F", "deleted profile grade should be F");
  Require(report.anchor_valid, "anchor_valid should remain true");
  Require(report.relay_active, "relay_active should remain true");
  Require(report.has_snapshot, "has_snapshot should remain true");
  Require(report.engine_registered, "engine_registered should remain true");
  Require(report.factors.size() == 1,
          "deleted profile with healthy resources should have 1 factor");
  Require(report.factors[0].code == "PROFILE_DELETED",
          "deleted factor code should be PROFILE_DELETED");
  Require(report.factors[0].delta == -100,
          "deleted factor delta should be -100");
  Require(report.factors[0].detail == "Profile is marked deleted.",
          "deleted factor detail should match");

  // Deleted profile combined with all other penalties clamps score to 0
  const prismd::ProfileRecord deleted_all_bad =
      MakeProfile("p-del-2", "Purged", "anc-missing", true, "gecko");
  const prismd::ProfileHealthScore worst =
      prismd::ComputeProfileHealthScore(deleted_all_bad, {}, {}, {}, false);

  Require(worst.score == 0, "score must clamp at 0 when total penalty > 100");
  Require(worst.grade == "F", "clamped zero score grade should be F");
  Require(worst.factors.size() == 5,
          "all five penalty factors should be recorded");
  Require(worst.factors[0].code == "PROFILE_DELETED" &&
              worst.factors[0].delta == -100,
          "factor 0 should be PROFILE_DELETED (-100)");
  Require(worst.factors[1].code == "INVALID_ANCHOR" &&
              worst.factors[1].delta == -40,
          "factor 1 should be INVALID_ANCHOR (-40)");
  Require(worst.factors[2].code == "NO_PROXY_RELAY" &&
              worst.factors[2].delta == -25,
          "factor 2 should be NO_PROXY_RELAY (-25)");
  Require(worst.factors[3].code == "NO_SNAPSHOTS" &&
              worst.factors[3].delta == -15,
          "factor 3 should be NO_SNAPSHOTS (-15)");
  Require(worst.factors[4].code == "ENGINE_UNREGISTERED" &&
              worst.factors[4].delta == -20,
          "factor 4 should be ENGINE_UNREGISTERED (-20)");
}

void TestProfileHealthScorePartialPenalties() {
  const prismd::ProfileRecord base_profile =
      MakeProfile("p-part-1", "Ops Profile", "anc-lin-01", false, "chromium");
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-lin-01", "linux", "Intel Iris Xe"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-part-1", 18084),
  };
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("snap-1", "p-part-1", "init"),
  };

  // 1. Invalid anchor only: -40 -> score 60, grade D
  {
    const prismd::ProfileRecord bad_anchor =
        MakeProfile("p-part-1", "Ops Profile", "anc-unknown", false);
    const prismd::ProfileHealthScore r = prismd::ComputeProfileHealthScore(
        bad_anchor, anchors, relays, snapshots, true);
    Require(r.score == 60, "invalid anchor penalty should yield score 60");
    Require(r.grade == "D", "score 60 should map to grade D");
    Require(!r.anchor_valid && r.relay_active && r.has_snapshot &&
                r.engine_registered,
            "only anchor_valid should be false");
    Require(r.factors.size() == 1 && r.factors[0].code == "INVALID_ANCHOR" &&
                r.factors[0].delta == -40,
            "INVALID_ANCHOR (-40) factor should be emitted");
  }

  // Empty anchor_id should never match even if an anchor has empty id
  {
    const prismd::ProfileRecord empty_anchor =
        MakeProfile("p-part-1", "Ops Profile", "", false);
    const std::vector<prismd::AnchorSummary> empty_id_anchors = {
        MakeAnchor("", "linux", "Intel Iris Xe"),
    };
    const prismd::ProfileHealthScore r = prismd::ComputeProfileHealthScore(
        empty_anchor, empty_id_anchors, relays, snapshots, true);
    Require(!r.anchor_valid && r.score == 60,
            "empty profile anchor_id must be treated as invalid");
  }

  // 2. No relay only: -25 -> score 75, grade C
  {
    const std::vector<prismd::ProxyRelayInfo> other_relays = {
        MakeRelay("p-different", 18085),
    };
    const prismd::ProfileHealthScore r = prismd::ComputeProfileHealthScore(
        base_profile, anchors, other_relays, snapshots, true);
    Require(r.score == 75, "no relay penalty should yield score 75");
    Require(r.grade == "C", "score 75 should map to grade C");
    Require(r.anchor_valid && !r.relay_active && r.has_snapshot &&
                r.engine_registered,
            "only relay_active should be false");
    Require(r.factors.size() == 1 && r.factors[0].code == "NO_PROXY_RELAY" &&
                r.factors[0].delta == -25,
            "NO_PROXY_RELAY (-25) factor should be emitted");
  }

  // Empty profile id should never match even if a relay has empty profile_id
  {
    const prismd::ProfileRecord empty_id_profile =
        MakeProfile("", "Nameless", "anc-lin-01", false);
    const std::vector<prismd::ProxyRelayInfo> empty_id_relays = {
        MakeRelay("", 18086),
    };
    const prismd::ProfileHealthScore r = prismd::ComputeProfileHealthScore(
        empty_id_profile, anchors, empty_id_relays, snapshots, true);
    Require(!r.relay_active && r.score == 75,
            "empty profile id must not match relay");
  }

  // 3. No snapshot only: -15 -> score 85, grade B
  {
    const prismd::ProfileHealthScore r = prismd::ComputeProfileHealthScore(
        base_profile, anchors, relays, {}, true);
    Require(r.score == 85, "no snapshot penalty should yield score 85");
    Require(r.grade == "B", "score 85 should map to grade B");
    Require(r.anchor_valid && r.relay_active && !r.has_snapshot &&
                r.engine_registered,
            "only has_snapshot should be false");
    Require(r.factors.size() == 1 && r.factors[0].code == "NO_SNAPSHOTS" &&
                r.factors[0].delta == -15,
            "NO_SNAPSHOTS (-15) factor should be emitted");
  }

  // 4. Unregistered engine only: -20 -> score 80, grade B
  {
    const prismd::ProfileHealthScore r = prismd::ComputeProfileHealthScore(
        base_profile, anchors, relays, snapshots, false);
    Require(r.score == 80, "unregistered engine penalty should yield score 80");
    Require(r.grade == "B", "score 80 should map to grade B");
    Require(r.anchor_valid && r.relay_active && r.has_snapshot &&
                !r.engine_registered,
            "only engine_registered should be false");
    Require(r.factors.size() == 1 &&
                r.factors[0].code == "ENGINE_UNREGISTERED" &&
                r.factors[0].delta == -20,
            "ENGINE_UNREGISTERED (-20) factor should be emitted");
  }

  // 5. Combined partial penalties: no relay (-25) + no snapshot (-15) -> 60 (D)
  {
    const prismd::ProfileHealthScore r =
        prismd::ComputeProfileHealthScore(base_profile, anchors, {}, {}, true);
    Require(r.score == 60, "combined -25 and -15 should yield score 60");
    Require(r.grade == "D", "score 60 should map to grade D");
    Require(r.factors.size() == 2, "should emit 2 factors");
    Require(r.factors[0].code == "NO_PROXY_RELAY" && r.factors[0].delta == -25,
            "first factor should be NO_PROXY_RELAY");
    Require(r.factors[1].code == "NO_SNAPSHOTS" && r.factors[1].delta == -15,
            "second factor should be NO_SNAPSHOTS");
  }

  // 6. All four non-delete penalties: -40 -25 -15 -20 = -100 -> 0 (F)
  {
    const prismd::ProfileHealthScore r =
        prismd::ComputeProfileHealthScore(base_profile, {}, {}, {}, false);
    Require(r.score == 0, "all four non-delete penalties should yield score 0");
    Require(r.grade == "F", "score 0 should map to grade F");
    Require(r.factors.size() == 4, "should emit 4 factors");
    Require(r.factors[0].code == "INVALID_ANCHOR" && r.factors[0].delta == -40,
            "factor 0 should be INVALID_ANCHOR");
    Require(r.factors[1].code == "NO_PROXY_RELAY" && r.factors[1].delta == -25,
            "factor 1 should be NO_PROXY_RELAY");
    Require(r.factors[2].code == "NO_SNAPSHOTS" && r.factors[2].delta == -15,
            "factor 2 should be NO_SNAPSHOTS");
    Require(r.factors[3].code == "ENGINE_UNREGISTERED" &&
                r.factors[3].delta == -20,
            "factor 3 should be ENGINE_UNREGISTERED");
  }
}

void TestProfileHealthScoreToJson() {
  // Perfect profile canonical JSON
  const prismd::ProfileRecord profile =
      MakeProfile("p-json-1", "Primary", "anc-1", false, "chromium");
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-1", "windows", "NVIDIA RTX 4090"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-json-1", 18090),
  };
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("s-1", "p-json-1", "base"),
  };

  const prismd::ProfileHealthScore perfect = prismd::ComputeProfileHealthScore(
      profile, anchors, relays, snapshots, true);
  Require(
      prismd::ProfileHealthScoreToJson(perfect) ==
          R"({"profile_id":"p-json-1","profile_name":"Primary","score":100,"grade":"A","anchor_valid":true,"relay_active":true,"has_snapshot":true,"engine_registered":true,"factors":[]})",
      "perfect ProfileHealthScoreToJson should match canonical JSON");

  // Penalized profile canonical JSON (no relay + no snapshot)
  const prismd::ProfileHealthScore partial =
      prismd::ComputeProfileHealthScore(profile, anchors, {}, {}, true);
  Require(
      prismd::ProfileHealthScoreToJson(partial) ==
          R"({"profile_id":"p-json-1","profile_name":"Primary","score":60,"grade":"D","anchor_valid":true,"relay_active":false,"has_snapshot":false,"engine_registered":true,"factors":[{"code":"NO_PROXY_RELAY","delta":-25,"detail":"No active loopback proxy relay is bound to this profile."},{"code":"NO_SNAPSHOTS","delta":-15,"detail":"Profile has no recorded recovery snapshots."}]})",
      "penalized ProfileHealthScoreToJson should match canonical JSON");

  // JSON escaping of quotes, backslashes, and control characters
  prismd::ProfileHealthScore custom{};
  custom.profile_id = "id\"\\1";
  custom.profile_name = "name\b\f\n\r\t";
  custom.profile_name.push_back('\x07');
  custom.score = 40;
  custom.grade = "F";
  custom.anchor_valid = false;
  custom.relay_active = true;
  custom.has_snapshot = false;
  custom.engine_registered = false;
  prismd::HealthFactor f{};
  f.code = "CODE\"\\X";
  f.delta = -60;
  f.detail = "det\t\n";
  f.detail.push_back('\x03');
  custom.factors.push_back(f);

  Require(
      prismd::ProfileHealthScoreToJson(custom) ==
          R"({"profile_id":"id\"\\1","profile_name":"name\b\f\n\r\t\u0007","score":40,"grade":"F","anchor_valid":false,"relay_active":true,"has_snapshot":false,"engine_registered":false,"factors":[{"code":"CODE\"\\X","delta":-60,"detail":"det\t\n\u0003"}]})",
      "ProfileHealthScoreToJson must escape quotes, backslashes, and control chars");
}

void TestCaptureMatrixEmptyAnchors() {
  const prismd::CaptureMatrixReport report = prismd::BuildCaptureMatrix({});

  Require(report.total_captures == 0, "empty total_captures should be 0");
  Require(report.os_count == 0, "empty os_count should be 0");
  Require(report.vendor_count == 0, "empty vendor_count should be 0");
  Require(report.by_os.empty(), "empty by_os should be empty");
  Require(report.by_vendor.empty(), "empty by_vendor should be empty");
  Require(report.cells.empty(), "empty cells should be empty");

  Require(
      prismd::CaptureMatrixToJson(report) ==
          R"({"total_captures":0,"os_count":0,"vendor_count":0,"by_os":{},"by_vendor":{},"cells":[]})",
      "empty CaptureMatrixToJson should match canonical JSON");
}

void TestCaptureMatrixMultiOsVendorAndDeterministicOrder() {
  // Deliberately unsorted input covering all 7 vendor buckets and 4 OS families
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("a1", "windows",
                 "ANGLE (NVIDIA, NVIDIA GeForce RTX 4090 Direct3D11)"),
      MakeAnchor("a2", "windows", "AMD Radeon RX 7900 XTX"),
      MakeAnchor("a3", "macos", "Apple M3 Max"),
      MakeAnchor("a4", "android", "Adreno (TM) 740"),
      MakeAnchor("a5", "android", "Qualcomm Adreno 650"),
      MakeAnchor("a6", "android", "Mali-G715"),
      MakeAnchor("a7", "linux", "ARM Immortalis-G715"),
      MakeAnchor("a8", "linux", "Mesa Intel(R) Iris(R) Xe Graphics"),
      MakeAnchor("a9", "macos", "Radeon Pro 5500M"),
      MakeAnchor("a10", "linux", "Google SwiftShader"),
      MakeAnchor("a11", "windows", "NVIDIA GeForce RTX 3080"),
      MakeAnchor("a12", "linux", ""),
  };

  const prismd::CaptureMatrixReport report = prismd::BuildCaptureMatrix(anchors);

  Require(report.total_captures == 12, "total_captures should be 12");
  Require(report.os_count == 4, "os_count should be 4");
  Require(report.vendor_count == 7, "vendor_count should be 7");

  // Verify by_os counts
  Require(report.by_os.size() == 4, "by_os should have 4 entries");
  Require(report.by_os.at("android") == 3, "android count should be 3");
  Require(report.by_os.at("linux") == 4, "linux count should be 4");
  Require(report.by_os.at("macos") == 2, "macos count should be 2");
  Require(report.by_os.at("windows") == 3, "windows count should be 3");

  // Verify by_vendor counts
  Require(report.by_vendor.size() == 7, "by_vendor should have 7 entries");
  Require(report.by_vendor.at("adreno") == 2, "adreno count should be 2");
  Require(report.by_vendor.at("amd") == 2, "amd count should be 2");
  Require(report.by_vendor.at("apple") == 1, "apple count should be 1");
  Require(report.by_vendor.at("intel") == 1, "intel count should be 1");
  Require(report.by_vendor.at("mali") == 2, "mali count should be 2");
  Require(report.by_vendor.at("nvidia") == 2, "nvidia count should be 2");
  Require(report.by_vendor.at("other") == 2, "other count should be 2");

  // Verify deterministic sorted cells by (os_family, gpu_vendor)
  const std::vector<prismd::CaptureMatrixCell> expected_cells = {
      {"android", "adreno", 2},
      {"android", "mali", 1},
      {"linux", "intel", 1},
      {"linux", "mali", 1},
      {"linux", "other", 2},
      {"macos", "amd", 1},
      {"macos", "apple", 1},
      {"windows", "amd", 1},
      {"windows", "nvidia", 2},
  };

  Require(report.cells.size() == expected_cells.size(),
          "cells size should match expected unique (os, vendor) pairs");
  for (std::size_t i = 0; i < expected_cells.size(); ++i) {
    Require(report.cells[i].os_family == expected_cells[i].os_family &&
                report.cells[i].gpu_vendor == expected_cells[i].gpu_vendor &&
                report.cells[i].count == expected_cells[i].count,
            "cells must be sorted deterministically by (os_family, gpu_vendor)");
  }

  // Reversed input order must yield identical report and identical JSON
  std::vector<prismd::AnchorSummary> reversed(anchors.rbegin(), anchors.rend());
  const prismd::CaptureMatrixReport rev_report =
      prismd::BuildCaptureMatrix(reversed);
  Require(prismd::CaptureMatrixToJson(report) ==
              prismd::CaptureMatrixToJson(rev_report),
          "CaptureMatrixToJson must be invariant to input anchor ordering");
}

void TestCaptureMatrixToJsonFormattingAndEscaping() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("w1", "windows", "NVIDIA RTX 4070"),
      MakeAnchor("m1", "macos", "Apple M2"),
      MakeAnchor("w2", "windows", "NVIDIA RTX 4080"),
  };
  const prismd::CaptureMatrixReport report = prismd::BuildCaptureMatrix(anchors);
  Require(
      prismd::CaptureMatrixToJson(report) ==
          R"({"total_captures":3,"os_count":2,"vendor_count":2,"by_os":{"macos":1,"windows":2},"by_vendor":{"apple":1,"nvidia":2},"cells":[{"os_family":"macos","gpu_vendor":"apple","count":1},{"os_family":"windows","gpu_vendor":"nvidia","count":2}]})",
      "CaptureMatrixToJson should match canonical JSON output");

  // Verify JSON escaping for quotes, backslashes, and control characters
  prismd::CaptureMatrixReport custom{};
  custom.total_captures = 1;
  custom.os_count = 1;
  custom.vendor_count = 1;
  std::string weird_os = "os\"\\\b\f\n\r\t";
  weird_os.push_back('\x01');
  std::string weird_vendor = "gpu\"\\";
  weird_vendor.push_back('\x1f');
  custom.by_os[weird_os] = 1;
  custom.by_vendor[weird_vendor] = 1;
  custom.cells.push_back(prismd::CaptureMatrixCell{weird_os, weird_vendor, 1});

  Require(
      prismd::CaptureMatrixToJson(custom) ==
          R"({"total_captures":1,"os_count":1,"vendor_count":1,"by_os":{"os\"\\\b\f\n\r\t\u0001":1},"by_vendor":{"gpu\"\\\u001f":1},"cells":[{"os_family":"os\"\\\b\f\n\r\t\u0001","gpu_vendor":"gpu\"\\\u001f","count":1}]})",
      "CaptureMatrixToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestProfileHealthScorePerfectProfile();
  TestProfileHealthScoreDeletedProfile();
  TestProfileHealthScorePartialPenalties();
  TestProfileHealthScoreToJson();

  TestCaptureMatrixEmptyAnchors();
  TestCaptureMatrixMultiOsVendorAndDeterministicOrder();
  TestCaptureMatrixToJsonFormattingAndEscaping();

  std::cout << R"({"suite":"prismd_health_score_and_capture_matrix","status":"PASS"})"
            << "\n";
  return 0;
}
