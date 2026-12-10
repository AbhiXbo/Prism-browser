// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Fleet Inventory Report and Anchor
// Diversity Analyzer

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "anchor_diversity.h"
#include "fleet_inventory.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

bool NearlyEqual(double lhs, double rhs, double eps = 1e-9) {
  return std::fabs(lhs - rhs) <= eps;
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_inv_div_hardening_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

struct RelayGuard {
  prismd::ProxyRelayManager& relays;
  ~RelayGuard() { relays.StopAll(); }
};

bool HasNoRawControlChars(std::string_view json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return false;
    }
  }
  return true;
}

const prismd::FleetInventoryItem* FindInventoryItem(
    const prismd::FleetInventoryReport& report, const std::string& profile_id) {
  for (const prismd::FleetInventoryItem& item : report.items) {
    if (item.profile_id == profile_id) {
      return &item;
    }
  }
  return nullptr;
}

bool EqualInventoryReports(const prismd::FleetInventoryReport& lhs,
                           const prismd::FleetInventoryReport& rhs) {
  if (lhs.total_active_profiles != rhs.total_active_profiles ||
      lhs.total_snapshots != rhs.total_snapshots ||
      lhs.total_active_relays != rhs.total_active_relays ||
      lhs.total_anchors != rhs.total_anchors ||
      lhs.items.size() != rhs.items.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.items.size(); ++i) {
    const prismd::FleetInventoryItem& a = lhs.items[i];
    const prismd::FleetInventoryItem& b = rhs.items[i];
    if (a.profile_id != b.profile_id || a.name != b.name ||
        a.anchor_id != b.anchor_id || a.anchor_valid != b.anchor_valid ||
        a.engine_flavor != b.engine_flavor || a.group_name != b.group_name ||
        a.snapshot_count != b.snapshot_count ||
        a.relay_active != b.relay_active) {
      return false;
    }
  }
  return true;
}

bool EqualDiversityReports(const prismd::AnchorDiversityReport& lhs,
                           const prismd::AnchorDiversityReport& rhs) {
  if (lhs.active_profiles != rhs.active_profiles ||
      lhs.distinct_anchors_used != rhs.distinct_anchors_used ||
      lhs.distinct_os_families_used != rhs.distinct_os_families_used ||
      lhs.max_profiles_on_same_anchor != rhs.max_profiles_on_same_anchor ||
      !NearlyEqual(lhs.diversity_ratio, rhs.diversity_ratio) ||
      lhs.collisions_detected != rhs.collisions_detected ||
      lhs.overused_anchors.size() != rhs.overused_anchors.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.overused_anchors.size(); ++i) {
    if (lhs.overused_anchors[i].anchor_id !=
            rhs.overused_anchors[i].anchor_id ||
        lhs.overused_anchors[i].profile_count !=
            rhs.overused_anchors[i].profile_count) {
      return false;
    }
  }
  return true;
}

void AssertDiversityInvariants(const prismd::AnchorDiversityReport& report) {
  Require(std::isfinite(report.diversity_ratio),
          "diversity_ratio must always be finite");
  Require(report.diversity_ratio >= 0.0 && report.diversity_ratio <= 1.0,
          "diversity_ratio must be bounded within [0.0, 1.0]");
  Require(report.distinct_anchors_used <= report.active_profiles,
          "distinct_anchors_used cannot exceed active_profiles");
  Require(report.distinct_os_families_used <= report.distinct_anchors_used,
          "distinct_os_families_used cannot exceed distinct_anchors_used");
  Require(report.max_profiles_on_same_anchor <= report.active_profiles,
          "max_profiles_on_same_anchor cannot exceed active_profiles");
  Require(report.collisions_detected ==
              (report.max_profiles_on_same_anchor > 1),
          "collisions_detected must match max_profiles_on_same_anchor > 1");

  if (report.active_profiles == 0) {
    Require(report.distinct_anchors_used == 0,
            "zero active profiles implies zero distinct anchors");
    Require(report.distinct_os_families_used == 0,
            "zero active profiles implies zero distinct OS families");
    Require(report.max_profiles_on_same_anchor == 0,
            "zero active profiles implies max_profiles_on_same_anchor == 0");
    Require(NearlyEqual(report.diversity_ratio, 1.0),
            "zero active profiles must report diversity_ratio == 1.0");
    Require(!report.collisions_detected,
            "zero active profiles cannot detect collisions");
    Require(report.overused_anchors.empty(),
            "zero active profiles must have empty overused_anchors");
  } else {
    const double expected_ratio =
        static_cast<double>(report.distinct_anchors_used) /
        static_cast<double>(report.active_profiles);
    Require(NearlyEqual(report.diversity_ratio, expected_ratio),
            "diversity_ratio must equal distinct_anchors_used / active_profiles");
    if (report.distinct_anchors_used > 0) {
      const double min_nonzero =
          1.0 / static_cast<double>(report.active_profiles);
      Require(report.diversity_ratio + 1e-12 >= min_nonzero,
              "non-zero distinct anchors ratio must be >= 1 / active_profiles");
    } else {
      Require(NearlyEqual(report.diversity_ratio, 0.0),
              "zero distinct anchors with active profiles must have ratio 0.0");
    }
  }

  std::size_t overused_sum = 0;
  for (std::size_t i = 0; i < report.overused_anchors.size(); ++i) {
    const prismd::OverusedAnchor& entry = report.overused_anchors[i];
    Require(!entry.anchor_id.empty(),
            "overused_anchors must never contain empty anchor_id");
    Require(entry.profile_count >= 2,
            "overused anchor must have profile_count >= 2");
    Require(entry.profile_count <= report.max_profiles_on_same_anchor,
            "overused anchor count cannot exceed max_profiles_on_same_anchor");
    overused_sum += entry.profile_count;
    if (i > 0) {
      const prismd::OverusedAnchor& prev = report.overused_anchors[i - 1];
      const bool ordered = (prev.profile_count > entry.profile_count) ||
                           (prev.profile_count == entry.profile_count &&
                            prev.anchor_id < entry.anchor_id);
      Require(ordered,
              "overused_anchors must be strictly sorted by count DESC, "
              "anchor_id ASC");
    }
  }
  Require(overused_sum <= report.active_profiles,
          "sum of overused anchor counts cannot exceed active_profiles");
  Require(report.collisions_detected == !report.overused_anchors.empty(),
          "collisions_detected must agree with !overused_anchors.empty()");
}

