// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Audit Digest and
// Hardware Anchor OS Family x GPU Backend Platform Matrix

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "anchor_catalog.h"
#include "anchor_platform_matrix.h"
#include "audit_ledger.h"
#include "fleet_audit_digest.h"
#include "profile_store.h"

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
           ("prismd_audit_digest_matrix_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestFleetAuditDigestEmptyLedgerAndStore() {
  ScopedTempDir temp_dir("audit_digest_empty");
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::FleetAuditDigest digest =
      prismd::BuildFleetAuditDigest(ledger, store);

  Require(digest.total_events == 0,
          "empty ledger total_events should be 0");
  Require(digest.chain_valid,
          "empty ledger chain_valid should be true");
  Require(digest.latest_hash.empty(),
          "empty ledger latest_hash should be empty");
  Require(digest.unique_actions == 0,
          "empty ledger unique_actions should be 0");
  Require(digest.unique_profiles_referenced == 0,
          "empty ledger unique_profiles_referenced should be 0");
  Require(std::fabs(digest.events_per_profile_avg - 0.0) < 1e-9,
          "empty ledger events_per_profile_avg should be 0.0");

  const std::string expected_json =
      R"({"total_events":0,"chain_valid":true,"latest_hash":"","unique_actions":0,"unique_profiles_referenced":0,"events_per_profile_avg":0.00})";
  Require(prismd::FleetAuditDigestToJson(digest) == expected_json,
          "empty FleetAuditDigestToJson should match canonical JSON");
}

void TestFleetAuditDigestPopulatedLedgerAndStore() {
  ScopedTempDir temp_dir("audit_digest_populated");
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "AuditAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "AuditBeta", "real-windows11-rtx4070-us", "gecko");
  Require(!p1.id.empty() && !p2.id.empty(),
          "created profile ids should be non-empty");

  const prismd::AuditEntry e1 = ledger.Append("profile.create", p1.id);
  const prismd::AuditEntry e2 =
      ledger.Append("profile.create", "profile_id=" + p2.id + ";mode=clean");
  const prismd::AuditEntry e3 =
      ledger.Append("profile.clone", p1.id + "->" + p2.id);
  const prismd::AuditEntry e4 = ledger.Append(
      "profile.launch", "profile_id=ext-profile-99,engine=chromium");
  const prismd::AuditEntry e5 = ledger.Append("   ", "system heartbeat");

  Require(!e1.hash.empty() && !e2.hash.empty() && !e3.hash.empty() &&
              !e4.hash.empty() && !e5.hash.empty(),
          "appended audit entries should have non-empty hashes");

  const prismd::FleetAuditDigest digest =
      prismd::BuildFleetAuditDigest(ledger, store);

  Require(digest.chain_valid,
          "populated ledger chain_valid should be true");
  Require(digest.total_events == 5,
          "populated ledger total_events should be 5");
  Require(digest.latest_hash == e5.hash,
          "populated ledger latest_hash should match final entry hash");
  Require(digest.unique_actions == 4,
          "populated ledger unique_actions should be 4 (including unknown)");
  Require(digest.unique_profiles_referenced == 3,
          "populated ledger unique_profiles_referenced should be 3");
  Require(std::fabs(digest.events_per_profile_avg - 2.5) < 1e-9,
          "populated ledger events_per_profile_avg should be 2.5");

  const std::string expected_json =
      std::string(R"({"total_events":5,"chain_valid":true,"latest_hash":")") +
      e5.hash +
      R"(","unique_actions":4,"unique_profiles_referenced":3,"events_per_profile_avg":2.50})";
  Require(prismd::FleetAuditDigestToJson(digest) == expected_json,
          "populated FleetAuditDigestToJson should match canonical JSON");
}

