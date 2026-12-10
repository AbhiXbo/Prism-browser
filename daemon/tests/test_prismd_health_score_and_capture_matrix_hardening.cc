// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Profile Health Score Calculator and
// Hardware Capture Matrix Aggregator

#include <algorithm>
#include <cstddef>
#include <cstdint>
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

void RequireNoRawControlChars(const std::string& json, const char* context) {
  for (const char ch : json) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U) {
      std::cerr << "FAIL: raw control char 0x" << std::hex
                << static_cast<unsigned int>(uch) << std::dec << " in "
                << context << "\n";
      std::exit(1);
    }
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
  rec.created_at = "2026-12-08T00:00:00Z";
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
  snap.created_at = "2026-12-08T00:00:00Z";
  snap.sha256 =
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  return snap;
}

std::string ExpectedGrade(int score) {
  if (score >= 90) {
    return "A";
  }
  if (score >= 80) {
    return "B";
  }
  if (score >= 70) {
    return "C";
  }
  if (score >= 60) {
    return "D";
  }
  return "F";
}

void TestEmptyStores() {
  // 1. Default-constructed empty profile against completely empty stores
  {
    const prismd::ProfileRecord empty_profile{};
    const prismd::ProfileHealthScore report =
        prismd::ComputeProfileHealthScore(empty_profile, {}, {}, {}, false);

    Require(report.profile_id.empty(), "empty profile_id should remain empty");
    Require(report.profile_name.empty(),
            "empty profile_name should remain empty");
    Require(report.score == 0,
            "empty profile with empty stores and unregistered engine -> 0");
    Require(report.grade == "F", "score 0 should map to grade F");
    Require(!report.anchor_valid, "anchor_valid must be false on empty store");
    Require(!report.relay_active, "relay_active must be false on empty store");
    Require(!report.has_snapshot, "has_snapshot must be false on empty store");
    Require(!report.engine_registered, "engine_registered must be false");
    Require(report.factors.size() == 4,
            "non-deleted empty profile should emit 4 penalty factors");

    const std::string json = prismd::ProfileHealthScoreToJson(report);
    Require(
        json ==
            R"({"profile_id":"","profile_name":"","score":0,"grade":"F","anchor_valid":false,"relay_active":false,"has_snapshot":false,"engine_registered":false,"factors":[{"code":"INVALID_ANCHOR","delta":-40,"detail":"Profile anchor_id is missing from the hardware anchor catalog."},{"code":"NO_PROXY_RELAY","delta":-25,"detail":"No active loopback proxy relay is bound to this profile."},{"code":"NO_SNAPSHOTS","delta":-15,"detail":"Profile has no recorded recovery snapshots."},{"code":"ENGINE_UNREGISTERED","delta":-20,"detail":"Profile engine flavor is not registered in the engine registry."}]})",
        "empty profile health score JSON must match canonical representation");
  }

  // 2. Active profile with empty stores but registered engine -> score 20 (F)
  {
    const prismd::ProfileRecord profile =
        MakeProfile("p-empty-1", "Fresh", "anc-none", false, "chromium");
    const prismd::ProfileHealthScore report =
        prismd::ComputeProfileHealthScore(profile, {}, {}, {}, true);

    Require(report.score == 20,
            "registered engine with empty stores should score 20");
    Require(report.grade == "F", "score 20 should map to grade F");
    Require(!report.anchor_valid && !report.relay_active &&
                !report.has_snapshot && report.engine_registered,
            "flags should reflect empty stores with registered engine");
    Require(report.factors.size() == 3, "should emit 3 penalty factors");
  }

  // 3. Deleted empty profile against empty stores -> clamped 0 (F), 5 factors
  {
    const prismd::ProfileRecord deleted_empty =
        MakeProfile("", "", "", true, "");
    const prismd::ProfileHealthScore report =
        prismd::ComputeProfileHealthScore(deleted_empty, {}, {}, {}, false);

    Require(report.score == 0, "deleted empty profile must clamp to 0");
    Require(report.grade == "F", "deleted empty profile grade must be F");
    Require(report.factors.size() == 5,
            "deleted empty profile should emit all 5 penalty factors");
  }

  // 4. Empty capture matrix store
  {
    const prismd::CaptureMatrixReport report = prismd::BuildCaptureMatrix({});
    Require(report.total_captures == 0, "empty matrix total_captures == 0");
    Require(report.os_count == 0, "empty matrix os_count == 0");
    Require(report.vendor_count == 0, "empty matrix vendor_count == 0");
    Require(report.by_os.empty(), "empty matrix by_os must be empty");
    Require(report.by_vendor.empty(), "empty matrix by_vendor must be empty");
    Require(report.cells.empty(), "empty matrix cells must be empty");

    Require(
        prismd::CaptureMatrixToJson(report) ==
            R"({"total_captures":0,"os_count":0,"vendor_count":0,"by_os":{},"by_vendor":{},"cells":[]})",
        "empty CaptureMatrixToJson must match canonical JSON");
  }

  // 5. Capture matrix with empty-string OS and GPU fields
  {
    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("a-empty-1", "", ""),
        MakeAnchor("a-empty-2", "", ""),
    };
    const prismd::CaptureMatrixReport report =
        prismd::BuildCaptureMatrix(anchors);
    Require(report.total_captures == 2, "total_captures should be 2");
    Require(report.os_count == 1, "os_count should be 1 for empty os_family");
    Require(report.vendor_count == 1, "vendor_count should be 1 (other)");
    Require(report.by_os.at("unknown") == 2, "empty os_family should normalize to unknown");
    Require(report.by_vendor.at("other") == 2, "other vendor count should be 2");
    Require(report.cells.size() == 1 && report.cells[0].os_family == "unknown" &&
                report.cells[0].gpu_vendor == "other" &&
                report.cells[0].count == 2,
            "empty os_family + empty gpu_renderer cell should aggregate under unknown");
    Require(
        prismd::CaptureMatrixToJson(report) ==
            R"({"total_captures":2,"os_count":1,"vendor_count":1,"by_os":{"unknown":2},"by_vendor":{"other":2},"cells":[{"os_family":"unknown","gpu_vendor":"other","count":2}]})",
        "empty-field CaptureMatrixToJson must match canonical JSON");
  }
}

