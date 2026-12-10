// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Fleet Inventory Report and Anchor Diversity
// Analyzer

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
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
           ("prismd_inv_div_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

const prismd::FleetInventoryItem* FindInventoryItem(
    const prismd::FleetInventoryReport& report, const std::string& profile_id) {
  for (const prismd::FleetInventoryItem& item : report.items) {
    if (item.profile_id == profile_id) {
      return &item;
    }
  }
  return nullptr;
}

void TestFleetInventoryEmptyStore() {
  ScopedTempDir temp_dir("inv_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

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
          "empty store with no anchors should report total_anchors == 0");
  Require(empty_report.items.empty(), "empty store items should be empty");
  Require(
      prismd::FleetInventoryToJson(empty_report) ==
          R"({"total_active_profiles":0,"total_snapshots":0,"total_active_relays":0,"total_anchors":0,"items":[]})",
      "empty FleetInventoryToJson should match canonical JSON");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/New_York"},
  };
  const prismd::FleetInventoryReport with_anchors = prismd::BuildFleetInventory(
      store, snapshots, relays, meta_store, anchors);

  Require(with_anchors.total_active_profiles == 0,
          "empty store with anchors should still have 0 active profiles");
  Require(with_anchors.total_anchors == 2,
          "total_anchors should reflect anchor catalog size");
  Require(with_anchors.items.empty(),
          "empty store with anchors should still have empty items");
  Require(
      prismd::FleetInventoryToJson(with_anchors) ==
          R"({"total_active_profiles":0,"total_snapshots":0,"total_active_relays":0,"total_anchors":2,"items":[]})",
      "empty store with anchors JSON should match canonical JSON");
}

