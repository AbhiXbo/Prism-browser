// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Profile Clone Planner and Export Planner

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "profile_clone_plan.h"
#include "profile_export_plan.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

bool ContainsWarning(const std::vector<std::string>& warnings,
                     const std::string& expected) {
  for (const auto& warning : warnings) {
    if (warning == expected) {
      return true;
    }
  }
  return false;
}

prismd::AnchorSummary MakeAnchor(const std::string& anchor_id,
                                 const std::string& os_family,
                                 const std::string& gpu_renderer = "NVIDIA RTX 4070") {
  prismd::AnchorSummary anchor{};
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = "UTC";
  return anchor;
}

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id,
                                  bool deleted = false,
                                  const std::string& engine_flavor = "chromium") {
  prismd::ProfileRecord rec{};
  rec.id = id;
  rec.name = name;
  rec.anchor_id = anchor_id;
  rec.engine_flavor = engine_flavor;
  rec.created_at = "2026-12-08T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::SnapshotRecord MakeSnapshot(const std::string& snapshot_id,
                                    const std::string& profile_id,
                                    const std::string& label) {
  prismd::SnapshotRecord snap{};
  snap.snapshot_id = snapshot_id;
  snap.profile_id = profile_id;
  snap.label = label;
  snap.created_at = "2026-12-08T00:00:00Z";
  snap.sha256 =
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  return snap;
}

std::string BuildAllControlCharsRaw() {
  std::string raw;
  raw.reserve(33);
  for (unsigned int i = 0; i < 0x20U; ++i) {
    raw.push_back(static_cast<char>(i));
  }
  raw.push_back(static_cast<char>(0x7FU));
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
  expected.append("\\u007f");
  return expected;
}

void RequireNoRawControlBytes(const std::string& json, const char* context) {
  for (unsigned char ch : json) {
    Require(ch >= 0x20U && ch != 0x7FU, context);
  }
}

// ---------------------------------------------------------------------------
// ProfileClonePlan Hardening Tests
// ---------------------------------------------------------------------------

void TestClonePlanEmptyStoresAndDefaultSource() {
  const prismd::ProfileRecord empty_source{};
  const std::vector<prismd::ProfileRecord> empty_profiles;
  const std::vector<prismd::AnchorSummary> empty_anchors;

  // Default count (3) with completely empty source, profiles, and anchors
  const prismd::ProfileClonePlan plan =
      prismd::BuildProfileClonePlan(empty_source, empty_profiles, empty_anchors);

  Require(plan.source_profile_id.empty(),
          "empty source should yield empty source_profile_id");
  Require(plan.source_name.empty(),
          "empty source should yield empty source_name");
  Require(plan.source_anchor_id.empty(),
          "empty source should yield empty source_anchor_id");
  Require(plan.source_os_family.empty(),
          "empty catalog should yield empty source_os_family");
  Require(plan.requested_count == 3, "default requested_count must be 3");
  Require(plan.clamped_count == 3, "default clamped_count must be 3");
  Require(plan.slots.size() == 3, "default plan must generate 3 slots");

  for (std::size_t i = 0; i < 3; ++i) {
    Require(plan.slots[i].index == i, "slot index must be sequential");
    Require(plan.slots[i].suggested_name ==
                ("Profile Clone " + std::to_string(i + 1)),
            "empty source name must fall back to Profile base name");
    Require(plan.slots[i].recommended_anchor_id.empty(),
            "empty source anchor fallback must be empty");
    Require(plan.slots[i].engine_flavor == "chromium",
            "empty engine_flavor must fall back to chromium");
  }

  Require(ContainsWarning(plan.warnings, "Source profile ID is missing or empty."),
          "empty source must warn on empty source profile ID");
  Require(
      ContainsWarning(
          plan.warnings,
          "Existing profile store is empty; clone collision checks are limited to the source profile."),
      "empty existing_profiles must emit empty store warning");
  Require(ContainsWarning(plan.warnings,
                          "Source profile anchor not found in catalog."),
          "empty catalog must warn on missing source anchor");
  Require(
      ContainsWarning(
          plan.warnings,
          "No same-OS anchors available in catalog; falling back to source profile anchor."),
      "empty catalog must warn on fallback to source anchor");
  Require(plan.warnings.size() == 4,
          "empty stores must emit all 4 expected warnings");

  const std::string json = prismd::ProfileClonePlanToJson(plan);
  RequireNoRawControlBytes(
      json, "empty stores ProfileClonePlanToJson must contain no control bytes");
  Require(
      json ==
          R"({"source_profile_id":"","source_name":"","source_anchor_id":"","source_os_family":"","requested_count":3,"clamped_count":3,"slots":[{"index":0,"suggested_name":"Profile Clone 1","recommended_anchor_id":"","engine_flavor":"chromium"},{"index":1,"suggested_name":"Profile Clone 2","recommended_anchor_id":"","engine_flavor":"chromium"},{"index":2,"suggested_name":"Profile Clone 3","recommended_anchor_id":"","engine_flavor":"chromium"}],"warnings":["Source profile ID is missing or empty.","Existing profile store is empty; clone collision checks are limited to the source profile.","Source profile anchor not found in catalog.","No same-OS anchors available in catalog; falling back to source profile anchor."]})",
      "empty stores ProfileClonePlanToJson must match canonical JSON");
}