void TestFleetAuditDigestEmptyStoreExplicitProfileFallback() {
  ScopedTempDir temp_dir("audit_digest_fallback");
  prismd::AuditLedger ledger(temp_dir.path / "audit");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  ledger.Append("proxy.assign", "profile_id=alpha");
  ledger.Append("proxy.assign", "profile_id=beta;ok=1");
  const prismd::AuditEntry last =
      ledger.Append("proxy.rotate", "profile_id=alpha|retry=0");

  const prismd::FleetAuditDigest digest =
      prismd::BuildFleetAuditDigest(ledger, store);

  Require(digest.chain_valid,
          "fallback ledger chain_valid should be true");
  Require(digest.total_events == 3,
          "fallback ledger total_events should be 3");
  Require(digest.latest_hash == last.hash,
          "fallback ledger latest_hash should match last entry hash");
  Require(digest.unique_actions == 2,
          "fallback ledger unique_actions should be 2");
  Require(digest.unique_profiles_referenced == 2,
          "fallback ledger unique_profiles_referenced should be 2");
  Require(std::fabs(digest.events_per_profile_avg - 1.5) < 1e-9,
          "fallback events_per_profile_avg should divide by unique_profiles_referenced (1.5)");

  const std::string expected_json =
      std::string(R"({"total_events":3,"chain_valid":true,"latest_hash":")") +
      last.hash +
      R"(","unique_actions":2,"unique_profiles_referenced":2,"events_per_profile_avg":1.50})";
  Require(prismd::FleetAuditDigestToJson(digest) == expected_json,
          "fallback FleetAuditDigestToJson should match canonical JSON");
}

void TestFleetAuditDigestToJsonEscapingAndNonFinite() {
  prismd::FleetAuditDigest custom{};
  custom.total_events = 7;
  custom.chain_valid = false;
  custom.latest_hash = "h\"\\\b\f\n\r\t";
  custom.latest_hash.push_back('\x07');
  custom.unique_actions = 3;
  custom.unique_profiles_referenced = 2;
  custom.events_per_profile_avg = std::numeric_limits<double>::quiet_NaN();

  const std::string expected_nan_json =
      R"({"total_events":7,"chain_valid":false,"latest_hash":"h\"\\\b\f\n\r\t\u0007","unique_actions":3,"unique_profiles_referenced":2,"events_per_profile_avg":0.00})";
  Require(prismd::FleetAuditDigestToJson(custom) == expected_nan_json,
          "FleetAuditDigestToJson must escape control chars and clamp NaN to 0.00");

  custom.events_per_profile_avg = std::numeric_limits<double>::infinity();
  Require(prismd::FleetAuditDigestToJson(custom) == expected_nan_json,
          "FleetAuditDigestToJson must clamp infinity to 0.00");
}

void TestAnchorPlatformMatrixEmpty() {
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::AnchorPlatformMatrix matrix =
      prismd::BuildAnchorPlatformMatrix(empty_anchors);

  Require(matrix.total_anchors == 0,
          "empty matrix total_anchors should be 0");
  Require(matrix.unique_pairs == 0,
          "empty matrix unique_pairs should be 0");
  Require(matrix.cells.empty(),
          "empty matrix cells should be empty");

  const std::string expected_json =
      R"({"total_anchors":0,"unique_pairs":0,"cells":[]})";
  Require(prismd::AnchorPlatformMatrixToJson(matrix) == expected_json,
          "empty AnchorPlatformMatrixToJson should match canonical JSON");
}

