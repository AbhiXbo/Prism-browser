// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (ProfileBundle, AnchorLookup)

#include "anchor_catalog.h"
#include "anchor_lookup.h"
#include "crypto_vault.h"
#include "profile_bundle.h"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

bool IsHex64(const std::string& value) {
  if (value.size() != 64) {
    return false;
  }
  for (unsigned char c : value) {
    if (!std::isxdigit(c)) {
      return false;
    }
  }
  return true;
}

void TestBuildProfileBundle() {
  prismd::ProfileRecord profile;
  profile.id = "prof_0001";
  profile.name = "Research \"Alpha\"";
  profile.anchor_id = "win11_rtx4070_us";
  profile.engine_flavor = "chromium";
  profile.created_at = "2026-12-06T12:00:00Z";

  prismd::ProfileMeta meta;
  meta.profile_id = profile.id;
  meta.group_name = "ops-team";
  meta.tags_csv = "priority,eu-west";
  meta.notes = "line1\nline2\\end";

  const prismd::ProfileBundle bundle = prismd::BuildProfileBundle(profile, meta);
  PRISM_REQUIRE(!bundle.json_payload.empty());
  PRISM_REQUIRE(bundle.json_payload.front() == '{');
  PRISM_REQUIRE(bundle.json_payload.back() == '}');

  // Verify profile ID, fields, and escaped metadata appear in JSON payload.
  PRISM_REQUIRE(bundle.json_payload.find("\"id\":\"prof_0001\"") != std::string::npos);
  PRISM_REQUIRE(bundle.json_payload.find("\"name\":\"Research \\\"Alpha\\\"\"") !=
                std::string::npos);
  PRISM_REQUIRE(bundle.json_payload.find("\"anchor_id\":\"win11_rtx4070_us\"") !=
                std::string::npos);
  PRISM_REQUIRE(bundle.json_payload.find("\"engine_flavor\":\"chromium\"") !=
                std::string::npos);
  PRISM_REQUIRE(bundle.json_payload.find("\"group_name\":\"ops-team\"") !=
                std::string::npos);
  PRISM_REQUIRE(bundle.json_payload.find("\"tags_csv\":\"priority,eu-west\"") !=
                std::string::npos);
  PRISM_REQUIRE(bundle.json_payload.find("\"notes\":\"line1\\nline2\\\\end\"") !=
                std::string::npos);

  // Verify 64-hex SHA-256 digest and determinism.
  PRISM_REQUIRE(IsHex64(bundle.sha256));
  PRISM_REQUIRE(bundle.sha256 == prismd::Sha256Hex(bundle.json_payload));

  const prismd::ProfileBundle repeat = prismd::BuildProfileBundle(profile, meta);
  PRISM_REQUIRE(repeat.json_payload == bundle.json_payload);
  PRISM_REQUIRE(repeat.sha256 == bundle.sha256);

  // Verify std::nullopt metadata produces empty metadata fields and distinct digest.
  const prismd::ProfileBundle no_meta = prismd::BuildProfileBundle(profile, std::nullopt);
  PRISM_REQUIRE(!no_meta.json_payload.empty());
  PRISM_REQUIRE(no_meta.json_payload.find("\"id\":\"prof_0001\"") != std::string::npos);
  PRISM_REQUIRE(no_meta.json_payload.find("\"group_name\":\"\"") != std::string::npos);
  PRISM_REQUIRE(no_meta.json_payload.find("\"tags_csv\":\"\"") != std::string::npos);
  PRISM_REQUIRE(no_meta.json_payload.find("\"notes\":\"\"") != std::string::npos);
  PRISM_REQUIRE(IsHex64(no_meta.sha256));
  PRISM_REQUIRE(no_meta.sha256 == prismd::Sha256Hex(no_meta.json_payload));
  PRISM_REQUIRE(no_meta.sha256 != bundle.sha256);
}