void TestFleetInventoryPopulatedDeletedSortingAndJson() {
  ScopedTempDir temp_dir("inv_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  prismd::ProfileMetaStore meta_store(temp_dir.path / "meta");

  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/New_York"},
  };

  // Create active profiles, a deleted profile, metadata, snapshots, and relays.
  const prismd::ProfileRecord p1 =
      store.CreateProfile("Alpha", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Beta", "anc-unknown-99", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("Gamma", "anc-mac-01", "chromium");
  const prismd::ProfileRecord deleted_prof =
      store.CreateProfile("DeletedProfile", "anc-win-01", "gecko");

  (void)meta_store.SetMeta(p1.id, "trading", "vip,prod", "primary profile");
  (void)meta_store.SetMeta(p3.id, "research", "eu", "secondary profile");
  (void)meta_store.SetMeta(deleted_prof.id, "retired", "old", "to be deleted");

  Require(snapshots.CreateSnapshot(p1, "snap-1").has_value(),
          "first snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-2").has_value(),
          "second snapshot for p1 should succeed");
  Require(snapshots.CreateSnapshot(p3, "snap-3").has_value(),
          "snapshot for p3 should succeed");
  Require(snapshots.CreateSnapshot(deleted_prof, "snap-del").has_value(),
          "snapshot for deleted profile should succeed");

  prismd::ProxyRelayConfig relay_p1{};
  relay_p1.profile_id = p1.id;
  relay_p1.upstream_scheme = "http";
  relay_p1.upstream_host = "127.0.0.1";
  relay_p1.upstream_port = 18081;
  Require(relays.StartRelay(relay_p1).has_value(),
          "starting relay for p1 should succeed");

  prismd::ProxyRelayConfig relay_deleted{};
  relay_deleted.profile_id = deleted_prof.id;
  relay_deleted.upstream_scheme = "socks5";
  relay_deleted.upstream_host = "127.0.0.1";
  relay_deleted.upstream_port = 11081;
  Require(relays.StartRelay(relay_deleted).has_value(),
          "starting relay for deleted profile should succeed");

  Require(store.DeleteProfile(deleted_prof.id),
          "deleting deleted_prof should succeed");

  const prismd::FleetInventoryReport report =
      prismd::BuildFleetInventory(store, snapshots, relays, meta_store, anchors);
  const prismd::FleetInventoryReport repeat_report =
      prismd::BuildFleetInventory(store, snapshots, relays, meta_store, anchors);

  relays.StopAll();

  Require(report.total_active_profiles == 3,
          "deleted profile must be excluded from total_active_profiles");
  Require(report.total_snapshots == 3,
          "total_snapshots should sum only active profiles (2 + 0 + 1 = 3)");
  Require(report.total_active_relays == 1,
          "total_active_relays should count only active profiles with relays");
  Require(report.total_anchors == 2, "total_anchors should equal 2");
  Require(report.items.size() == 3, "items vector should have 3 active items");
  Require(FindInventoryItem(report, deleted_prof.id) == nullptr,
          "deleted profile must not appear in items");

  // Deterministic ascending sort by profile_id.
  for (std::size_t i = 1; i < report.items.size(); ++i) {
    Require(report.items[i - 1].profile_id < report.items[i].profile_id,
            "items must be sorted deterministically by profile_id ascending");
  }

  const prismd::FleetInventoryItem* item1 = FindInventoryItem(report, p1.id);
  Require(item1 != nullptr, "p1 should be present in inventory");
  Require(item1->name == "Alpha", "p1 name should match");
  Require(item1->anchor_id == "anc-win-01", "p1 anchor_id should match");
  Require(item1->anchor_valid, "p1 known anchor should be valid");
  Require(item1->engine_flavor == "chromium", "p1 engine_flavor should match");
  Require(item1->group_name == "trading", "p1 group_name should match metadata");
  Require(item1->snapshot_count == 2, "p1 should report 2 snapshots");
  Require(item1->relay_active, "p1 should report relay_active == true");

  const prismd::FleetInventoryItem* item2 = FindInventoryItem(report, p2.id);
  Require(item2 != nullptr, "p2 should be present in inventory");
  Require(item2->name == "Beta", "p2 name should match");
  Require(item2->anchor_id == "anc-unknown-99", "p2 anchor_id should match");
  Require(!item2->anchor_valid, "p2 unknown anchor should be invalid");
  Require(item2->engine_flavor == "gecko", "p2 engine_flavor should match");
  Require(item2->group_name.empty(),
          "p2 without metadata should have empty group_name");
  Require(item2->snapshot_count == 0, "p2 should report 0 snapshots");
  Require(!item2->relay_active, "p2 should report relay_active == false");

  const prismd::FleetInventoryItem* item3 = FindInventoryItem(report, p3.id);
  Require(item3 != nullptr, "p3 should be present in inventory");
  Require(item3->name == "Gamma", "p3 name should match");
  Require(item3->anchor_id == "anc-mac-01", "p3 anchor_id should match");
  Require(item3->anchor_valid, "p3 known anchor should be valid");
  Require(item3->engine_flavor == "chromium", "p3 engine_flavor should match");
  Require(item3->group_name == "research",
          "p3 group_name should match metadata");
  Require(item3->snapshot_count == 1, "p3 should report 1 snapshot");
  Require(!item3->relay_active, "p3 should report relay_active == false");

  const std::string json = prismd::FleetInventoryToJson(report);
  const std::string repeat_json = prismd::FleetInventoryToJson(repeat_report);
  Require(json == repeat_json,
          "repeated FleetInventoryToJson calls must be deterministic");

  // Verify JSON contains exact summary fields and serialized item order.
  Require(
      json.find(R"({"total_active_profiles":3,"total_snapshots":3,"total_active_relays":1,"total_anchors":2,"items":[)") ==
          0,
      "FleetInventoryToJson header fields should match canonical format");
  const std::size_t pos_first =
      json.find("\"profile_id\":\"" + report.items[0].profile_id + "\"");
  const std::size_t pos_second =
      json.find("\"profile_id\":\"" + report.items[1].profile_id + "\"");
  const std::size_t pos_third =
      json.find("\"profile_id\":\"" + report.items[2].profile_id + "\"");
  Require(pos_first != std::string::npos && pos_second != std::string::npos &&
              pos_third != std::string::npos,
          "all active profile_ids must appear in FleetInventoryToJson");
  Require(pos_first < pos_second && pos_second < pos_third,
          "FleetInventoryToJson must preserve sorted item order");
}

