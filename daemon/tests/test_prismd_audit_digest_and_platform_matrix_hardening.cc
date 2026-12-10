// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Audit Digest and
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

bool HasRawControlChar(const std::string& json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_audit_digest_matrix_harden_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

bool MatricesEqual(const prismd::AnchorPlatformMatrix& a,
                   const prismd::AnchorPlatformMatrix& b) {
  if (a.total_anchors != b.total_anchors || a.unique_pairs != b.unique_pairs ||
      a.cells.size() != b.cells.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.cells.size(); ++i) {
    if (a.cells[i].os_family != b.cells[i].os_family ||
        a.cells[i].backend != b.cells[i].backend ||
        a.cells[i].count != b.cells[i].count ||
        std::fabs(a.cells[i].percentage - b.cells[i].percentage) >= 1e-12) {
      return false;
    }
  }
  return true;
}

void TestEmptyStores() {
  // 1. Empty audit ledger + empty profile store.
  {
    ScopedTempDir temp_dir("empty_both");
    prismd::AuditLedger ledger(temp_dir.path / "audit");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const prismd::FleetAuditDigest digest =
        prismd::BuildFleetAuditDigest(ledger, store);

    Require(digest.total_events == 0,
            "empty ledger/store total_events should be 0");
    Require(digest.chain_valid,
            "empty ledger/store chain_valid should be true");
    Require(digest.latest_hash.empty(),
            "empty ledger/store latest_hash should be empty");
    Require(digest.unique_actions == 0,
            "empty ledger/store unique_actions should be 0");
    Require(digest.unique_profiles_referenced == 0,
            "empty ledger/store unique_profiles_referenced should be 0");
    Require(std::isfinite(digest.events_per_profile_avg) &&
                std::fabs(digest.events_per_profile_avg - 0.0) < 1e-9,
            "empty ledger/store events_per_profile_avg should be finite 0.0");

    const std::string json = prismd::FleetAuditDigestToJson(digest);
    Require(!HasRawControlChar(json),
            "empty FleetAuditDigestToJson must not contain control chars");
    Require(json.find("\"total_events\":0") != std::string::npos,
            "empty FleetAuditDigestToJson should report total_events 0");
    Require(json.find("\"chain_valid\":true") != std::string::npos,
            "empty FleetAuditDigestToJson should report chain_valid true");
    Require(json.find("\"latest_hash\":\"\"") != std::string::npos,
            "empty FleetAuditDigestToJson should report empty latest_hash");
    Require(json.find("\"events_per_profile_avg\":0.00") != std::string::npos,
            "empty FleetAuditDigestToJson should report 0.00 avg");
  }

  // 2. Empty audit ledger + populated profile store.
  {
    ScopedTempDir temp_dir("empty_ledger_populated_store");
    prismd::AuditLedger ledger(temp_dir.path / "audit");
    prismd::ProfileStore store(temp_dir.path / "profiles");
    const prismd::ProfileRecord p1 = store.CreateProfile(
        "EmptyLedgerAlpha", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord p2 = store.CreateProfile(
        "EmptyLedgerBeta", "real-windows11-rtx4070-us", "gecko");
    Require(!p1.id.empty() && !p2.id.empty(),
            "created profiles for empty ledger test should have non-empty ids");

    const prismd::FleetAuditDigest digest =
        prismd::BuildFleetAuditDigest(ledger, store);
    Require(digest.total_events == 0,
            "empty ledger with profiles total_events should be 0");
    Require(digest.chain_valid,
            "empty ledger with profiles chain_valid should be true");
    Require(digest.latest_hash.empty(),
            "empty ledger with profiles latest_hash should be empty");
    Require(digest.unique_actions == 0,
            "empty ledger with profiles unique_actions should be 0");
    Require(digest.unique_profiles_referenced == 0,
            "empty ledger with profiles unique_profiles_referenced should be 0");
    Require(std::isfinite(digest.events_per_profile_avg) &&
                std::fabs(digest.events_per_profile_avg - 0.0) < 1e-9,
            "empty ledger with profiles avg should be finite 0.0");
  }

  // 3. Empty anchor list -> empty platform matrix.
  {
    const std::vector<prismd::AnchorSummary> empty_anchors;
    const prismd::AnchorPlatformMatrix matrix =
        prismd::BuildAnchorPlatformMatrix(empty_anchors);

    Require(matrix.total_anchors == 0,
            "empty anchor list total_anchors should be 0");
    Require(matrix.unique_pairs == 0,
            "empty anchor list unique_pairs should be 0");
    Require(matrix.cells.empty(),
            "empty anchor list cells should be empty");

    const std::string json = prismd::AnchorPlatformMatrixToJson(matrix);
    Require(!HasRawControlChar(json),
            "empty AnchorPlatformMatrixToJson must not contain control chars");
    Require(json == R"({"total_anchors":0,"unique_pairs":0,"cells":[]})",
            "empty AnchorPlatformMatrixToJson should match canonical JSON");
  }
}

void TestPopulatedStoresAndEdgeCases() {
  // 1. Populated store & ledger with boundary checks, trimming, and deletions.
  {
    ScopedTempDir temp_dir("populated_digest");
    prismd::AuditLedger ledger(temp_dir.path / "audit");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const prismd::ProfileRecord p1 = store.CreateProfile(
        "HardenAlpha", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord p2 = store.CreateProfile(
        "HardenBeta", "real-windows11-rtx4070-us", "gecko");
    const prismd::ProfileRecord p3 = store.CreateProfile(
        "HardenGamma", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord deleted_prof = store.CreateProfile(
        "HardenDeleted", "real-windows11-rtx4070-us", "chromium");
    Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() &&
                !deleted_prof.id.empty(),
            "created profile ids should be non-empty");
    Require(store.DeleteProfile(deleted_prof.id),
            "deleting temporary profile should succeed");

    // 6 events across 3 active profiles -> events_per_profile_avg = 2.00.
    // Unique actions: "profile.create", "profile.clone", "profile.launch",
    // "unknown" -> 4.
    // Referenced profiles: p1, p2, ext-alpha, ext-beta -> 4.
    // Non-matching boundary strings (p3.id + "x", "xprofile_id=ignored") must
    // not be counted.
    ledger.Append("  profile.create\t ", p1.id);
    ledger.Append("profile.create", p1.id + "->" + p2.id);
    ledger.Append("profile.clone",
                  "profile_id=ext-alpha;profile_id=ext-beta|note=ok");
    ledger.Append("profile.launch",
                  "prefix_" + p3.id + " " + p3.id + "_suffix xprofile_id=skip");
    ledger.Append("", "heartbeat without profile");
    const prismd::AuditEntry last = ledger.Append(" \t\r\n ", "second unknown");

    const prismd::FleetAuditDigest digest =
        prismd::BuildFleetAuditDigest(ledger, store);

    Require(digest.chain_valid,
            "populated ledger chain_valid should be true");
    Require(digest.total_events == 6,
            "populated ledger total_events should be 6");
    Require(digest.latest_hash == last.hash,
            "populated ledger latest_hash should match final entry hash");
    Require(digest.unique_actions == 4,
            "trimmed and empty actions should collapse to 4 unique actions");
    Require(digest.unique_profiles_referenced == 4,
            "boundary-checked referenced profiles should equal 4");
    Require(std::isfinite(digest.events_per_profile_avg) &&
                std::fabs(digest.events_per_profile_avg - 2.0) < 1e-9,
            "events_per_profile_avg should divide by 3 active profiles (2.0)");

    const std::string json = prismd::FleetAuditDigestToJson(digest);
    Require(!HasRawControlChar(json),
            "populated FleetAuditDigestToJson must not contain control chars");
    Require(json.find("\"total_events\":6") != std::string::npos,
            "populated FleetAuditDigestToJson should serialize total_events");
    Require(json.find("\"unique_actions\":4") != std::string::npos,
            "populated FleetAuditDigestToJson should serialize unique_actions");
    Require(json.find("\"unique_profiles_referenced\":4") != std::string::npos,
            "populated FleetAuditDigestToJson should serialize referenced count");
    Require(json.find("\"events_per_profile_avg\":2.00") != std::string::npos,
            "populated FleetAuditDigestToJson should serialize 2.00 avg");
  }

  // 2. Empty profile store with events referencing zero profiles (no div-by-0).
  {
    ScopedTempDir temp_dir("empty_store_no_refs");
    prismd::AuditLedger ledger(temp_dir.path / "audit");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    ledger.Append("daemon.start", "boot=ok");
    const prismd::AuditEntry last =
        ledger.Append("daemon.health", "status=green");

    const prismd::FleetAuditDigest digest =
        prismd::BuildFleetAuditDigest(ledger, store);
    Require(digest.total_events == 2,
            "no-ref ledger total_events should be 2");
    Require(digest.chain_valid, "no-ref ledger chain_valid should be true");
    Require(digest.latest_hash == last.hash,
            "no-ref ledger latest_hash should match last hash");
    Require(digest.unique_actions == 2,
            "no-ref ledger unique_actions should be 2");
    Require(digest.unique_profiles_referenced == 0,
            "no-ref ledger unique_profiles_referenced should be 0");
    Require(std::isfinite(digest.events_per_profile_avg) &&
                std::fabs(digest.events_per_profile_avg - 0.0) < 1e-9,
            "no-ref ledger events_per_profile_avg should safely be 0.0");
  }

  // 3. Populated synthetic anchor matrix covering all GPU backends & ordering.
  {
    const std::vector<prismd::AnchorSummary> anchors = {
        {"s01", "Windows", "ANGLE (NVIDIA, Direct3D11 vs_5_0, Vulkan)", "UTC"},
        {"s02", "Windows", "ANGLE (AMD, d3d11 vs_5_0)", "UTC"},
        {"s03", "Windows", "ANGLE (NVIDIA, D3D12)", "UTC"},
        {"s04", "Windows", "ANGLE (Intel, D3D9)", "UTC"},
        {"s05", "macOS", "ANGLE (Apple, Metal Renderer: M3 Max)", "UTC"},
        {"s06", "Linux", "ANGLE (AMD, Vulkan 1.3.280)", "UTC"},
        {"s07", "Android", "Adreno 750 OpenGL ES 3.2", "UTC"},
        {"s08", "Android", "Mali-G715 GLES 3.2", "UTC"},
        {"s09", "Linux", "NVIDIA OpenGL 4.6 Core", "UTC"},
        {"s10", "Linux", "Dawn WebGPU Backend", "UTC"},
        {"s11", "Linux", "Google SwiftShader", "UTC"},
        {"s12", "Linux", "Mesa llvmpipe (LLVM 18.1)", "UTC"},
        {"s13", "BSD", "Custom Angles Renderer", "UTC"},
        {"s14", "BSD", "", "UTC"},
    };

    const prismd::AnchorPlatformMatrix matrix =
        prismd::BuildAnchorPlatformMatrix(anchors);

    Require(matrix.total_anchors == anchors.size(),
            "synthetic matrix total_anchors should equal input size");
    Require(matrix.unique_pairs == matrix.cells.size(),
            "synthetic matrix unique_pairs should match cells.size()");
    // Pairs with count=2: (Android, OpenGL ES), (BSD, Other),
    // (Linux, Software), (Windows, Direct3D11) -> 4 pairs of count 2
    // Remaining 6 pairs have count 1 -> total 10 unique pairs.
    Require(matrix.unique_pairs == 10,
            "synthetic matrix should produce 10 unique (os_family, backend) pairs");

    // Verify top 4 count=2 pairs are strictly sorted by os_family asc.
    Require(matrix.cells[0].os_family == "Android" &&
                matrix.cells[0].backend == "OpenGL ES" &&
                matrix.cells[0].count == 2,
            "cell 0 should be (Android, OpenGL ES) count=2");
    Require(matrix.cells[1].os_family == "BSD" &&
                matrix.cells[1].backend == "Other" &&
                matrix.cells[1].count == 2,
            "cell 1 should be (BSD, Other) count=2 (angles must not match gles)");
    Require(matrix.cells[2].os_family == "Linux" &&
                matrix.cells[2].backend == "Software" &&
                matrix.cells[2].count == 2,
            "cell 2 should be (Linux, Software) count=2");
    Require(matrix.cells[3].os_family == "Windows" &&
                matrix.cells[3].backend == "Direct3D11" &&
                matrix.cells[3].count == 2,
            "cell 3 should be (Windows, Direct3D11) count=2");

    std::size_t sum_counts = 0;
    double sum_pct = 0.0;
    for (std::size_t i = 0; i < matrix.cells.size(); ++i) {
      const auto& cell = matrix.cells[i];
      Require(cell.count > 0, "matrix cell count should be > 0");
      Require(std::isfinite(cell.percentage) && cell.percentage > 0.0 &&
                  cell.percentage <= 100.0,
              "matrix cell percentage should be finite and in (0, 100]");
      sum_counts += cell.count;
      sum_pct += cell.percentage;

      if (i > 0) {
        const auto& prev = matrix.cells[i - 1];
        const bool ordered =
            (prev.count > cell.count) ||
            (prev.count == cell.count &&
             (prev.os_family < cell.os_family ||
              (prev.os_family == cell.os_family &&
               prev.backend < cell.backend)));
        Require(ordered,
                "matrix cells must be strictly sorted by count desc, os_family asc, backend asc");
      }
    }
    Require(sum_counts == matrix.total_anchors,
            "synthetic matrix cell counts must sum to total_anchors");
    Require(std::fabs(sum_pct - 100.0) < 1e-6,
            "synthetic matrix cell percentages must sum to 100.0");

    const std::string json = prismd::AnchorPlatformMatrixToJson(matrix);
    Require(!HasRawControlChar(json),
            "synthetic AnchorPlatformMatrixToJson must not contain control chars");
    Require(json.find("\"backend\":\"WebGPU\"") != std::string::npos,
            "synthetic matrix JSON should include WebGPU backend");
    Require(json.find("\"backend\":\"Direct3D9\"") != std::string::npos,
            "synthetic matrix JSON should include Direct3D9 backend");
    Require(json.find("\"backend\":\"OpenGL\"") != std::string::npos,
            "synthetic matrix JSON should include OpenGL backend");
  }

  // 4. Built-in sample anchors integration check.
  {
    const std::vector<prismd::AnchorSummary> builtin =
        prismd::LoadBuiltinAnchors("../../tools/capture/samples");
    Require(!builtin.empty(),
            "LoadBuiltinAnchors should load built-in anchors");

    const prismd::AnchorPlatformMatrix matrix =
        prismd::BuildAnchorPlatformMatrix(builtin);
    Require(matrix.total_anchors == builtin.size(),
            "builtin matrix total_anchors should match anchor count");
    Require(matrix.unique_pairs == matrix.cells.size() &&
                matrix.unique_pairs > 0,
            "builtin matrix should have non-empty unique pairs");

    std::size_t sum_counts = 0;
    double sum_pct = 0.0;
    for (const auto& cell : matrix.cells) {
      sum_counts += cell.count;
      sum_pct += cell.percentage;
    }
    Require(sum_counts == matrix.total_anchors,
            "builtin cell counts must sum to total_anchors");
    Require(std::fabs(sum_pct - 100.0) < 1e-6,
            "builtin cell percentages must sum to 100.0");

    const std::string json = prismd::AnchorPlatformMatrixToJson(matrix);
    Require(!HasRawControlChar(json),
            "builtin AnchorPlatformMatrixToJson must not contain control chars");
  }
}

void TestJsonEscapingAndNonFinite() {
  // 1. FleetAuditDigestToJson escaping & non-finite clamping.
  {
    prismd::FleetAuditDigest custom{};
    custom.total_events = 9;
    custom.chain_valid = false;
    custom.latest_hash = "hash-\"quoted\"\\slash\b\f\n\r\t";
    custom.latest_hash.push_back('\0');
    custom.latest_hash.push_back('\x01');
    custom.latest_hash.push_back('\x07');
    custom.latest_hash.push_back('\x1f');
    custom.latest_hash.append("end\\\"");
    custom.unique_actions = 4;
    custom.unique_profiles_referenced = 3;

    const double non_finite_values[] = {
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
    };
    for (const double bad_val : non_finite_values) {
      custom.events_per_profile_avg = bad_val;
      const std::string json = prismd::FleetAuditDigestToJson(custom);

      Require(!HasRawControlChar(json),
              "FleetAuditDigestToJson must not emit any raw control chars");
      Require(json.find("\\\"quoted\\\"") != std::string::npos,
              "FleetAuditDigestToJson must escape double quotes");
      Require(json.find("\\\\slash") != std::string::npos,
              "FleetAuditDigestToJson must escape backslashes");
      Require(json.find("\\\\\\\"") != std::string::npos,
              "FleetAuditDigestToJson must escape backslash followed by quote");
      Require(json.find("nan") == std::string::npos &&
                  json.find("NaN") == std::string::npos &&
                  json.find("inf") == std::string::npos &&
                  json.find("Inf") == std::string::npos,
              "FleetAuditDigestToJson must not emit NaN or Inf");
      Require(json.find("\"events_per_profile_avg\":0.00") != std::string::npos,
              "FleetAuditDigestToJson must clamp non-finite avg to 0.00");
    }
  }

  // 2. AnchorPlatformMatrixToJson escaping & non-finite clamping.
  {
    prismd::AnchorPlatformMatrix custom{};
    custom.total_anchors = 3;
    custom.unique_pairs = 3;

    prismd::AnchorPlatformCell c1{};
    c1.os_family = "OS-\"quoted\"\\slash\b\f\n\r\t";
    c1.os_family.push_back('\0');
    c1.os_family.push_back('\x01');
    c1.os_family.push_back('\x1f');
    c1.backend = "GPU\\path\\\"end";
    c1.count = 1;
    c1.percentage = std::numeric_limits<double>::quiet_NaN();

    prismd::AnchorPlatformCell c2{};
    c2.os_family = "Linux\x07";
    c2.backend = "Vulkan\"1.3";
    c2.count = 1;
    c2.percentage = std::numeric_limits<double>::infinity();

    prismd::AnchorPlatformCell c3{};
    c3.os_family = "macOS";
    c3.backend = "Metal\\M3";
    c3.count = 1;
    c3.percentage = -std::numeric_limits<double>::infinity();

    custom.cells = {c1, c2, c3};

    const std::string json = prismd::AnchorPlatformMatrixToJson(custom);
    Require(!HasRawControlChar(json),
            "AnchorPlatformMatrixToJson must not emit any raw control chars");
    Require(json.find("\\\"quoted\\\"") != std::string::npos,
            "AnchorPlatformMatrixToJson must escape double quotes");
    Require(json.find("\\\\slash") != std::string::npos,
            "AnchorPlatformMatrixToJson must escape backslashes");
    Require(json.find("\\\\\\\"end") != std::string::npos,
            "AnchorPlatformMatrixToJson must escape backslash followed by quote");
    Require(json.find("nan") == std::string::npos &&
                json.find("NaN") == std::string::npos &&
                json.find("inf") == std::string::npos &&
                json.find("Inf") == std::string::npos,
            "AnchorPlatformMatrixToJson must not emit NaN or Inf");
    Require(json.find("\"percentage\":0.00") != std::string::npos,
            "AnchorPlatformMatrixToJson must clamp non-finite percentage to 0.00");
  }
}

void TestDeterminism() {
  // 1. FleetAuditDigest determinism across repeated calls.
  {
    ScopedTempDir temp_dir("determinism_digest");
    prismd::AuditLedger ledger(temp_dir.path / "audit");
    prismd::ProfileStore store(temp_dir.path / "profiles");

    const prismd::ProfileRecord p1 = store.CreateProfile(
        "DetAlpha", "real-windows11-rtx4070-us", "chromium");
    const prismd::ProfileRecord p2 = store.CreateProfile(
        "DetBeta", "real-windows11-rtx4070-us", "gecko");
    Require(!p1.id.empty() && !p2.id.empty(),
            "determinism profile ids should be non-empty");

    ledger.Append("profile.create", p1.id);
    ledger.Append("profile.clone", p1.id + "->" + p2.id);
    ledger.Append("proxy.assign", "profile_id=ext-det-1;ok=1");

    const prismd::FleetAuditDigest baseline =
        prismd::BuildFleetAuditDigest(ledger, store);
    const std::string baseline_json = prismd::FleetAuditDigestToJson(baseline);

    for (int iter = 0; iter < 5; ++iter) {
      const prismd::FleetAuditDigest current =
          prismd::BuildFleetAuditDigest(ledger, store);
      const std::string current_json = prismd::FleetAuditDigestToJson(current);
      Require(current.total_events == baseline.total_events &&
                  current.chain_valid == baseline.chain_valid &&
                  current.latest_hash == baseline.latest_hash &&
                  current.unique_actions == baseline.unique_actions &&
                  current.unique_profiles_referenced ==
                      baseline.unique_profiles_referenced &&
                  std::fabs(current.events_per_profile_avg -
                            baseline.events_per_profile_avg) < 1e-12,
              "BuildFleetAuditDigest must be deterministic across calls");
      Require(current_json == baseline_json,
              "FleetAuditDigestToJson must be deterministic across calls");
    }
  }

  // 2. AnchorPlatformMatrix determinism across repeated calls and permutations.
  {
    std::vector<prismd::AnchorSummary> anchors = {
        {"d1", "Windows", "ANGLE (NVIDIA, Direct3D11)", "UTC"},
        {"d2", "Linux", "ANGLE (Intel, Vulkan 1.3)", "UTC"},
        {"d3", "macOS", "Apple Metal", "UTC"},
        {"d4", "Windows", "ANGLE (AMD, D3D11)", "UTC"},
        {"d5", "Android", "Adreno OpenGL ES 3.2", "UTC"},
        {"d6", "Linux", "Mesa llvmpipe", "UTC"},
    };

    const prismd::AnchorPlatformMatrix baseline =
        prismd::BuildAnchorPlatformMatrix(anchors);
    const std::string baseline_json =
        prismd::AnchorPlatformMatrixToJson(baseline);

    // Reversed order.
    std::vector<prismd::AnchorSummary> reversed = anchors;
    std::reverse(reversed.begin(), reversed.end());
    const prismd::AnchorPlatformMatrix rev_matrix =
        prismd::BuildAnchorPlatformMatrix(reversed);
    Require(MatricesEqual(rev_matrix, baseline),
            "BuildAnchorPlatformMatrix must be invariant to reversed input");
    Require(prismd::AnchorPlatformMatrixToJson(rev_matrix) == baseline_json,
            "AnchorPlatformMatrixToJson must be invariant to reversed input");

    // Rotated orders across multiple iterations.
    for (std::size_t shift = 1; shift < anchors.size(); ++shift) {
      std::vector<prismd::AnchorSummary> rotated = anchors;
      std::rotate(rotated.begin(),
                  rotated.begin() + static_cast<std::ptrdiff_t>(shift),
                  rotated.end());
      const prismd::AnchorPlatformMatrix rot_matrix =
          prismd::BuildAnchorPlatformMatrix(rotated);
      Require(MatricesEqual(rot_matrix, baseline),
              "BuildAnchorPlatformMatrix must be invariant to rotated input");
      Require(prismd::AnchorPlatformMatrixToJson(rot_matrix) == baseline_json,
              "AnchorPlatformMatrixToJson must be invariant to rotated input");
    }

    // Built-in anchors order invariance.
    const std::vector<prismd::AnchorSummary> builtin =
        prismd::LoadBuiltinAnchors("../../tools/capture/samples");
    Require(!builtin.empty(),
            "LoadBuiltinAnchors should return anchors for determinism test");
    std::vector<prismd::AnchorSummary> builtin_rev = builtin;
    std::reverse(builtin_rev.begin(), builtin_rev.end());
    const std::string builtin_json = prismd::AnchorPlatformMatrixToJson(
        prismd::BuildAnchorPlatformMatrix(builtin));
    const std::string builtin_rev_json = prismd::AnchorPlatformMatrixToJson(
        prismd::BuildAnchorPlatformMatrix(builtin_rev));
    Require(builtin_json == builtin_rev_json,
            "built-in AnchorPlatformMatrixToJson must be order-invariant");
  }
}

}  // namespace

int main() {
  TestEmptyStores();
  TestPopulatedStoresAndEdgeCases();
  TestJsonEscapingAndNonFinite();
  TestDeterminism();

  std::cout
      << R"({"suite":"prismd_audit_digest_and_platform_matrix_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