void TestEmptyStoresAndOrphanResources() {
  ScopedTempDir temp_dir("empty_and_orphans");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  RelayGuard relay_guard{relays};
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  // 1. Completely empty stores and empty anchor catalog.
  const std::vector<prismd::AnchorSummary> empty_anchors;
  const prismd::FleetInventoryReport empty_report = prismd::BuildFleetInventory(
      store, snapshots, relays, meta_store, empty_anchors);
  Require(empty_report.total_active_profiles == 0,
          "empty store total_active_profiles should be 0");
  Require(empty_report.total_snapshots == 0,
          "empty store total_snapshots should be 0");
  Require(empty_report.total_active_relays == 0,
          "empty store total_active_relays should be 0");
  Require(empty_report.total_anchors == 0,
          "empty store total_anchors should be 0");
  Require(empty_report.items.empty(), "empty store items must be empty");
  Require(
      prismd::FleetInventoryToJson(empty_report) ==
          R"({"total_active_profiles":0,"total_snapshots":0,"total_active_relays":0,"total_anchors":0,"items":[]})",
      "empty inventory JSON must match canonical representation");

  // 2. Orphan metadata, orphan snapshot, and orphan relay with zero active
  // profiles (including deleted-only profiles) must not leak into totals.
  const prismd::ProfileRecord deleted_prof =
      store.CreateProfile("GhostProfile", "anc-win-01", "chromium");
  Require(meta_store.SetMeta(deleted_prof.id, "ghost-group", "tag", "note")
                  .group_name == "ghost-group",
          "setting metadata on soon-deleted profile should succeed");
  Require(meta_store.SetMeta("orphan-prof-id", "orphan-group", "x", "y")
                  .group_name == "orphan-group",
          "setting metadata on orphan profile id should succeed");
  Require(snapshots.CreateSnapshot(deleted_prof, "ghost-snap").has_value(),
          "creating snapshot on soon-deleted profile should succeed");

  prismd::ProxyRelayConfig orphan_relay{};
  orphan_relay.profile_id = "orphan-prof-id";
  orphan_relay.upstream_scheme = "http";
  orphan_relay.upstream_host = "127.0.0.1";
  orphan_relay.upstream_port = 18101;
  Require(relays.StartRelay(orphan_relay).has_value(),
          "starting orphan relay should succeed");

  prismd::ProxyRelayConfig deleted_relay{};
  deleted_relay.profile_id = deleted_prof.id;
  deleted_relay.upstream_scheme = "socks5";
  deleted_relay.upstream_host = "127.0.0.1";
  deleted_relay.upstream_port = 18102;
  Require(relays.StartRelay(deleted_relay).has_value(),
          "starting relay for deleted profile should succeed");

  Require(store.DeleteProfile(deleted_prof.id),
          "deleting ghost profile should succeed");

  const std::vector<prismd::AnchorSummary> anchors_with_blank = {
      {"", "windows", "Empty ID Anchor", "UTC"},
      {"anc-win-01", "windows", "ANGLE (RTX 4080)", "UTC"},
      {"anc-mac-01", "macos", "Apple M3 Max", "America/New_York"},
  };
  const prismd::FleetInventoryReport deleted_only_report =
      prismd::BuildFleetInventory(store, snapshots, relays, meta_store,
                                  anchors_with_blank);
  Require(deleted_only_report.total_active_profiles == 0,
          "deleted-only store must report 0 active profiles");
  Require(deleted_only_report.total_snapshots == 0,
          "orphan and deleted snapshots must not count toward total_snapshots");
  Require(deleted_only_report.total_active_relays == 0,
          "orphan and deleted relays must not count toward total_active_relays");
  Require(deleted_only_report.total_anchors == 3,
          "total_anchors should equal anchors.size()");
  Require(deleted_only_report.items.empty(),
          "deleted-only store must produce empty items");
  Require(
      prismd::FleetInventoryToJson(deleted_only_report) ==
          R"({"total_active_profiles":0,"total_snapshots":0,"total_active_relays":0,"total_anchors":3,"items":[]})",
      "deleted-only inventory JSON must match canonical representation");

  // 3. Empty and deleted-only AnchorDiversity checks.
  const std::vector<prismd::ProfileRecord> empty_profiles;
  const prismd::AnchorDiversityReport empty_div =
      prismd::ComputeAnchorDiversity(empty_profiles, empty_anchors);
  AssertDiversityInvariants(empty_div);
  Require(
      prismd::AnchorDiversityToJson(empty_div) ==
          R"({"active_profiles":0,"distinct_anchors_used":0,"distinct_os_families_used":0,"max_profiles_on_same_anchor":0,"diversity_ratio":1.000000,"collisions_detected":false,"overused_anchors":[]})",
      "empty diversity JSON must match canonical representation");

  const std::vector<prismd::ProfileRecord> deleted_profiles = {
      {"del-1", "D1", "anc-win-01", "chromium", "", true},
      {"del-2", "D2", "anc-win-01", "gecko", "", true},
      {"del-3", "D3", "", "chromium", "", true},
  };
  const prismd::AnchorDiversityReport deleted_div =
      prismd::ComputeAnchorDiversity(deleted_profiles, anchors_with_blank);
  AssertDiversityInvariants(deleted_div);
  Require(EqualDiversityReports(empty_div, deleted_div),
          "deleted-only diversity report must match empty diversity report");
}