void TestFleetInventoryToJsonEscaping() {
  prismd::FleetInventoryReport custom{};
  custom.total_active_profiles = 1;
  custom.total_snapshots = 4;
  custom.total_active_relays = 1;
  custom.total_anchors = 3;

  std::string group = "grp\b\f\n\r\t";
  group.push_back('\x07');

  custom.items.push_back(prismd::FleetInventoryItem{
      "prof\"\\1",
      "Name \"Alpha\"\nLine2",
      "anc\\01",
      true,
      "chromium",
      group,
      4,
      true,
  });

  Require(
      prismd::FleetInventoryToJson(custom) ==
          R"({"total_active_profiles":1,"total_snapshots":4,"total_active_relays":1,"total_anchors":3,"items":[{"profile_id":"prof\"\\1","name":"Name \"Alpha\"\nLine2","anchor_id":"anc\\01","anchor_valid":true,"engine_flavor":"chromium","group_name":"grp\b\f\n\r\t\u0007","snapshot_count":4,"relay_active":true}]})",
      "FleetInventoryToJson must escape quotes, backslashes, and control "
      "chars");
}

void TestAnchorDiversityEmptyAndDeletedOnlyFleet() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/New_York"},
  };

  const std::vector<prismd::ProfileRecord> empty_profiles;
  const prismd::AnchorDiversityReport empty_report =
      prismd::ComputeAnchorDiversity(empty_profiles, anchors);

  Require(empty_report.active_profiles == 0,
          "empty fleet active_profiles should be 0");
  Require(empty_report.distinct_anchors_used == 0,
          "empty fleet distinct_anchors_used should be 0");
  Require(empty_report.distinct_os_families_used == 0,
          "empty fleet distinct_os_families_used should be 0");
  Require(empty_report.max_profiles_on_same_anchor == 0,
          "empty fleet max_profiles_on_same_anchor should be 0");
  Require(NearlyEqual(empty_report.diversity_ratio, 1.0),
          "empty fleet diversity_ratio should be 1.0");
  Require(!empty_report.collisions_detected,
          "empty fleet collisions_detected should be false");
  Require(empty_report.overused_anchors.empty(),
          "empty fleet overused_anchors should be empty");
  Require(
      prismd::AnchorDiversityToJson(empty_report) ==
          R"({"active_profiles":0,"distinct_anchors_used":0,"distinct_os_families_used":0,"max_profiles_on_same_anchor":0,"diversity_ratio":1.000000,"collisions_detected":false,"overused_anchors":[]})",
      "empty fleet AnchorDiversityToJson should match canonical JSON");

  // Deleted-only fleet must also behave identically to an empty fleet.
  prismd::ProfileRecord d1{};
  d1.id = "prof-del-1";
  d1.anchor_id = "anc-win-01";
  d1.deleted = true;
  prismd::ProfileRecord d2{};
  d2.id = "prof-del-2";
  d2.anchor_id = "anc-win-01";
  d2.deleted = true;

  const prismd::AnchorDiversityReport deleted_only =
      prismd::ComputeAnchorDiversity({d1, d2}, anchors);
  Require(deleted_only.active_profiles == 0,
          "deleted-only fleet active_profiles should be 0");
  Require(NearlyEqual(deleted_only.diversity_ratio, 1.0),
          "deleted-only fleet diversity_ratio should be 1.0");
  Require(!deleted_only.collisions_detected,
          "deleted-only fleet collisions_detected should be false");
  Require(deleted_only.overused_anchors.empty(),
          "deleted-only fleet overused_anchors should be empty");
}