void TestFindAndFilterAnchors() {
  // Exercise fallback catalog loader as well as explicit multi-entry filtering.
  const auto fallback = prismd::LoadBuiltinAnchors(
      std::filesystem::path("/nonexistent/prismd/capture/samples/bundle_lookup_test"));
  PRISM_REQUIRE(fallback.size() == 4);

  const auto found_fallback = prismd::FindAnchorById(fallback, fallback.front().anchor_id);
  PRISM_REQUIRE(found_fallback.has_value());
  PRISM_REQUIRE(found_fallback->anchor_id == fallback.front().anchor_id);
  PRISM_REQUIRE(found_fallback->os_family == fallback.front().os_family);

  const std::vector<prismd::AnchorSummary> catalog = {
      {"anc_win_01", "Windows", "NVIDIA GeForce RTX 4070", "America/New_York"},
      {"anc_mac_01", "macOS", "Apple M3 Pro", "America/Los_Angeles"},
      {"anc_lin_01", "Linux", "AMD Radeon RX 7800 XT", "Europe/Berlin"},
      {"anc_win_02", "windows", "Intel Iris Xe Graphics", "Europe/London"},
  };

  // FindAnchorById: known ID returns matching entry.
  const auto found = prismd::FindAnchorById(catalog, "anc_mac_01");
  PRISM_REQUIRE(found.has_value());
  PRISM_REQUIRE(found->anchor_id == "anc_mac_01");
  PRISM_REQUIRE(found->os_family == "macOS");
  PRISM_REQUIRE(found->gpu_renderer == "Apple M3 Pro");
  PRISM_REQUIRE(found->timezone == "America/Los_Angeles");

  // FindAnchorById: unknown ID returns std::nullopt.
  const auto missing = prismd::FindAnchorById(catalog, "anc_does_not_exist");
  PRISM_REQUIRE(!missing.has_value());

  // FilterAnchorsByOs: case-insensitive matching across mixed-case catalog entries.
  const auto win_lower = prismd::FilterAnchorsByOs(catalog, "windows");
  const auto win_upper = prismd::FilterAnchorsByOs(catalog, "WINDOWS");
  const auto win_mixed = prismd::FilterAnchorsByOs(catalog, "WiNdOwS");
  PRISM_REQUIRE(win_lower.size() == 2);
  PRISM_REQUIRE(win_upper.size() == 2);
  PRISM_REQUIRE(win_mixed.size() == 2);
  PRISM_REQUIRE(win_lower[0].anchor_id == "anc_win_01");
  PRISM_REQUIRE(win_lower[1].anchor_id == "anc_win_02");
  PRISM_REQUIRE(win_upper[0].anchor_id == "anc_win_01");
  PRISM_REQUIRE(win_mixed[1].anchor_id == "anc_win_02");

  const auto mac_filtered = prismd::FilterAnchorsByOs(catalog, "MACOS");
  PRISM_REQUIRE(mac_filtered.size() == 1);
  PRISM_REQUIRE(mac_filtered[0].anchor_id == "anc_mac_01");

  const auto linux_filtered = prismd::FilterAnchorsByOs(catalog, "lInUx");
  PRISM_REQUIRE(linux_filtered.size() == 1);
  PRISM_REQUIRE(linux_filtered[0].anchor_id == "anc_lin_01");

  // FilterAnchorsByOs: unknown OS returns empty; empty filter returns full catalog.
  const auto none_filtered = prismd::FilterAnchorsByOs(catalog, "plan9");
  PRISM_REQUIRE(none_filtered.empty());

  const auto all_filtered = prismd::FilterAnchorsByOs(catalog, "");
  PRISM_REQUIRE(all_filtered.size() == catalog.size());
}

}  // namespace

int main() {
  TestBuildProfileBundle();
  TestFindAndFilterAnchors();

  std::cout << "{\"suite\":\"prismd_bundle_and_lookup\",\"status\":\"PASS\"}\n";
  return 0;
}