void TestPopulatedDiverseAnchorsOsesAndLifecycleTransitions() {
  ScopedTempDir temp_dir("populated_diverse");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  RelayGuard relay_guard{relays};
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"", "windows", "Ignored Empty Anchor", "UTC"},
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
      {"anc-win-02", "windows", "ANGLE (AMD RX 7800 XT)", "America/Chicago"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/New_York"},
      {"anc-lin-01", "linux", "Mesa Intel Iris Xe", "Europe/Berlin"},
      {"anc-and-01", "android", "Adreno 740", "Asia/Tokyo"},
      {"anc-ios-01", "ios", "Apple A17 Pro", "Europe/London"},
      {"anc-no-os", "", "Generic GPU", "UTC"},
  };

  const prismd::ProfileRecord p_win1 =
      store.CreateProfile("WinPrimary", "anc-win-01", "chromium");
  const prismd::ProfileRecord p_win2 =
      store.CreateProfile("WinSecondary", "anc-win-02", "gecko");
  const prismd::ProfileRecord p_mac =
      store.CreateProfile("MacWork", "anc-mac-01", "chromium");
  const prismd::ProfileRecord p_lin =
      store.CreateProfile("LinuxLab", "anc-lin-01", "gecko");
  const prismd::ProfileRecord p_and =
      store.CreateProfile("AndroidMob", "anc-and-01", "chromium");
  const prismd::ProfileRecord p_ios =
      store.CreateProfile("IosMob", "anc-ios-01", "chromium");
  const prismd::ProfileRecord p_unknown =
      store.CreateProfile("UnknownAnchor", "anc-missing-404", "gecko");
  // ProfileStore defaults empty anchor_id to "windows-11-rtx3060" (unlisted in
  // our custom catalog above, so anchor_valid must be false).
  const prismd::ProfileRecord p_default_anchor =
      store.CreateProfile("DefaultAnchor", "", "chromium");
  const prismd::ProfileRecord p_deleted =
      store.CreateProfile("RetiredWin", "anc-win-01", "chromium");

  Require(meta_store.SetMeta(p_win1.id, "core-win", "prod", "win1")
                  .group_name == "core-win",
          "meta set p_win1");
  Require(meta_store.SetMeta(p_mac.id, "core-mac", "prod", "mac").group_name ==
              "core-mac",
          "meta set p_mac");
  Require(meta_store.SetMeta(p_and.id, "mobile", "qa", "and").group_name ==
              "mobile",
          "meta set p_and");
  Require(
      meta_store.SetMeta(p_ios.id, "", "qa", "empty group").group_name.empty(),
      "meta set p_ios with empty group_name");
  Require(meta_store.SetMeta(p_deleted.id, "retired", "old", "deleted")
                  .group_name == "retired",
          "meta set p_deleted");

  Require(snapshots.CreateSnapshot(p_win1, "s1").has_value(), "snap p_win1 #1");
  Require(snapshots.CreateSnapshot(p_win1, "s2").has_value(), "snap p_win1 #2");
  Require(snapshots.CreateSnapshot(p_win1, "s3").has_value(), "snap p_win1 #3");
  Require(snapshots.CreateSnapshot(p_mac, "s4").has_value(), "snap p_mac #1");
  Require(snapshots.CreateSnapshot(p_lin, "s5").has_value(), "snap p_lin #1");
  Require(snapshots.CreateSnapshot(p_deleted, "s-del").has_value(),
          "snap p_deleted");

  auto start_relay = [&](const std::string& pid, std::uint16_t port) {
    prismd::ProxyRelayConfig cfg{};
    cfg.profile_id = pid;
    cfg.upstream_scheme = "http";
    cfg.upstream_host = "127.0.0.1";
    cfg.upstream_port = port;
    Require(relays.StartRelay(cfg).has_value(), "starting relay should succeed");
  };
  start_relay(p_win1.id, 18201);
  start_relay(p_and.id, 18202);
  start_relay(p_deleted.id, 18203);

  Require(store.DeleteProfile(p_deleted.id), "delete p_deleted");

  const prismd::FleetInventoryReport inv =
      prismd::BuildFleetInventory(store, snapshots, relays, meta_store, anchors);

  Require(inv.total_active_profiles == 8,
          "expected 8 active profiles across diverse OSes");
  Require(inv.total_snapshots == 5,
          "expected 3 + 1 + 1 = 5 snapshots for active profiles");
  Require(inv.total_active_relays == 2,
          "expected 2 active relays for active profiles");
  Require(inv.total_anchors == anchors.size(),
          "total_anchors must match catalog size");
  Require(inv.items.size() == 8, "items size must equal 8");
  Require(FindInventoryItem(inv, p_deleted.id) == nullptr,
          "deleted profile must be excluded from inventory");

  for (std::size_t i = 1; i < inv.items.size(); ++i) {
    Require(inv.items[i - 1].profile_id < inv.items[i].profile_id,
            "inventory items must be strictly sorted by profile_id ASC");
  }

  const prismd::FleetInventoryItem* win1_item = FindInventoryItem(inv, p_win1.id);
  Require(win1_item != nullptr && win1_item->anchor_valid &&
              win1_item->group_name == "core-win" &&
              win1_item->snapshot_count == 3 && win1_item->relay_active,
          "p_win1 inventory fields mismatch");

  const prismd::FleetInventoryItem* ios_item = FindInventoryItem(inv, p_ios.id);
  Require(ios_item != nullptr && ios_item->anchor_valid &&
              ios_item->group_name.empty() && ios_item->snapshot_count == 0 &&
              !ios_item->relay_active,
          "p_ios inventory fields mismatch");

  const prismd::FleetInventoryItem* unknown_item =
      FindInventoryItem(inv, p_unknown.id);
  Require(unknown_item != nullptr && !unknown_item->anchor_valid &&
              unknown_item->engine_flavor == "gecko" &&
              unknown_item->group_name.empty(),
          "p_unknown must have anchor_valid == false");

  const prismd::FleetInventoryItem* default_item =
      FindInventoryItem(inv, p_default_anchor.id);
  Require(default_item != nullptr &&
              default_item->anchor_id == "windows-11-rtx3060" &&
              !default_item->anchor_valid,
          "profile with unlisted default anchor must have anchor_valid == false");

  // Lifecycle transition: stop one relay and add one snapshot -> totals update.
  Require(relays.StopRelay(p_and.id), "stopping p_and relay should succeed");
  Require(snapshots.CreateSnapshot(p_ios, "s-ios-1").has_value(),
          "adding snapshot to p_ios should succeed");

  const prismd::FleetInventoryReport inv_after =
      prismd::BuildFleetInventory(store, snapshots, relays, meta_store, anchors);
  Require(inv_after.total_active_relays == 1,
          "stopping relay must decrement total_active_relays");
  Require(inv_after.total_snapshots == 6,
          "adding snapshot must increment total_snapshots");
  const prismd::FleetInventoryItem* and_after =
      FindInventoryItem(inv_after, p_and.id);
  Require(and_after != nullptr && !and_after->relay_active,
          "p_and relay_active must become false after StopRelay");

  // Anchor diversity over the same ProfileStore records:
  // Active profiles: p_win1 (windows), p_win2 (windows), p_mac (macos),
  // p_lin (linux), p_and (android), p_ios (ios), p_unknown (unlisted OS),
  // p_default_anchor (unlisted OS). Deleted p_deleted is ignored.
  const prismd::AnchorDiversityReport div =
      prismd::ComputeAnchorDiversity(store.ListProfiles(), anchors);
  AssertDiversityInvariants(div);
  Require(div.active_profiles == 8, "diversity active_profiles should be 8");
  Require(div.distinct_anchors_used == 8,
          "distinct_anchors_used should count all 8 unique non-empty anchors");
  Require(div.distinct_os_families_used == 5,
          "distinct_os_families_used should count windows/macos/linux/android/ios");
  Require(div.max_profiles_on_same_anchor == 1,
          "no active anchor is shared so max_profiles_on_same_anchor == 1");
  Require(NearlyEqual(div.diversity_ratio, 1.0),
          "diversity_ratio should be 1.0 when all active anchors are unique");
  Require(!div.collisions_detected, "no collisions expected");
  Require(div.overused_anchors.empty(), "overused_anchors should be empty");

  // Anchor with empty os_family and duplicate anchor_id in catalog:
  // anchor_to_os.emplace retains the first non-empty anchor_id mapping.
  const std::vector<prismd::AnchorSummary> dup_anchors = {
      {"anc-dup", "linux", "First GPU", "UTC"},
      {"anc-dup", "windows", "Second GPU Ignored", "UTC"},
      {"anc-empty-os", "", "No OS GPU", "UTC"},
  };
  const std::vector<prismd::ProfileRecord> dup_profiles = {
      {"p1", "P1", "anc-dup", "chromium", "", false},
      {"p2", "P2", "anc-empty-os", "gecko", "", false},
  };
  const prismd::AnchorDiversityReport dup_div =
      prismd::ComputeAnchorDiversity(dup_profiles, dup_anchors);
  AssertDiversityInvariants(dup_div);
  Require(dup_div.distinct_anchors_used == 2,
          "both distinct anchors should be counted");
  Require(dup_div.distinct_os_families_used == 1,
          "empty os_family ignored and duplicate anchor_id mapped once");
}