void TestAnchorDiversityUniqueAnchors() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/New_York"},
      {"anc-lin-01", "linux", "Mesa Intel Iris Xe", "Europe/Berlin"},
  };

  prismd::ProfileRecord p1{};
  p1.id = "prof-1";
  p1.anchor_id = "anc-win-01";
  p1.deleted = false;

  prismd::ProfileRecord p2{};
  p2.id = "prof-2";
  p2.anchor_id = "anc-mac-01";
  p2.deleted = false;

  prismd::ProfileRecord p3{};
  p3.id = "prof-3";
  p3.anchor_id = "anc-lin-01";
  p3.deleted = false;

  // Deleted profile reusing anc-win-01 must NOT trigger a collision.
  prismd::ProfileRecord deleted_dup{};
  deleted_dup.id = "prof-4-del";
  deleted_dup.anchor_id = "anc-win-01";
  deleted_dup.deleted = true;

  const prismd::AnchorDiversityReport report =
      prismd::ComputeAnchorDiversity({p1, p2, p3, deleted_dup}, anchors);

  Require(report.active_profiles == 3,
          "unique fleet active_profiles should be 3");
  Require(report.distinct_anchors_used == 3,
          "unique fleet distinct_anchors_used should be 3");
  Require(report.distinct_os_families_used == 3,
          "unique fleet distinct_os_families_used should be 3");
  Require(report.max_profiles_on_same_anchor == 1,
          "unique fleet max_profiles_on_same_anchor should be 1");
  Require(NearlyEqual(report.diversity_ratio, 1.0),
          "unique fleet diversity_ratio should be 1.0");
  Require(!report.collisions_detected,
          "unique fleet collisions_detected should be false");
  Require(report.overused_anchors.empty(),
          "unique fleet overused_anchors should be empty");
  Require(
      prismd::AnchorDiversityToJson(report) ==
          R"({"active_profiles":3,"distinct_anchors_used":3,"distinct_os_families_used":3,"max_profiles_on_same_anchor":1,"diversity_ratio":1.000000,"collisions_detected":false,"overused_anchors":[]})",
      "unique anchors AnchorDiversityToJson should match canonical JSON");
}