void TestPopulatedProfilesAndCaptures() {
  // 1. Populated profile with duplicate anchors, relays, and multiple snapshots
  {
    const prismd::ProfileRecord profile =
        MakeProfile("p-pop-1", "Trading Desk", "anc-win-4090", false, "gecko");
    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("anc-mac-m3", "macos", "Apple M3 Pro"),
        MakeAnchor("anc-win-4090", "windows", "NVIDIA GeForce RTX 4090"),
        MakeAnchor("anc-win-4090", "windows", "NVIDIA GeForce RTX 4090"),
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        MakeRelay("p-other-1", 18100),
        MakeRelay("p-pop-1", 18101),
        MakeRelay("p-pop-1", 18102),
    };
    const std::vector<prismd::SnapshotRecord> snapshots = {
        MakeSnapshot("snap-1", "p-pop-1", "hourly-1"),
        MakeSnapshot("snap-2", "p-pop-1", "hourly-2"),
    };

    const prismd::ProfileHealthScore report = prismd::ComputeProfileHealthScore(
        profile, anchors, relays, snapshots, true);

    Require(report.score == 100 && report.grade == "A",
            "populated healthy profile with duplicate resources must score 100");
    Require(report.anchor_valid && report.relay_active && report.has_snapshot &&
                report.engine_registered,
            "all boolean health indicators should be true");
    Require(report.factors.empty(), "no penalty factors expected");
  }

  // 2. Exact case-sensitive matching for anchor_id and profile_id
  {
    const prismd::ProfileRecord profile =
        MakeProfile("Profile-Case", "Case Test", "ANC-WIN-01", false);
    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("anc-win-01", "windows", "NVIDIA RTX 4080"),
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        MakeRelay("profile-case", 18103),
    };
    const std::vector<prismd::SnapshotRecord> snapshots = {
        MakeSnapshot("snap-c1", "Profile-Case", "base"),
    };

    const prismd::ProfileHealthScore report = prismd::ComputeProfileHealthScore(
        profile, anchors, relays, snapshots, true);

    Require(!report.anchor_valid,
            "anchor_id lookup must be case-sensitive (ANC-WIN-01 != anc-win-01)");
    Require(!report.relay_active,
            "profile_id lookup must be case-sensitive");
    Require(report.has_snapshot && report.engine_registered,
            "snapshot and engine_registered should remain true");
    Require(report.score == 35 && report.grade == "F",
            "case-mismatch anchor (-40) + relay (-25) should yield score 35 (F)");
    Require(report.factors.size() == 2 &&
                report.factors[0].code == "INVALID_ANCHOR" &&
                report.factors[1].code == "NO_PROXY_RELAY",
            "expected INVALID_ANCHOR and NO_PROXY_RELAY factors");
  }

  // 3. Empty profile.id / anchor_id never match empty catalog/relay entries
  {
    const prismd::ProfileRecord profile = MakeProfile("", "Empty IDs", "", false);
    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("", "linux", "Mesa Intel UHD"),
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        MakeRelay("", 18104),
    };
    const std::vector<prismd::SnapshotRecord> snapshots = {
        MakeSnapshot("snap-e1", "", "init"),
    };

    const prismd::ProfileHealthScore report = prismd::ComputeProfileHealthScore(
        profile, anchors, relays, snapshots, true);
    Require(!report.anchor_valid && !report.relay_active,
            "empty anchor_id and empty profile.id must never match");
    Require(report.score == 35 && report.grade == "F",
            "empty id/anchor guard must apply -40 and -25 penalties");
  }

  // 4. Populated CaptureMatrix: case-insensitive GPU classification, vendor
  // precedence, and aggregate sum invariants
  {
    const std::vector<prismd::AnchorSummary> anchors = {
        // Case variations across all 7 buckets
        MakeAnchor("c1", "windows", "nViDiA GeForce RTX 4070"),
        MakeAnchor("c2", "windows", "AMD RADEON RX 7800 XT"),
        MakeAnchor("c3", "macos", "RADEON PRO W6800X"),
        MakeAnchor("c4", "linux", "INTEL(R) ARC(TM) A770"),
        MakeAnchor("c5", "macos", "APPLE M4 MAX"),
        MakeAnchor("c6", "android", "ADRENO 750"),
        MakeAnchor("c7", "android", "QUALCOMM GPU"),
        MakeAnchor("c8", "android", "MALI-G720"),
        MakeAnchor("c9", "linux", "ARM Immortalis-G720"),
        MakeAnchor("c10", "linux", "llvmpipe (LLVM 18.1, 256 bits)"),
        // Precedence checks: nvidia > amd > intel > apple > adreno > mali
        MakeAnchor("p1", "windows", "NVIDIA / AMD Hybrid"),
        MakeAnchor("p2", "windows", "Radeon + Intel Switchable"),
        MakeAnchor("p3", "macos", "Intel + Apple Bridge"),
        MakeAnchor("p4", "android", "Apple + Qualcomm Emulated"),
        MakeAnchor("p5", "android", "Qualcomm ARM SoC"),
        // Distinct OS label (case-sensitive OS map key)
        MakeAnchor("u1", "Windows", "SwiftShader"),
    };

    const prismd::CaptureMatrixReport report =
        prismd::BuildCaptureMatrix(anchors);

    Require(report.total_captures == 16, "total_captures should be 16");
    Require(report.os_count == 5,
            "os_count should be 5 (Windows, android, linux, macos, windows)");
    Require(report.vendor_count == 7, "all 7 GPU vendor buckets should appear");
    Require(report.os_count == report.by_os.size(),
            "os_count must equal by_os.size()");
    Require(report.vendor_count == report.by_vendor.size(),
            "vendor_count must equal by_vendor.size()");

    // Verify precedence outcomes
    Require(report.by_vendor.at("nvidia") == 2,
            "nvidia count should include NVIDIA/AMD hybrid");
    Require(report.by_vendor.at("amd") == 3,
            "amd count should include Radeon + Intel switchable");
    Require(report.by_vendor.at("intel") == 2,
            "intel count should include Intel + Apple bridge");
    Require(report.by_vendor.at("apple") == 2,
            "apple count should include Apple + Qualcomm emulated");
    Require(report.by_vendor.at("adreno") == 3,
            "adreno count should include Qualcomm ARM SoC");
    Require(report.by_vendor.at("mali") == 2, "mali count should be 2");
    Require(report.by_vendor.at("other") == 2,
            "other count should include llvmpipe and SwiftShader");

    // Verify conservation of counts across by_os, by_vendor, and cells
    std::size_t os_sum = 0;
    for (const auto& [os, count] : report.by_os) {
      Require(count > 0, "by_os entry count must be positive");
      os_sum += count;
    }
    std::size_t vendor_sum = 0;
    for (const auto& [vendor, count] : report.by_vendor) {
      Require(count > 0, "by_vendor entry count must be positive");
      vendor_sum += count;
    }
    std::size_t cell_sum = 0;
    for (std::size_t i = 0; i < report.cells.size(); ++i) {
      Require(report.cells[i].count > 0, "cell count must be positive");
      cell_sum += report.cells[i].count;
      if (i > 0) {
        const auto& prev = report.cells[i - 1];
        const auto& curr = report.cells[i];
        Require(prev.os_family < curr.os_family ||
                    (prev.os_family == curr.os_family &&
                     prev.gpu_vendor < curr.gpu_vendor),
                "cells must be strictly sorted by (os_family, gpu_vendor)");
      }
    }
    Require(os_sum == report.total_captures &&
                vendor_sum == report.total_captures &&
                cell_sum == report.total_captures,
            "by_os, by_vendor, and cells sums must all equal total_captures");
  }
}