void TestClonePlanNonexistentIdsAndMissingAnchors() {
  // Source profile ID does not exist in existing_profiles, and its anchor ID
  // does not exist in the catalog. Also include an existing record with an
  // empty ID (which must be ignored during collision checks).
  const prismd::ProfileRecord ghost_source =
      MakeProfile("p-nonexistent-999", "Ghost", "anc-missing-404", false, "gecko");
  const std::vector<prismd::ProfileRecord> existing = {
      MakeProfile("p-real-1", "Ghost Clone 1", "anc-win-1", false),
      MakeProfile("p-real-2", "Ghost Clone 2", "anc-mac-1", true),
      MakeProfile("", "Ghost Clone 3", "anc-win-2", false),
  };
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-1", "windows"),
      MakeAnchor("anc-mac-1", "macos"),
      MakeAnchor("", "windows"),
  };

  const prismd::ProfileClonePlan plan =
      prismd::BuildProfileClonePlan(ghost_source, existing, anchors, 2);

  Require(plan.source_profile_id == "p-nonexistent-999",
          "nonexistent source_profile_id must be preserved");
  Require(plan.source_anchor_id == "anc-missing-404",
          "nonexistent source_anchor_id must be preserved");
  Require(plan.source_os_family.empty(),
          "nonexistent anchor must leave source_os_family empty");
  Require(plan.slots.size() == 2, "must produce 2 slots");
  Require(plan.slots[0].suggested_name == "Ghost Clone 2",
          "must skip active Ghost Clone 1 and reuse deleted Ghost Clone 2");
  Require(plan.slots[1].suggested_name == "Ghost Clone 3",
          "must ignore empty-ID existing profile reserving Ghost Clone 3");
  Require(plan.slots[0].recommended_anchor_id == "anc-missing-404" &&
              plan.slots[1].recommended_anchor_id == "anc-missing-404",
          "missing anchor must fall back to source anchor_id for all slots");
  Require(plan.slots[0].engine_flavor == "gecko" &&
              plan.slots[1].engine_flavor == "gecko",
          "slots must preserve gecko engine_flavor");
  Require(ContainsWarning(plan.warnings,
                          "Source profile anchor not found in catalog."),
          "must warn on nonexistent source anchor");
  Require(ContainsWarning(
              plan.warnings,
              "No same-OS anchors available in catalog; falling back to source profile anchor."),
          "must warn on fallback to source anchor");

  // Source anchor present in catalog, but with an empty os_family:
  // source_anchor_found is true, yet no same-OS candidates are collected.
  const prismd::ProfileRecord blank_os_source =
      MakeProfile("p-blank-os", "BlankOS", "anc-blank-os");
  const std::vector<prismd::AnchorSummary> blank_os_anchors = {
      MakeAnchor("anc-blank-os", ""),
      MakeAnchor("anc-win-1", "windows"),
  };
  const prismd::ProfileClonePlan blank_os_plan = prismd::BuildProfileClonePlan(
      blank_os_source, {blank_os_source}, blank_os_anchors, 1);
  Require(blank_os_plan.source_os_family.empty(),
          "anchor with empty os_family must leave source_os_family empty");
  Require(!ContainsWarning(blank_os_plan.warnings,
                           "Source profile anchor not found in catalog."),
          "present anchor with empty os_family must not emit not-found warning");
  Require(ContainsWarning(
              blank_os_plan.warnings,
              "No same-OS anchors available in catalog; falling back to source profile anchor."),
          "empty os_family must emit fallback warning");
  Require(blank_os_plan.slots.size() == 1 &&
              blank_os_plan.slots[0].recommended_anchor_id == "anc-blank-os",
          "empty os_family must fall back to source anchor_id");

  // Control bytes in source profile metadata are stripped and emit warning
  const prismd::ProfileRecord dirty_source = MakeProfile(
      "p-\nctrl\x7f", "Dirty\tName", "anc-\rwin-1", false, "chrom\x01ium");
  const prismd::ProfileClonePlan dirty_plan = prismd::BuildProfileClonePlan(
      dirty_source, {dirty_source}, {MakeAnchor("anc-win-1", "windows")}, 1);
  Require(dirty_plan.source_profile_id == "p-ctrl",
          "control bytes must be stripped from source_profile_id");
  Require(dirty_plan.source_name == "DirtyName",
          "control bytes must be stripped from source_name");
  Require(dirty_plan.source_anchor_id == "anc-win-1",
          "control bytes must be stripped from source_anchor_id");
  Require(dirty_plan.source_os_family == "windows",
          "sanitized source_anchor_id must match catalog anchor");
  Require(dirty_plan.slots[0].engine_flavor == "chromium",
          "control bytes must be stripped from engine_flavor");
  Require(ContainsWarning(
              dirty_plan.warnings,
              "Control bytes were stripped from source profile metadata."),
          "dirty source metadata must emit control-byte stripping warning");
}