void TestJsonEscapingExhaustiveControlCharsAndUtf8() {
  // Build a string containing all 32 ASCII control chars (0x00..0x1f), quotes,
  // backslashes, and valid UTF-8 multibyte text.
  std::string all_controls;
  for (unsigned int code = 0; code < 0x20U; ++code) {
    all_controls.push_back(static_cast<char>(code));
  }
  const std::string utf8_sample = "東京-Ümlaut-π";

  prismd::FleetInventoryReport inv_report{};
  inv_report.total_active_profiles = 2;
  inv_report.total_snapshots = 3;
  inv_report.total_active_relays = 1;
  inv_report.total_anchors = 2;

  inv_report.items.push_back(prismd::FleetInventoryItem{
      std::string("id\0\"\\", 5),
      "Name\b\f\n\r\t\"\\" + utf8_sample,
      "anc\x01\x1f\"\\",
      false,
      "eng\"\\/\t",
      all_controls,
      0,
      false,
  });
  inv_report.items.push_back(prismd::FleetInventoryItem{
      "id-2",
      "Clean Name",
      "anc-ok",
      true,
      "chromium",
      utf8_sample,
      3,
      true,
  });

  const std::string inv_json = prismd::FleetInventoryToJson(inv_report);
  Require(HasNoRawControlChars(inv_json),
          "FleetInventoryToJson must never emit raw ASCII control bytes");
  Require(inv_json.find(R"("profile_id":"id\u0000\"\\")") != std::string::npos,
          "FleetInventoryToJson must escape NUL, quote, and backslash");
  Require(inv_json.find(R"("name":"Name\b\f\n\r\t\"\\)" + utf8_sample + "\"") !=
              std::string::npos,
          "FleetInventoryToJson must escape standard controls and preserve UTF-8");
  Require(inv_json.find(R"("anchor_id":"anc\u0001\u001f\"\\")") !=
              std::string::npos,
          "FleetInventoryToJson must escape 0x01 and 0x1f as \\u00xx");
  Require(inv_json.find(R"("anchor_valid":false)") != std::string::npos &&
              inv_json.find(R"("anchor_valid":true)") != std::string::npos &&
              inv_json.find(R"("relay_active":false)") != std::string::npos &&
              inv_json.find(R"("relay_active":true)") != std::string::npos,
          "FleetInventoryToJson must serialize both true and false booleans");

  // Verify every control byte 0x00..0x1f is properly represented in group_name.
  const std::string expected_controls =
      R"(\u0000\u0001\u0002\u0003\u0004\u0005\u0006\u0007)"
      R"(\b\t\n\u000b\f\r\u000e\u000f)"
      R"(\u0010\u0011\u0012\u0013\u0014\u0015\u0016\u0017)"
      R"(\u0018\u0019\u001a\u001b\u001c\u001d\u001e\u001f)";
  Require(inv_json.find("\"group_name\":\"" + expected_controls + "\"") !=
              std::string::npos,
          "FleetInventoryToJson must escape all 32 control bytes 0x00..0x1f");

  // AnchorDiversityToJson escaping & non-finite ratio sanitization.
  prismd::AnchorDiversityReport div_report{};
  div_report.active_profiles = 4;
  div_report.distinct_anchors_used = 2;
  div_report.distinct_os_families_used = 1;
  div_report.max_profiles_on_same_anchor = 2;
  div_report.collisions_detected = true;
  div_report.overused_anchors.push_back(
      prismd::OverusedAnchor{all_controls + "\"\\" + utf8_sample, 2});
  div_report.overused_anchors.push_back(
      prismd::OverusedAnchor{std::string("nul\0end", 7), 2});

  const double non_finite_values[] = {
      std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity(),
      -std::numeric_limits<double>::infinity(),
  };
  for (const double bad_ratio : non_finite_values) {
    div_report.diversity_ratio = bad_ratio;
    const std::string div_json = prismd::AnchorDiversityToJson(div_report);
    Require(HasNoRawControlChars(div_json),
            "AnchorDiversityToJson must never emit raw ASCII control bytes");
    Require(div_json.find(R"("diversity_ratio":0.000000)") != std::string::npos,
            "AnchorDiversityToJson must sanitize NaN and +/-Inf to 0.000000");
    Require(div_json.find("\"anchor_id\":\"" + expected_controls + R"(\"\\)" +
                          utf8_sample + "\"") != std::string::npos,
            "AnchorDiversityToJson must escape all control chars, quotes, "
            "backslashes, and preserve UTF-8");
    Require(div_json.find(R"("anchor_id":"nul\u0000end")") != std::string::npos,
            "AnchorDiversityToJson must escape embedded NUL bytes");
  }
}