void TestAnchorDiversitySharedCollisionAndSorting() {
  const std::vector<prismd::AnchorSummary> anchors = {
      {"anc-win-01", "windows", "ANGLE (NVIDIA RTX 4070)", "UTC"},
      {"anc-mac-01", "macos", "Apple M3 Pro", "America/New_York"},
      {"anc-lin-01", "linux", "Mesa Intel Iris Xe", "Europe/Berlin"},
  };

  // Single shared anchor collision: 2 profiles on anc-win-01, 1 on anc-mac-01.
  prismd::ProfileRecord p1{"prof-1", "A", "anc-win-01", "chromium", "", false};
  prismd::ProfileRecord p2{"prof-2", "B", "anc-win-01", "chromium", "", false};
  prismd::ProfileRecord p3{"prof-3", "C", "anc-mac-01", "gecko", "", false};

  const prismd::AnchorDiversityReport report =
      prismd::ComputeAnchorDiversity({p1, p2, p3}, anchors);

  Require(report.active_profiles == 3,
          "collision fleet active_profiles should be 3");
  Require(report.distinct_anchors_used == 2,
          "collision fleet distinct_anchors_used should be 2");
  Require(report.distinct_os_families_used == 2,
          "collision fleet distinct_os_families_used should be 2");
  Require(report.max_profiles_on_same_anchor == 2,
          "collision fleet max_profiles_on_same_anchor should be 2");
  Require(NearlyEqual(report.diversity_ratio, 2.0 / 3.0),
          "collision fleet diversity_ratio should be 2/3");
  Require(report.collisions_detected,
          "shared anchor must set collisions_detected == true");
  Require(report.overused_anchors.size() == 1,
          "overused_anchors should contain exactly 1 anchor");
  Require(report.overused_anchors[0].anchor_id == "anc-win-01",
          "overused anchor_id should be anc-win-01");
  Require(report.overused_anchors[0].profile_count == 2,
          "overused anchor profile_count should be 2");
  Require(
      prismd::AnchorDiversityToJson(report) ==
          R"({"active_profiles":3,"distinct_anchors_used":2,"distinct_os_families_used":2,"max_profiles_on_same_anchor":2,"diversity_ratio":0.666667,"collisions_detected":true,"overused_anchors":[{"anchor_id":"anc-win-01","profile_count":2}]})",
      "collision AnchorDiversityToJson should match canonical JSON");

  // Multi-anchor collision ordering: profile_count DESC, then anchor_id ASC.
  const std::vector<prismd::ProfileRecord> multi = {
      {"m1", "M1", "anc-b", "chromium", "", false},
      {"m2", "M2", "anc-b", "chromium", "", false},
      {"m3", "M3", "anc-z", "chromium", "", false},
      {"m4", "M4", "anc-z", "chromium", "", false},
      {"m5", "M5", "anc-z", "chromium", "", false},
      {"m6", "M6", "anc-a", "gecko", "", false},
      {"m7", "M7", "anc-a", "gecko", "", false},
      {"m8", "M8", "", "gecko", "", false},
  };

  const prismd::AnchorDiversityReport multi_report =
      prismd::ComputeAnchorDiversity(multi, anchors);

  Require(multi_report.active_profiles == 8,
          "multi-collision active_profiles should include empty-anchor profile");
  Require(multi_report.distinct_anchors_used == 3,
          "multi-collision distinct_anchors_used should ignore empty anchor_id");
  Require(multi_report.distinct_os_families_used == 0,
          "unlisted anchor IDs should contribute 0 known OS families");
  Require(multi_report.max_profiles_on_same_anchor == 3,
          "max_profiles_on_same_anchor should be 3");
  Require(NearlyEqual(multi_report.diversity_ratio, 3.0 / 8.0),
          "multi-collision diversity_ratio should be 3/8");
  Require(multi_report.collisions_detected,
          "multi-collision should set collisions_detected == true");
  Require(multi_report.overused_anchors.size() == 3,
          "expected 3 overused anchors");
  Require(multi_report.overused_anchors[0].anchor_id == "anc-z" &&
              multi_report.overused_anchors[0].profile_count == 3,
          "highest count anchor (anc-z, 3) should sort first");
  Require(multi_report.overused_anchors[1].anchor_id == "anc-a" &&
              multi_report.overused_anchors[1].profile_count == 2,
          "tie on count=2 should sort anc-a before anc-b");
  Require(multi_report.overused_anchors[2].anchor_id == "anc-b" &&
              multi_report.overused_anchors[2].profile_count == 2,
          "anc-b (count=2) should sort third");
}

void TestAnchorDiversityToJsonEscapingAndNonFiniteRatio() {
  prismd::AnchorDiversityReport custom{};
  custom.active_profiles = 2;
  custom.distinct_anchors_used = 1;
  custom.distinct_os_families_used = 1;
  custom.max_profiles_on_same_anchor = 2;
  custom.diversity_ratio = std::numeric_limits<double>::quiet_NaN();
  custom.collisions_detected = true;

  std::string escaped_anchor = "anc\"\\\b\f\n\r\t";
  escaped_anchor.push_back('\x07');
  custom.overused_anchors.push_back(prismd::OverusedAnchor{escaped_anchor, 2});

  Require(
      prismd::AnchorDiversityToJson(custom) ==
          R"({"active_profiles":2,"distinct_anchors_used":1,"distinct_os_families_used":1,"max_profiles_on_same_anchor":2,"diversity_ratio":0.000000,"collisions_detected":true,"overused_anchors":[{"anchor_id":"anc\"\\\b\f\n\r\t\u0007","profile_count":2}]})",
      "AnchorDiversityToJson must escape special chars and sanitize non-finite "
      "diversity_ratio");
}

}  // namespace

int main() {
  TestFleetInventoryEmptyStore();
  TestFleetInventoryPopulatedDeletedSortingAndJson();
  TestFleetInventoryToJsonEscaping();

  TestAnchorDiversityEmptyAndDeletedOnlyFleet();
  TestAnchorDiversityUniqueAnchors();
  TestAnchorDiversitySharedCollisionAndSorting();
  TestAnchorDiversityToJsonEscapingAndNonFiniteRatio();

  std::cout << R"({"suite":"prismd_inventory_and_diversity","status":"PASS"})"
            << "\n";
  return 0;
}