void TestClonePlanValidPlansClampingAndOrdering() {
  const prismd::ProfileRecord source =
      MakeProfile("p-src", "Ops", "anc-lin-src", false, "chromium");
  const std::vector<prismd::ProfileRecord> existing = {
      source,
      MakeProfile("p-u1", "Ops Clone 1", "anc-lin-used-b", false),
      MakeProfile("p-u2", "Ops Clone 2", "anc-lin-used-a", false),
      MakeProfile("p-del", "Ops Clone 3", "anc-lin-del", true),
  };
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-1", "windows"),
      MakeAnchor("anc-lin-unused-b", "linux"),
      MakeAnchor("anc-lin-unused-a", "linux"),
      MakeAnchor("anc-lin-unused-a", "linux"),  // duplicate
      MakeAnchor("anc-lin-used-b", "linux"),
      MakeAnchor("anc-lin-used-a", "linux"),
      MakeAnchor("anc-lin-del", "linux"),       // deleted profile -> unused
      MakeAnchor("anc-lin-src", "linux"),
      MakeAnchor("", "linux"),                  // empty anchor_id ignored
  };

  // Candidate order:
  // unused sorted: [anc-lin-del, anc-lin-unused-a, anc-lin-unused-b]
  // used sorted:   [anc-lin-used-a, anc-lin-used-b]
  // source last:   [anc-lin-src]
  const prismd::ProfileClonePlan exact_unused =
      prismd::BuildProfileClonePlan(source, existing, anchors, 3);
  Require(exact_unused.source_os_family == "linux",
          "source_os_family must be linux");
  Require(exact_unused.warnings.empty(),
          "3 unused anchors for 3 clones must emit zero warnings");
  Require(exact_unused.slots.size() == 3, "expected 3 slots");
  Require(exact_unused.slots[0].suggested_name == "Ops Clone 3" &&
              exact_unused.slots[0].recommended_anchor_id == "anc-lin-del",
          "slot 0 must pick Ops Clone 3 and anc-lin-del");
  Require(exact_unused.slots[1].suggested_name == "Ops Clone 4" &&
              exact_unused.slots[1].recommended_anchor_id == "anc-lin-unused-a",
          "slot 1 must pick Ops Clone 4 and anc-lin-unused-a");
  Require(exact_unused.slots[2].suggested_name == "Ops Clone 5" &&
              exact_unused.slots[2].recommended_anchor_id == "anc-lin-unused-b",
          "slot 2 must pick Ops Clone 5 and anc-lin-unused-b");

  // Reuse active-assigned anchors (6 slots == 6 distinct same-OS candidates)
  const prismd::ProfileClonePlan exact_all =
      prismd::BuildProfileClonePlan(source, existing, anchors, 6);
  Require(exact_all.slots.size() == 6, "expected 6 slots");
  Require(exact_all.slots[3].recommended_anchor_id == "anc-lin-used-a",
          "slot 3 must pick lexicographically first used anchor");
  Require(exact_all.slots[4].recommended_anchor_id == "anc-lin-used-b",
          "slot 4 must pick second used anchor");
  Require(exact_all.slots[5].recommended_anchor_id == "anc-lin-src",
          "slot 5 must pick source anchor last");
  Require(exact_all.warnings.size() == 1 &&
              exact_all.warnings[0] ==
                  "Insufficient unused same-OS anchors; reusing anchors already assigned to active profiles.",
          "reusing all 6 without cycling must emit reuse warning only");

  // Boundary clamping: 0 -> 1, 20 -> 20 (no clamp warning), SIZE_MAX -> 20
  const prismd::ProfileClonePlan zero_plan =
      prismd::BuildProfileClonePlan(source, existing, anchors, 0);
  Require(zero_plan.requested_count == 0 && zero_plan.clamped_count == 1 &&
              zero_plan.slots.size() == 1,
          "count 0 must clamp to 1");
  Require(ContainsWarning(
              zero_plan.warnings,
              "Requested clone count was clamped to the supported range [1, 20]."),
          "count 0 must emit clamp warning");

  const prismd::ProfileClonePlan max_exact =
      prismd::BuildProfileClonePlan(source, existing, anchors, 20);
  Require(max_exact.requested_count == 20 && max_exact.clamped_count == 20 &&
              max_exact.slots.size() == 20,
          "count 20 must not be clamped");
  Require(!ContainsWarning(
              max_exact.warnings,
              "Requested clone count was clamped to the supported range [1, 20]."),
          "count 20 must not emit clamp warning");
  Require(ContainsWarning(
              max_exact.warnings,
              "Insufficient distinct same-OS anchors in catalog; cycling available same-OS anchors."),
          "count 20 with 6 anchors must emit cycling warning");

  const prismd::ProfileClonePlan over_max = prismd::BuildProfileClonePlan(
      source, existing, anchors, std::numeric_limits<std::size_t>::max());
  Require(over_max.requested_count == std::numeric_limits<std::size_t>::max(),
          "SIZE_MAX requested_count must be preserved");
  Require(over_max.clamped_count == 20 && over_max.slots.size() == 20,
          "SIZE_MAX must safely clamp to 20 slots");
  Require(ContainsWarning(
              over_max.warnings,
              "Requested clone count was clamped to the supported range [1, 20]."),
          "SIZE_MAX must emit clamp warning");
}