void TestBoundedRatiosAndCollisionMatrices() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-0", "windows", "GPU0", "UTC"},
      {"anc-1", "macos", "GPU1", "UTC"},
      {"anc-2", "linux", "GPU2", "UTC"},
      {"anc-3", "android", "GPU3", "UTC"},
      {"anc-4", "ios", "GPU4", "UTC"},
      {"anc-5", "windows", "GPU5", "UTC"},
      {"anc-6", "macos", "GPU6", "UTC"},
      {"anc-7", "linux", "GPU7", "UTC"},
      {"anc-8", "android", "GPU8", "UTC"},
      {"anc-9", "ios", "GPU9", "UTC"},
  };

  // Case A: All active profiles have empty anchor_id -> ratio == 0.0, no
  // collisions.
  {
    std::vector<prismd::ProfileRecord> profiles;
    for (int i = 0; i < 6; ++i) {
      profiles.push_back(
          {"empty-" + std::to_string(i), "E", "", "chromium", "", false});
    }
    const prismd::AnchorDiversityReport report =
        prismd::ComputeAnchorDiversity(profiles, anchors);
    AssertDiversityInvariants(report);
    Require(report.active_profiles == 6, "case A active_profiles == 6");
    Require(report.distinct_anchors_used == 0,
            "case A distinct_anchors_used == 0");
    Require(NearlyEqual(report.diversity_ratio, 0.0),
            "case A diversity_ratio must be 0.0");
    Require(!report.collisions_detected,
            "empty anchor_ids must not count as collisions");
    Require(
        prismd::AnchorDiversityToJson(report).find(
            R"("diversity_ratio":0.000000)") != std::string::npos,
        "case A JSON ratio must format as 0.000000");
  }

  // Case B: Worst-case single-anchor fleet (10 profiles on 1 anchor -> 0.1).
  {
    std::vector<prismd::ProfileRecord> profiles;
    for (int i = 0; i < 10; ++i) {
      profiles.push_back(
          {"single-" + std::to_string(i), "S", "anc-0", "chromium", "", false});
    }
    const prismd::AnchorDiversityReport report =
        prismd::ComputeAnchorDiversity(profiles, anchors);
    AssertDiversityInvariants(report);
    Require(report.active_profiles == 10, "case B active_profiles == 10");
    Require(report.distinct_anchors_used == 1,
            "case B distinct_anchors_used == 1");
    Require(report.distinct_os_families_used == 1,
            "case B distinct_os_families_used == 1");
    Require(report.max_profiles_on_same_anchor == 10,
            "case B max_profiles_on_same_anchor == 10");
    Require(NearlyEqual(report.diversity_ratio, 0.1),
            "case B diversity_ratio must be 0.1");
    Require(report.collisions_detected, "case B must detect collisions");
    Require(report.overused_anchors.size() == 1 &&
                report.overused_anchors[0].anchor_id == "anc-0" &&
                report.overused_anchors[0].profile_count == 10,
            "case B overused anchor must be anc-0 with count 10");
    Require(
        prismd::AnchorDiversityToJson(report).find(
            R"("diversity_ratio":0.100000)") != std::string::npos,
        "case B JSON ratio must format as 0.100000");
  }

  // Case C: Best-case fully diverse fleet (10 profiles on 10 distinct anchors).
  {
    std::vector<prismd::ProfileRecord> profiles;
    for (int i = 0; i < 10; ++i) {
      profiles.push_back({"uniq-" + std::to_string(i), "U",
                          "anc-" + std::to_string(i), "chromium", "", false});
    }
    const prismd::AnchorDiversityReport report =
        prismd::ComputeAnchorDiversity(profiles, anchors);
    AssertDiversityInvariants(report);
    Require(report.active_profiles == 10, "case C active_profiles == 10");
    Require(report.distinct_anchors_used == 10,
            "case C distinct_anchors_used == 10");
    Require(report.distinct_os_families_used == 5,
            "case C distinct_os_families_used == 5");
    Require(NearlyEqual(report.diversity_ratio, 1.0),
            "case C diversity_ratio must be 1.0");
    Require(!report.collisions_detected, "case C must not detect collisions");
  }

  // Case D: Parametric sweep over fleet sizes 1..12 and anchor pool sizes 1..N,
  // including empty-anchor and deleted profiles, checking all bounded-ratio
  // invariants on every configuration.
  for (std::size_t n = 1; n <= 12; ++n) {
    for (std::size_t pool = 1; pool <= n; ++pool) {
      std::vector<prismd::ProfileRecord> profiles;
      profiles.reserve(n + 2);
      for (std::size_t i = 0; i < n; ++i) {
        const std::string aid =
            (i % 5 == 4) ? "" : ("anc-" + std::to_string(i % pool));
        profiles.push_back(
            {"p-" + std::to_string(i), "P", aid, "chromium", "", false});
      }
      // Add deleted profiles reusing anc-0 to ensure they never skew ratios.
      profiles.push_back({"del-a", "DA", "anc-0", "gecko", "", true});
      profiles.push_back({"del-b", "DB", "anc-0", "gecko", "", true});

      const prismd::AnchorDiversityReport report =
          prismd::ComputeAnchorDiversity(profiles, anchors);
      AssertDiversityInvariants(report);
      Require(report.active_profiles == n,
              "parametric sweep active_profiles mismatch");
    }
  }
}