void TestScoreBoundsExhaustive() {
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-valid", "windows", "NVIDIA RTX 4090"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-bounds", 18200),
  };
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("snap-b1", "p-bounds", "baseline"),
  };

  int min_seen = 101;
  int max_seen = -1;
  int clamped_cases = 0;

  // Exhaustively verify all 2^5 = 32 combinations of the 5 health signals
  for (int mask = 0; mask < 32; ++mask) {
    const bool deleted = (mask & 1) != 0;
    const bool has_valid_anchor = (mask & 2) != 0;
    const bool has_active_relay = (mask & 4) != 0;
    const bool has_snapshot = (mask & 8) != 0;
    const bool engine_registered = (mask & 16) != 0;

    const prismd::ProfileRecord profile = MakeProfile(
        "p-bounds", "Bounds Profile",
        has_valid_anchor ? "anc-valid" : "anc-missing", deleted, "chromium");

    const prismd::ProfileHealthScore report = prismd::ComputeProfileHealthScore(
        profile, anchors, has_active_relay ? relays : std::vector<prismd::ProxyRelayInfo>{},
        has_snapshot ? snapshots : std::vector<prismd::SnapshotRecord>{},
        engine_registered);

    Require(report.score >= 0 && report.score <= 100,
            "health score must always be bounded within [0, 100]");
    min_seen = std::min(min_seen, report.score);
    max_seen = std::max(max_seen, report.score);

    int raw_score = 100;
    std::vector<std::string> expected_codes;
    if (deleted) {
      raw_score -= 100;
      expected_codes.push_back("PROFILE_DELETED");
    }
    if (!has_valid_anchor) {
      raw_score -= 40;
      expected_codes.push_back("INVALID_ANCHOR");
    }
    if (!has_active_relay) {
      raw_score -= 25;
      expected_codes.push_back("NO_PROXY_RELAY");
    }
    if (!has_snapshot) {
      raw_score -= 15;
      expected_codes.push_back("NO_SNAPSHOTS");
    }
    if (!engine_registered) {
      raw_score -= 20;
      expected_codes.push_back("ENGINE_UNREGISTERED");
    }

    if (raw_score < 0) {
      ++clamped_cases;
    }

    const int expected_score = std::clamp(raw_score, 0, 100);
    Require(report.score == expected_score,
            "computed score must match exact clamped penalty arithmetic");
    Require(report.grade == ExpectedGrade(expected_score),
            "computed grade must match exact score-to-grade threshold");
    Require(report.anchor_valid == has_valid_anchor,
            "anchor_valid must match input");
    Require(report.relay_active == has_active_relay,
            "relay_active must match input");
    Require(report.has_snapshot == has_snapshot,
            "has_snapshot must match input");
    Require(report.engine_registered == engine_registered,
            "engine_registered must match input");

    Require(report.factors.size() == expected_codes.size(),
            "factor count must match active penalties");
    int delta_sum = 0;
    for (std::size_t i = 0; i < expected_codes.size(); ++i) {
      Require(report.factors[i].code == expected_codes[i],
              "factor ordering must remain canonical");
      Require(report.factors[i].delta < 0,
              "every penalty factor delta must be negative");
      delta_sum += report.factors[i].delta;
    }
    Require(100 + delta_sum == raw_score,
            "sum of factor deltas must match uncapped penalty total");
  }

  Require(min_seen == 0 && max_seen == 100,
          "exhaustive sweep must span full [0, 100] score range");
  Require(clamped_cases == 15,
          "expected 15 combinations with raw score < 0 clamped to 0");
}