void TestClonePlanJsonEscapingExhaustive() {
  const std::string all_ctrl = BuildAllControlCharsRaw();
  const std::string all_ctrl_escaped = BuildAllControlCharsExpectedEscaped();

  prismd::ProfileClonePlan plan{};
  plan.source_profile_id = std::string("id\"\\") + all_ctrl + "日本語";
  plan.source_name = "src\"name\\\b\f\n\r\t";
  plan.source_name.push_back('\0');
  plan.source_anchor_id = "anc\"\\/\x1f\x7f";
  plan.source_os_family = "os\"\\Ω";
  plan.requested_count = 2;
  plan.clamped_count = 2;

  prismd::CloneSlotPlan slot0{};
  slot0.index = 0;
  slot0.suggested_name = std::string("slot0\"\\") + all_ctrl;
  slot0.recommended_anchor_id = "rec\"\\0\n";
  slot0.engine_flavor = "chrom\"\\ium\t";

  prismd::CloneSlotPlan slot1{};
  slot1.index = 1;
  slot1.suggested_name = "slot1-UTF8-Δ";
  slot1.recommended_anchor_id = "rec1";
  slot1.engine_flavor = "gecko";

  plan.slots = {slot0, slot1};
  plan.warnings = {
      std::string("w0\"\\") + all_ctrl + "end",
      "w1/slash\"\\",
  };

  const std::string json = prismd::ProfileClonePlanToJson(plan);
  RequireNoRawControlBytes(
      json, "ProfileClonePlanToJson must never emit raw control bytes or DEL");

  const std::string expected =
      std::string(R"({"source_profile_id":"id\"\\)") + all_ctrl_escaped +
      R"(日本語","source_name":"src\"name\\\b\f\n\r\t\u0000","source_anchor_id":"anc\"\\/\u001f\u007f","source_os_family":"os\"\\Ω","requested_count":2,"clamped_count":2,"slots":[{"index":0,"suggested_name":"slot0\"\\)" +
      all_ctrl_escaped +
      R"(","recommended_anchor_id":"rec\"\\0\n","engine_flavor":"chrom\"\\ium\t"},{"index":1,"suggested_name":"slot1-UTF8-Δ","recommended_anchor_id":"rec1","engine_flavor":"gecko"}],"warnings":["w0\"\\)" +
      all_ctrl_escaped + R"(end","w1/slash\"\\"]})";

  Require(json == expected,
          "ProfileClonePlanToJson must escape all 0x00..0x1f/0x7f control bytes, quotes, and backslashes while preserving UTF-8");
}