void TestDeterminismUnderPermutationsAndRepeats() {
  // 1. AnchorDiversity determinism across reversed, rotated, and PRNG-shuffled
  // input orders for both profiles and anchors.
  const std::vector<prismd::AnchorSummary> base_anchors = {
      {"anc-win-1", "windows", "RTX 4070", "UTC"},
      {"anc-mac-1", "macos", "M3 Pro", "America/New_York"},
      {"anc-lin-1", "linux", "Mesa Xe", "Europe/Berlin"},
      {"anc-and-1", "android", "Adreno 740", "Asia/Tokyo"},
      {"anc-ios-1", "ios", "A17 Pro", "Europe/London"},
  };

  const std::vector<prismd::ProfileRecord> base_profiles = {
      {"p01", "P1", "anc-win-1", "chromium", "", false},
      {"p02", "P2", "anc-win-1", "chromium", "", false},
      {"p03", "P3", "anc-win-1", "gecko", "", false},
      {"p04", "P4", "anc-mac-1", "chromium", "", false},
      {"p05", "P5", "anc-mac-1", "gecko", "", false},
      {"p06", "P6", "anc-and-1", "chromium", "", false},
      {"p07", "P7", "anc-and-1", "chromium", "", false},
      {"p08", "P8", "anc-lin-1", "gecko", "", false},
      {"p09", "P9", "anc-unlisted", "chromium", "", false},
      {"p10", "P10", "", "gecko", "", false},
      {"p11", "P11", "anc-ios-1", "chromium", "", true},
      {"p12", "P12", "anc-ios-1", "chromium", "", true},
  };

  const prismd::AnchorDiversityReport baseline_div =
      prismd::ComputeAnchorDiversity(base_profiles, base_anchors);
  const std::string baseline_div_json =
      prismd::AnchorDiversityToJson(baseline_div);
  AssertDiversityInvariants(baseline_div);

  // Verify exact expected tie-break ordering: anc-win-1 (3), anc-and-1 (2),
  // anc-mac-1 (2).
  Require(baseline_div.overused_anchors.size() == 3,
          "expected 3 overused anchors in determinism test");
  Require(baseline_div.overused_anchors[0].anchor_id == "anc-win-1" &&
              baseline_div.overused_anchors[0].profile_count == 3,
          "first overused anchor must be anc-win-1 (3)");
  Require(baseline_div.overused_anchors[1].anchor_id == "anc-and-1" &&
              baseline_div.overused_anchors[1].profile_count == 2,
          "second overused anchor must be anc-and-1 (2)");
  Require(baseline_div.overused_anchors[2].anchor_id == "anc-mac-1" &&
              baseline_div.overused_anchors[2].profile_count == 2,
          "third overused anchor must be anc-mac-1 (2)");

  std::vector<prismd::ProfileRecord> perm_profiles = base_profiles;
  std::vector<prismd::AnchorSummary> perm_anchors = base_anchors;
  std::mt19937 rng(0x5EED1234U);

  for (int trial = 0; trial < 20; ++trial) {
    if (trial == 0) {
      std::reverse(perm_profiles.begin(), perm_profiles.end());
      std::reverse(perm_anchors.begin(), perm_anchors.end());
    } else if (trial == 1) {
      std::rotate(perm_profiles.begin(), perm_profiles.begin() + 5,
                  perm_profiles.end());
      std::rotate(perm_anchors.begin(), perm_anchors.begin() + 2,
                  perm_anchors.end());
    } else {
      std::shuffle(perm_profiles.begin(), perm_profiles.end(), rng);
      std::shuffle(perm_anchors.begin(), perm_anchors.end(), rng);
    }

    const prismd::AnchorDiversityReport candidate =
        prismd::ComputeAnchorDiversity(perm_profiles, perm_anchors);
    const std::string candidate_json = prismd::AnchorDiversityToJson(candidate);
    Require(EqualDiversityReports(baseline_div, candidate),
            "ComputeAnchorDiversity must be invariant under input permutations");
    Require(candidate_json == baseline_div_json,
            "AnchorDiversityToJson must be byte-identical across permutations");
  }

  // 2. FleetInventory determinism across repeated builds and permuted anchor
  // catalogs.
  ScopedTempDir temp_dir("determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  RelayGuard relay_guard{relays};
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const prismd::ProfileRecord a =
      store.CreateProfile("Zeta", "anc-win-1", "chromium");
  const prismd::ProfileRecord b =
      store.CreateProfile("Alpha", "anc-mac-1", "gecko");
  const prismd::ProfileRecord c =
      store.CreateProfile("Mu", "anc-lin-1", "chromium");

  Require(meta_store.SetMeta(a.id, "grp-z", "t1", "n1").group_name == "grp-z",
          "meta a");
  Require(meta_store.SetMeta(b.id, "grp-a", "t2", "n2").group_name == "grp-a",
          "meta b");
  Require(snapshots.CreateSnapshot(a, "sa1").has_value(), "snap a1");
  Require(snapshots.CreateSnapshot(c, "sc1").has_value(), "snap c1");
  Require(snapshots.CreateSnapshot(c, "sc2").has_value(), "snap c2");

  prismd::ProxyRelayConfig rcfg{};
  rcfg.profile_id = b.id;
  rcfg.upstream_scheme = "http";
  rcfg.upstream_host = "127.0.0.1";
  rcfg.upstream_port = 18301;
  Require(relays.StartRelay(rcfg).has_value(), "start relay b");

  const prismd::FleetInventoryReport baseline_inv =
      prismd::BuildFleetInventory(store, snapshots, relays, meta_store,
                                  base_anchors);
  const std::string baseline_inv_json =
      prismd::FleetInventoryToJson(baseline_inv);

  std::vector<prismd::AnchorSummary> shuffled_anchors = base_anchors;
  for (int trial = 0; trial < 10; ++trial) {
    std::shuffle(shuffled_anchors.begin(), shuffled_anchors.end(), rng);
    const prismd::FleetInventoryReport candidate_inv =
        prismd::BuildFleetInventory(store, snapshots, relays, meta_store,
                                    shuffled_anchors);
    const std::string candidate_inv_json =
        prismd::FleetInventoryToJson(candidate_inv);
    Require(EqualInventoryReports(baseline_inv, candidate_inv),
            "BuildFleetInventory must be deterministic across anchor catalog "
            "permutations");
    Require(candidate_inv_json == baseline_inv_json,
            "FleetInventoryToJson must be byte-identical across runs");
  }
}

}  // namespace

int main() {
  TestEmptyStoresAndOrphanResources();
  TestPopulatedDiverseAnchorsOsesAndLifecycleTransitions();
  TestJsonEscapingExhaustiveControlCharsAndUtf8();
  TestBoundedRatiosAndCollisionMatrices();
  TestDeterminismUnderPermutationsAndRepeats();

  std::cout
      << R"({"suite":"prismd_inventory_and_diversity_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