void TestSpecialCharacterJsonEscaping() {
  // 1. ProfileHealthScoreToJson with quotes, backslashes, all control chars
  // (including NUL and 0x01..0x1f), and valid UTF-8
  {
    std::string weird_id = "id\"\\<>&/";
    weird_id.push_back('\0');
    weird_id.push_back('\x01');
    weird_id.push_back('\x1f');

    std::string weird_name = "Name \"Alpha\" \\ \b\f\n\r\t";
    weird_name.push_back('\x0b');
    weird_name.push_back('\x1b');
    weird_name.append(" café");

    const prismd::ProfileRecord profile =
        MakeProfile(weird_id, weird_name, "anc-esc", false);
    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("anc-esc", "linux", "Intel Xe"),
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        MakeRelay(weird_id, 18300),
    };
    const std::vector<prismd::SnapshotRecord> snapshots = {
        MakeSnapshot("snap-esc", weird_id, "init"),
    };

    const prismd::ProfileHealthScore report = prismd::ComputeProfileHealthScore(
        profile, anchors, relays, snapshots, true);
    const std::string json = prismd::ProfileHealthScoreToJson(report);
    RequireNoRawControlChars(json, "ProfileHealthScoreToJson(computed)");

    const std::string expected =
        std::string(
            R"({"profile_id":"id\"\\<>&/\u0000\u0001\u001f","profile_name":"Name \"Alpha\" \\ \b\f\n\r\t\u000b\u001b )") +
        "café" +
        R"(","score":75,"grade":"C","anchor_valid":true,"relay_active":false,"has_snapshot":true,"engine_registered":true,"factors":[{"code":"NO_PROXY_RELAY","delta":-25,"detail":"No active loopback proxy relay is bound to this profile."}]})";
    Require(json == expected,
            "ProfileHealthScoreToJson must escape NUL, control chars, quotes, "
            "and backslashes while preserving UTF-8");
  }

  // 2. ProfileHealthScoreToJson with special characters in grade and factors
  {
    prismd::ProfileHealthScore custom{};
    custom.profile_id = "p-custom";
    custom.profile_name = "Custom";
    custom.score = 50;
    custom.grade = "F\"\\";
    custom.grade.push_back('\x0e');
    custom.anchor_valid = false;
    custom.relay_active = false;
    custom.has_snapshot = true;
    custom.engine_registered = true;

    prismd::HealthFactor f1{};
    f1.code = "CODE\"\\1";
    f1.delta = -25;
    f1.detail = "line1\nline2\r\t\"quoted\"\\slash";
    f1.detail.push_back('\0');
    f1.detail.push_back('\x19');
    custom.factors.push_back(f1);

    const std::string json = prismd::ProfileHealthScoreToJson(custom);
    RequireNoRawControlChars(json, "ProfileHealthScoreToJson(custom)");

    const std::string expected =
        R"({"profile_id":"p-custom","profile_name":"Custom","score":50,"grade":"F\"\\\u000e","anchor_valid":false,"relay_active":false,"has_snapshot":true,"engine_registered":true,"factors":[{"code":"CODE\"\\1","delta":-25,"detail":"line1\nline2\r\t\"quoted\"\\slash\u0000\u0019"}]})";
    Require(json == expected,
            "ProfileHealthScoreToJson must escape grade and factor strings");
  }

  // 3. CaptureMatrixToJson end-to-end via BuildCaptureMatrix with special OS
  {
    std::string special_os = "os\"\\\b\f\n\r\t";
    special_os.push_back('\0');
    special_os.push_back('\x07');
    special_os.push_back('\x1f');
    special_os.append(" 日本語");

    const std::vector<prismd::AnchorSummary> anchors = {
        MakeAnchor("a-sp-1", special_os, "NVIDIA GeForce RTX 4090"),
    };

    const prismd::CaptureMatrixReport report =
        prismd::BuildCaptureMatrix(anchors);
    const std::string json = prismd::CaptureMatrixToJson(report);
    RequireNoRawControlChars(json, "CaptureMatrixToJson(built)");

    const std::string escaped_os =
        std::string(R"(os\"\\ )") + "日本語";
    const std::string expected =
        std::string(R"({"total_captures":1,"os_count":1,"vendor_count":1,"by_os":{")") +
        escaped_os +
        R"(":1},"by_vendor":{"nvidia":1},"cells":[{"os_family":")" +
        escaped_os + R"(","gpu_vendor":"nvidia","count":1}]})";
    Require(json == expected,
            "CaptureMatrixToJson must escape special OS names while keeping UTF-8");
  }

  // 4. CaptureMatrixToJson direct report with special vendor & control sweep
  {
    std::string all_controls;
    for (unsigned int c = 0; c < 0x20U; ++c) {
      all_controls.push_back(static_cast<char>(c));
    }

    prismd::CaptureMatrixReport custom{};
    custom.total_captures = 1;
    custom.os_count = 1;
    custom.vendor_count = 1;
    custom.by_os["linux"] = 1;
    custom.by_vendor[all_controls] = 1;
    custom.cells.push_back(prismd::CaptureMatrixCell{"linux", all_controls, 1});

    const std::string json = prismd::CaptureMatrixToJson(custom);
    RequireNoRawControlChars(json, "CaptureMatrixToJson(all_controls)");
    Require(json.find(R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007\b\t\n\u000b\f\r\u000e\u000f)") !=
                std::string::npos,
            "CaptureMatrixToJson must escape 0x00..0x0f accurately");
    Require(json.find(R"(\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f)") !=
                std::string::npos,
            "CaptureMatrixToJson must escape 0x10..0x1f accurately");
  }
}