void TestClonePlanDeterminismAndPermutationInvariance() {
  const prismd::ProfileRecord source =
      MakeProfile("p-det", "Det\"Source", "anc-mac-src", false, "gecko");
  std::vector<prismd::ProfileRecord> existing = {
      MakeProfile("p-1", "Det\"Source Clone 1", "anc-mac-used-1", false),
      MakeProfile("p-2", "Det\"Source Clone 3", "anc-mac-used-2", false),
      MakeProfile("p-3", "Det\"Source Clone 2", "anc-mac-del", true),
      source,
  };
  std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-mac-z", "macos"),
      MakeAnchor("anc-mac-a", "macos"),
      MakeAnchor("anc-mac-used-2", "macos"),
      MakeAnchor("anc-mac-used-1", "macos"),
      MakeAnchor("anc-mac-del", "macos"),
      MakeAnchor("anc-mac-src", "macos"),
      MakeAnchor("anc-win-1", "windows"),
  };

  const std::string baseline = prismd::ProfileClonePlanToJson(
      prismd::BuildProfileClonePlan(source, existing, anchors, 8));

  for (int i = 0; i < 32; ++i) {
    const std::string current = prismd::ProfileClonePlanToJson(
        prismd::BuildProfileClonePlan(source, existing, anchors, 8));
    Require(current == baseline,
            "BuildProfileClonePlan + ProfileClonePlanToJson must be deterministic");
  }

  // Reversing existing_profiles and anchors must produce identical output
  std::reverse(existing.begin(), existing.end());
  std::reverse(anchors.begin(), anchors.end());
  const std::string reversed = prismd::ProfileClonePlanToJson(
      prismd::BuildProfileClonePlan(source, existing, anchors, 8));
  Require(reversed == baseline,
          "BuildProfileClonePlan must be invariant to input vector ordering");
}

// ---------------------------------------------------------------------------
// ProfileExportPlan Hardening Tests
// ---------------------------------------------------------------------------