void TestAnchorPlatformMatrixSyntheticSortingAndBackends() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"a1", "Windows", "ANGLE (NVIDIA, Direct3D11 vs_5_0 ps_5_0)", "UTC"},
      {"a2", "Windows", "ANGLE (AMD, D3D11 vs_5_0)", "UTC"},
      {"a3", "macOS", "ANGLE (Apple, ANGLE Metal Renderer: Apple M3)", "UTC"},
      {"a4", "Linux", "ANGLE (Intel, Vulkan 1.3.274)", "UTC"},
      {"a5", "Linux", "Mesa llvmpipe (LLVM 17.0)", "UTC"},
      {"a6", "Android", "Adreno (TM) 740 OpenGL ES 3.2", "UTC"},
      {"a7", "Windows", "ANGLE (NVIDIA, D3D12)", "UTC"},
      {"a8", "Linux", "", "UTC"},
  };

  const prismd::AnchorPlatformMatrix matrix =
      prismd::BuildAnchorPlatformMatrix(anchors);

  Require(matrix.total_anchors == 8,
          "synthetic matrix total_anchors should be 8");
  Require(matrix.unique_pairs == 7,
          "synthetic matrix unique_pairs should be 7");
  Require(matrix.cells.size() == 7,
          "synthetic matrix cells size should be 7");

  // Highest count first: (Windows, Direct3D11) count=2 (25.00%)
  Require(matrix.cells[0].os_family == "Windows" &&
              matrix.cells[0].backend == "Direct3D11" &&
              matrix.cells[0].count == 2 &&
              std::fabs(matrix.cells[0].percentage - 25.0) < 1e-9,
          "first cell should be (Windows, Direct3D11) with count 2");

  // Remaining 6 cells all have count=1, sorted by os_family asc, backend asc:
  // 1: (Android, OpenGL ES)
  // 2: (Linux, Other)
  // 3: (Linux, Software)
  // 4: (Linux, Vulkan)
  // 5: (Windows, Direct3D12)
  // 6: (macOS, Metal)  ('W' < 'm' in ASCII)
  Require(matrix.cells[1].os_family == "Android" &&
              matrix.cells[1].backend == "OpenGL ES",
          "cell 1 should be (Android, OpenGL ES)");
  Require(matrix.cells[2].os_family == "Linux" &&
              matrix.cells[2].backend == "Other",
          "cell 2 should be (Linux, Other)");
  Require(matrix.cells[3].os_family == "Linux" &&
              matrix.cells[3].backend == "Software",
          "cell 3 should be (Linux, Software)");
  Require(matrix.cells[4].os_family == "Linux" &&
              matrix.cells[4].backend == "Vulkan",
          "cell 4 should be (Linux, Vulkan)");
  Require(matrix.cells[5].os_family == "Windows" &&
              matrix.cells[5].backend == "Direct3D12",
          "cell 5 should be (Windows, Direct3D12)");
  Require(matrix.cells[6].os_family == "macOS" &&
              matrix.cells[6].backend == "Metal",
          "cell 6 should be (macOS, Metal)");

  std::size_t sum_counts = 0;
  double sum_pct = 0.0;
  for (const auto& cell : matrix.cells) {
    sum_counts += cell.count;
    sum_pct += cell.percentage;
  }
  Require(sum_counts == matrix.total_anchors,
          "synthetic cell counts must sum to total_anchors");
  Require(std::fabs(sum_pct - 100.0) < 1e-6,
          "synthetic cell percentages must sum to 100.0");

  const std::string expected_json =
      R"({"total_anchors":8,"unique_pairs":7,"cells":[)"
      R"({"os_family":"Windows","backend":"Direct3D11","count":2,"percentage":25.00},)"
      R"({"os_family":"Android","backend":"OpenGL ES","count":1,"percentage":12.50},)"
      R"({"os_family":"Linux","backend":"Other","count":1,"percentage":12.50},)"
      R"({"os_family":"Linux","backend":"Software","count":1,"percentage":12.50},)"
      R"({"os_family":"Linux","backend":"Vulkan","count":1,"percentage":12.50},)"
      R"({"os_family":"Windows","backend":"Direct3D12","count":1,"percentage":12.50},)"
      R"({"os_family":"macOS","backend":"Metal","count":1,"percentage":12.50}]})";
  Require(prismd::AnchorPlatformMatrixToJson(matrix) == expected_json,
          "synthetic AnchorPlatformMatrixToJson should match canonical JSON");
}