void TestDeterminism() {
  // 1. ProfileHealthScore determinism across repeated calls & input permutations
  {
    const prismd::ProfileRecord profile =
        MakeProfile("p-det-1", "Determinism", "anc-3", false, "chromium");
    const std::vector<prismd::AnchorSummary> anchors_a = {
        MakeAnchor("anc-1", "windows", "NVIDIA RTX 4090"),
        MakeAnchor("anc-2", "macos", "Apple M3"),
        MakeAnchor("anc-3", "linux", "Intel Iris Xe"),
        MakeAnchor("anc-4", "android", "Adreno 740"),
    };
    std::vector<prismd::AnchorSummary> anchors_b(anchors_a.rbegin(),
                                                 anchors_a.rend());
    std::vector<prismd::AnchorSummary> anchors_c = anchors_a;
    std::rotate(anchors_c.begin(), anchors_c.begin() + 2, anchors_c.end());

    const std::vector<prismd::ProxyRelayInfo> relays_a = {
        MakeRelay("p-det-0", 18400),
        MakeRelay("p-det-1", 18401),
        MakeRelay("p-det-2", 18402),
    };
    std::vector<prismd::ProxyRelayInfo> relays_b(relays_a.rbegin(),
                                                 relays_a.rend());

    const std::vector<prismd::SnapshotRecord> snaps_a = {
        MakeSnapshot("s-1", "p-det-1", "a"),
        MakeSnapshot("s-2", "p-det-1", "b"),
    };
    std::vector<prismd::SnapshotRecord> snaps_b(snaps_a.rbegin(),
                                                snaps_a.rend());

    const std::string j1 = prismd::ProfileHealthScoreToJson(
        prismd::ComputeProfileHealthScore(profile, anchors_a, relays_a, snaps_a,
                                          true));
    const std::string j2 = prismd::ProfileHealthScoreToJson(
        prismd::ComputeProfileHealthScore(profile, anchors_a, relays_a, snaps_a,
                                          true));
    const std::string j3 = prismd::ProfileHealthScoreToJson(
        prismd::ComputeProfileHealthScore(profile, anchors_b, relays_b, snaps_b,
                                          true));
    const std::string j4 = prismd::ProfileHealthScoreToJson(
        prismd::ComputeProfileHealthScore(profile, anchors_c, relays_b, snaps_b,
                                          true));

    Require(j1 == j2,
            "repeated ComputeProfileHealthScore calls must be identical");
    Require(j1 == j3 && j1 == j4,
            "ProfileHealthScore must be invariant to anchor/relay/snapshot order");
  }

  // 2. CaptureMatrix determinism across repeated calls & input permutations
  {
    const std::vector<prismd::AnchorSummary> anchors_a = {
        MakeAnchor("d1", "windows", "NVIDIA RTX 4090"),
        MakeAnchor("d2", "windows", "AMD Radeon RX 7900"),
        MakeAnchor("d3", "macos", "Apple M3 Max"),
        MakeAnchor("d4", "linux", "Intel Iris Xe"),
        MakeAnchor("d5", "android", "Adreno 740"),
        MakeAnchor("d6", "android", "Mali-G715"),
        MakeAnchor("d7", "linux", "Google SwiftShader"),
        MakeAnchor("d8", "windows", "NVIDIA RTX 4080"),
        MakeAnchor("d9", "macos", "Radeon Pro 5500M"),
    };
    const std::vector<prismd::AnchorSummary> anchors_b(anchors_a.rbegin(),
                                                       anchors_a.rend());
    std::vector<prismd::AnchorSummary> anchors_c = anchors_a;
    std::rotate(anchors_c.begin(), anchors_c.begin() + 4, anchors_c.end());

    const std::string m1 =
        prismd::CaptureMatrixToJson(prismd::BuildCaptureMatrix(anchors_a));
    const std::string m2 =
        prismd::CaptureMatrixToJson(prismd::BuildCaptureMatrix(anchors_a));
    const std::string m3 =
        prismd::CaptureMatrixToJson(prismd::BuildCaptureMatrix(anchors_b));
    const std::string m4 =
        prismd::CaptureMatrixToJson(prismd::BuildCaptureMatrix(anchors_c));

    Require(m1 == m2, "repeated BuildCaptureMatrix calls must be identical");
    Require(m1 == m3 && m1 == m4,
            "BuildCaptureMatrix JSON must be invariant to anchor ordering");
  }
}

}  // namespace

int main() {
  TestEmptyStores();
  TestPopulatedProfilesAndCaptures();
  TestScoreBoundsExhaustive();
  TestSpecialCharacterJsonEscaping();
  TestDeterminism();

  std::cout
      << R"({"suite":"prismd_health_score_and_capture_matrix_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