void TestExportPlanEmptyStoresAndNonexistentIds() {
  // Completely default/empty profile, empty snapshots, empty tags
  const prismd::ProfileRecord empty_profile{};
  const std::vector<prismd::SnapshotRecord> empty_snapshots;
  const std::vector<std::string> empty_tags;

  const prismd::ProfileExportPlan empty_plan = prismd::BuildProfileExportPlan(
      empty_profile, empty_snapshots, empty_tags, false, true);

  Require(empty_plan.profile_id.empty(), "empty profile_id must be empty");
  Require(empty_plan.profile_name.empty(), "empty profile_name must be empty");
  Require(empty_plan.anchor_id.empty(), "empty anchor_id must be empty");
  Require(empty_plan.engine_flavor.empty(), "empty engine_flavor must be empty");
  Require(empty_plan.include_snapshots, "include_snapshots must be true");
  Require(empty_plan.snapshot_count == 0, "snapshot_count must be 0");
  Require(empty_plan.tag_count == 0, "tag_count must be 0");
  Require(!empty_plan.has_active_relay, "has_active_relay must be false");
  Require(empty_plan.estimated_payload_bytes == 512ULL,
          "empty export base estimate must be 512 bytes");
  Require(empty_plan.encryption_cipher == "AES-256-GCM",
          "encryption_cipher must be AES-256-GCM");
  Require(empty_plan.kdf == "PBKDF2-HMAC-SHA256",
          "kdf must be PBKDF2-HMAC-SHA256");
  Require(empty_plan.warnings.size() == 1 &&
              empty_plan.warnings[0] == "Profile ID is missing or empty.",
          "empty profile export must warn on missing/empty profile ID");

  const std::string empty_json = prismd::ProfileExportPlanToJson(empty_plan);
  RequireNoRawControlBytes(
      empty_json, "empty ProfileExportPlanToJson must contain no control bytes");
  Require(
      empty_json ==
          R"({"profile_id":"","profile_name":"","anchor_id":"","engine_flavor":"","include_snapshots":true,"snapshot_count":0,"tag_count":0,"has_active_relay":false,"estimated_payload_bytes":512,"encryption_cipher":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","warnings":["Profile ID is missing or empty."]})",
      "empty ProfileExportPlanToJson must match canonical JSON");

  // Nonexistent/unknown profile ID and anchor ID with include_snapshots=false and 0 snapshots
  const prismd::ProfileRecord ghost = MakeProfile(
      "p-nonexistent-000", "Missing", "anc-nonexistent-000", false, "gecko");
  const prismd::ProfileExportPlan ghost_plan = prismd::BuildProfileExportPlan(
      ghost, empty_snapshots, empty_tags, false, false);
  Require(ghost_plan.profile_id == "p-nonexistent-000",
          "nonexistent profile_id must be preserved");
  Require(ghost_plan.anchor_id == "anc-nonexistent-000",
          "nonexistent anchor_id must be preserved");
  Require(!ghost_plan.include_snapshots && ghost_plan.snapshot_count == 0,
          "include_snapshots=false with 0 snapshots must report 0");
  Require(ghost_plan.estimated_payload_bytes == 512ULL,
          "nonexistent profile with no tags/snapshots must estimate 512 bytes");
  Require(ghost_plan.warnings.empty(),
          "nonexistent profile with non-empty ID and 0 snapshots must emit no warnings");

  // Control bytes in profile fields and tags are stripped and emit warning
  const prismd::ProfileRecord dirty_profile = MakeProfile(
      "p-\x02" "dirty", "Name\n\x7f", "anc\r-1", false, "gecko\t");
  const std::vector<std::string> dirty_tags = {std::string("ab\0cd", 5), "ef\n"};
  // Sanitized tag byte lengths: "abcd" (4) + "ef" (2) = 6 -> 512 + 6 = 518
  const prismd::ProfileExportPlan dirty_plan = prismd::BuildProfileExportPlan(
      dirty_profile, empty_snapshots, dirty_tags, false, true);
  Require(dirty_plan.profile_id == "p-dirty",
          "control bytes must be stripped from export profile_id");
  Require(dirty_plan.profile_name == "Name",
          "control bytes must be stripped from export profile_name");
  Require(dirty_plan.anchor_id == "anc-1",
          "control bytes must be stripped from export anchor_id");
  Require(dirty_plan.engine_flavor == "gecko",
          "control bytes must be stripped from export engine_flavor");
  Require(dirty_plan.estimated_payload_bytes == 518ULL,
          "tag byte estimate must use sanitized tag lengths");
  Require(ContainsWarning(
              dirty_plan.warnings,
              "Control bytes were stripped from profile export metadata."),
          "dirty export metadata must emit control-byte stripping warning");
}