void TestAnchorPlatformMatrixBuiltinAnchors() {
  const std::vector<prismd::AnchorSummary> anchors =
      prismd::LoadBuiltinAnchors("../../tools/capture/samples");
  Require(!anchors.empty(),
          "LoadBuiltinAnchors should load built-in sample anchors");

  const prismd::AnchorPlatformMatrix matrix =
      prismd::BuildAnchorPlatformMatrix(anchors);

  Require(matrix.total_anchors == anchors.size(),
          "builtin matrix total_anchors should match loaded anchor count");
  Require(matrix.unique_pairs >= 4,
          "builtin matrix unique_pairs should be >= 4");
  Require(matrix.unique_pairs == matrix.cells.size(),
          "builtin matrix unique_pairs should match cells.size()");

  std::size_t sum_counts = 0;
  double sum_pct = 0.0;
  for (std::size_t i = 0; i < matrix.cells.size(); ++i) {
    const auto& cell = matrix.cells[i];
    Require(!cell.os_family.empty(),
            "builtin matrix cell os_family should be non-empty");
    Require(!cell.backend.empty(),
            "builtin matrix cell backend should be non-empty");
    Require(cell.count > 0,
            "builtin matrix cell count should be > 0");
    const double expected_pct = 100.0 * static_cast<double>(cell.count) /
                                static_cast<double>(matrix.total_anchors);
    Require(std::fabs(cell.percentage - expected_pct) < 1e-9,
            "builtin matrix cell percentage should match count/total_anchors");
    sum_counts += cell.count;
    sum_pct += cell.percentage;

    if (i > 0) {
      const auto& prev = matrix.cells[i - 1];
      const bool strictly_ordered =
          (prev.count > cell.count) ||
          (prev.count == cell.count &&
           (prev.os_family < cell.os_family ||
            (prev.os_family == cell.os_family &&
             prev.backend < cell.backend)));
      Require(strictly_ordered,
              "builtin matrix cells must be deterministically sorted (count desc, os_family asc, backend asc)");
    }
  }

  Require(sum_counts == matrix.total_anchors,
          "builtin matrix cell counts must sum to total_anchors");
  Require(std::fabs(sum_pct - 100.0) < 1e-6,
          "builtin matrix cell percentages must sum to 100.0");

  // Reversing input anchor order must produce identical deterministic output.
  std::vector<prismd::AnchorSummary> reversed_anchors = anchors;
  std::reverse(reversed_anchors.begin(), reversed_anchors.end());
  const prismd::AnchorPlatformMatrix reversed_matrix =
      prismd::BuildAnchorPlatformMatrix(reversed_anchors);

  const std::string json = prismd::AnchorPlatformMatrixToJson(matrix);
  const std::string reversed_json =
      prismd::AnchorPlatformMatrixToJson(reversed_matrix);
  Require(json == reversed_json,
          "AnchorPlatformMatrixToJson must be invariant to input anchor order");

  const std::string expected_prefix =
      std::string(R"({"total_anchors":)") +
      std::to_string(matrix.total_anchors) + R"(,"unique_pairs":)" +
      std::to_string(matrix.unique_pairs) + R"(,"cells":[)";
  Require(json.rfind(expected_prefix, 0) == 0,
          "builtin AnchorPlatformMatrixToJson should start with canonical header");
  Require(json.size() >= 2 && json.substr(json.size() - 2) == "]}",
          "builtin AnchorPlatformMatrixToJson should end with ]}");
  for (const auto& cell : matrix.cells) {
    const std::string token = std::string(R"({"os_family":")") +
                              cell.os_family + R"(","backend":")" +
                              cell.backend + R"(","count":)" +
                              std::to_string(cell.count) + ",";
    Require(json.find(token) != std::string::npos,
            "builtin AnchorPlatformMatrixToJson should serialize every cell");
  }
}

void TestAnchorPlatformMatrixToJsonEscapingAndNonFinite() {
  prismd::AnchorPlatformMatrix custom{};
  custom.total_anchors = 1;
  custom.unique_pairs = 1;

  prismd::AnchorPlatformCell cell{};
  cell.os_family = "OS\"\\\b\f\n\r\t";
  cell.os_family.push_back('\x05');
  cell.backend = "GPU\"Backend";
  cell.count = 1;
  cell.percentage = std::numeric_limits<double>::quiet_NaN();
  custom.cells.push_back(cell);

  const std::string expected_json =
      R"({"total_anchors":1,"unique_pairs":1,"cells":[{"os_family":"OS\"\\\b\f\n\r\t\u0005","backend":"GPU\"Backend","count":1,"percentage":0.00}]})";
  Require(prismd::AnchorPlatformMatrixToJson(custom) == expected_json,
          "AnchorPlatformMatrixToJson must escape control chars and clamp NaN to 0.00");
}

}  // namespace

int main() {
  TestFleetAuditDigestEmptyLedgerAndStore();
  TestFleetAuditDigestPopulatedLedgerAndStore();
  TestFleetAuditDigestEmptyStoreExplicitProfileFallback();
  TestFleetAuditDigestToJsonEscapingAndNonFinite();

  TestAnchorPlatformMatrixEmpty();
  TestAnchorPlatformMatrixSyntheticSortingAndBackends();
  TestAnchorPlatformMatrixBuiltinAnchors();
  TestAnchorPlatformMatrixToJsonEscapingAndNonFinite();

  std::cout
      << R"({"suite":"prismd_audit_digest_and_platform_matrix","status":"PASS"})"
      << "\n";
  return 0;
}