void TestExportPlanValidPlansScalingAndWarningMatrix() {
  const std::vector<prismd::SnapshotRecord> two_snaps = {
      MakeSnapshot("s-1", "p-valid", "init"),
      MakeSnapshot("s-2", "p-valid", "steady"),
  };
  const std::vector<std::string> tags = {"", "alpha", "beta-123"};  // 0 + 5 + 8 = 13 bytes

  // Exhaustive 2x2x2 matrix of (deleted, has_active_relay, include_snapshots)
  for (int del = 0; del <= 1; ++del) {
    for (int relay = 0; relay <= 1; ++relay) {
      for (int inc = 0; inc <= 1; ++inc) {
        const bool is_deleted = (del == 1);
        const bool has_relay = (relay == 1);
        const bool include_snaps = (inc == 1);

        const prismd::ProfileRecord profile = MakeProfile(
            "p-matrix", "Matrix", "anc-win-1", is_deleted, "chromium");
        const prismd::ProfileExportPlan plan = prismd::BuildProfileExportPlan(
            profile, two_snaps, tags, has_relay, include_snaps);

        Require(plan.include_snapshots == include_snaps,
                "include_snapshots must match input");
        Require(plan.snapshot_count == (include_snaps ? 2U : 0U),
                "snapshot_count must reflect include_snapshots");
        Require(plan.tag_count == 3U,
                "tag_count must include empty strings in tags vector");
        Require(plan.has_active_relay == has_relay,
                "has_active_relay must match input");

        const std::uint64_t expected_bytes =
            512ULL + 13ULL + (include_snaps ? (2ULL * 1024ULL) : 0ULL);
        Require(plan.estimated_payload_bytes == expected_bytes,
                "estimated_payload_bytes must match exact formula");

        std::vector<std::string> expected_warnings;
        if (is_deleted) {
          expected_warnings.push_back("Profile is marked deleted.");
        }
        if (has_relay) {
          expected_warnings.push_back(
              "Active proxy relay credentials are excluded from encrypted profile bundles.");
        }
        if (!include_snaps) {
          expected_warnings.push_back(
              "Existing snapshots excluded by export options.");
        }
        Require(plan.warnings == expected_warnings,
                "warnings must match exact canonical subset and ordering");
      }
    }
  }

  // Large scaling check: 100 snapshots + 50 tags of 10 bytes each
  std::vector<prismd::SnapshotRecord> many_snaps;
  many_snaps.reserve(100);
  for (std::size_t i = 0; i < 100; ++i) {
    many_snaps.push_back(
        MakeSnapshot("snap-" + std::to_string(i), "p-scale", "lbl"));
  }
  std::vector<std::string> many_tags(50, "0123456789");
  const prismd::ProfileRecord scale_profile =
      MakeProfile("p-scale", "Scale", "anc-mac-9", false, "gecko");
  const prismd::ProfileExportPlan scale_plan = prismd::BuildProfileExportPlan(
      scale_profile, many_snaps, many_tags, false, true);
  // 512 + (50 * 10) + (100 * 1024) = 512 + 500 + 102400 = 103412
  Require(scale_plan.snapshot_count == 100, "scale snapshot_count must be 100");
  Require(scale_plan.tag_count == 50, "scale tag_count must be 50");
  Require(scale_plan.estimated_payload_bytes == 103412ULL,
          "scale estimated_payload_bytes must equal 103412");
  Require(scale_plan.warnings.empty(),
          "valid scale export plan must have no warnings");
}

void TestExportPlanJsonEscapingExhaustive() {
  const std::string all_ctrl = BuildAllControlCharsRaw();
  const std::string all_ctrl_escaped = BuildAllControlCharsExpectedEscaped();

  prismd::ProfileExportPlan plan{};
  plan.profile_id = std::string("pid\"\\") + all_ctrl + "日本語";
  plan.profile_name = "pname\"\\\b\f\n\r\t";
  plan.profile_name.push_back('\0');
  plan.anchor_id = "anc\"\\/\x1f\x7f";
  plan.engine_flavor = "eng\"\\Ω";
  plan.include_snapshots = false;
  plan.snapshot_count = 0;
  plan.tag_count = 4;
  plan.has_active_relay = true;
  plan.estimated_payload_bytes = 777ULL;
  plan.encryption_cipher = "AES-\"256\"\\GCM\n";
  plan.kdf = "PBKDF2\tHMAC\\SHA256";
  plan.warnings = {
      std::string("ew0\"\\") + all_ctrl + "Δ",
      "ew1/slash\"\\",
  };

  const std::string json = prismd::ProfileExportPlanToJson(plan);
  RequireNoRawControlBytes(
      json, "ProfileExportPlanToJson must never emit raw control bytes or DEL");

  const std::string expected =
      std::string(R"({"profile_id":"pid\"\\)") + all_ctrl_escaped +
      R"(日本語","profile_name":"pname\"\\\b\f\n\r\t\u0000","anchor_id":"anc\"\\/\u001f\u007f","engine_flavor":"eng\"\\Ω","include_snapshots":false,"snapshot_count":0,"tag_count":4,"has_active_relay":true,"estimated_payload_bytes":777,"encryption_cipher":"AES-\"256\"\\GCM\n","kdf":"PBKDF2\tHMAC\\SHA256","warnings":["ew0\"\\)" +
      all_ctrl_escaped + R"(Δ","ew1/slash\"\\"]})";

  Require(json == expected,
          "ProfileExportPlanToJson must escape all 0x00..0x1f/0x7f control bytes, quotes, and backslashes while preserving UTF-8");
}

void TestExportPlanDeterminism() {
  const prismd::ProfileRecord profile =
      MakeProfile("p-exp-det", "Export\"Det\\1", "anc-win-7", true, "chromium");
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("s-1", "p-exp-det", "a"),
      MakeSnapshot("s-2", "p-exp-det", "b"),
      MakeSnapshot("s-3", "p-exp-det", "c"),
  };
  std::vector<std::string> tags = {"finance", "eu-central", "vip"};

  const std::string baseline = prismd::ProfileExportPlanToJson(
      prismd::BuildProfileExportPlan(profile, snapshots, tags, true, false));

  for (int i = 0; i < 32; ++i) {
    const std::string current = prismd::ProfileExportPlanToJson(
        prismd::BuildProfileExportPlan(profile, snapshots, tags, true, false));
    Require(current == baseline,
            "BuildProfileExportPlan + ProfileExportPlanToJson must be deterministic");
  }

  // Permuting tags order must produce identical payload estimate and JSON
  std::reverse(tags.begin(), tags.end());
  const std::string permuted = prismd::ProfileExportPlanToJson(
      prismd::BuildProfileExportPlan(profile, snapshots, tags, true, false));
  Require(permuted == baseline,
          "BuildProfileExportPlan must be invariant to tag ordering");
}

}  // namespace

int main() {
  TestClonePlanEmptyStoresAndDefaultSource();
  TestClonePlanNonexistentIdsAndMissingAnchors();
  TestClonePlanValidPlansClampingAndOrdering();
  TestClonePlanJsonEscapingExhaustive();
  TestClonePlanDeterminismAndPermutationInvariance();

  TestExportPlanEmptyStoresAndNonexistentIds();
  TestExportPlanValidPlansScalingAndWarningMatrix();
  TestExportPlanJsonEscapingExhaustive();
  TestExportPlanDeterminism();

  std::cout
      << R"({"suite":"prismd_clone_and_export_plan_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
