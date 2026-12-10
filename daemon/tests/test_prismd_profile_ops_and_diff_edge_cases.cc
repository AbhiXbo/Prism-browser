// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Boundary and edge-case unit tests for profile_ops.h and profile_diff.h.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "profile_diff.h"
#include "profile_ops.h"
#include "profile_store.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

struct TempDirGuard {
  std::filesystem::path path;

  explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {}
  ~TempDirGuard() {
    std::error_code ec;
    if (!path.empty()) {
      std::filesystem::remove_all(path, ec);
    }
  }
};

std::filesystem::path MakeTempDir(const std::string& suffix) {
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      ("prismd_profile_ops_diff_" + suffix + "_" + std::to_string(now));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

bool ContainsField(const std::vector<std::string>& fields,
                   const std::string& target) {
  return std::find(fields.begin(), fields.end(), target) != fields.end();
}

void TestIdenticalProfilesZeroDiff() {
  // Default-constructed empty records produce zero diff.
  const prismd::ProfileRecord empty_a;
  const prismd::ProfileRecord empty_b;
  const prismd::ProfileDiff empty_diff =
      prismd::CompareProfiles(empty_a, empty_b);
  REQUIRE(empty_diff.profile_a_id.empty());
  REQUIRE(empty_diff.profile_b_id.empty());
  REQUIRE(empty_diff.identical);
  REQUIRE(empty_diff.changed_fields.empty());

  // Populated identical records and self-comparison produce zero diff.
  prismd::ProfileRecord a;
  a.id = "prof-aaa111222333";
  a.name = "Research Workstation";
  a.anchor_id = "windows-11-rtx3060";
  a.engine_flavor = "chromium";
  a.created_at = "2026-12-08T00:00:00Z";
  a.deleted = false;

  const prismd::ProfileDiff self_diff = prismd::CompareProfiles(a, a);
  REQUIRE(self_diff.profile_a_id == a.id);
  REQUIRE(self_diff.profile_b_id == a.id);
  REQUIRE(self_diff.identical);
  REQUIRE(self_diff.changed_fields.empty());

  // Differences only in non-diffed metadata (id, created_at, deleted) still
  // yield zero diff while preserving both profile IDs.
  prismd::ProfileRecord b = a;
  b.id = "prof-bbb444555666";
  b.created_at = "2026-12-09T12:34:56Z";
  b.deleted = true;

  const prismd::ProfileDiff meta_only_diff = prismd::CompareProfiles(a, b);
  REQUIRE(meta_only_diff.profile_a_id == a.id);
  REQUIRE(meta_only_diff.profile_b_id == b.id);
  REQUIRE(meta_only_diff.identical);
  REQUIRE(meta_only_diff.changed_fields.empty());
}

void TestSingleAndMultiFieldDriftDetection() {
  prismd::ProfileRecord base;
  base.id = "prof-base00000001";
  base.name = "Alpha Profile";
  base.anchor_id = "macos-15-m3";
  base.engine_flavor = "chromium";
  base.created_at = "2026-12-08T01:00:00Z";

  // 1. Single-field drift: name only (case and whitespace sensitivity).
  {
    prismd::ProfileRecord case_diff = base;
    case_diff.id = "prof-case00000002";
    case_diff.name = "alpha profile";
    const prismd::ProfileDiff d = prismd::CompareProfiles(base, case_diff);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields == std::vector<std::string>{"name"});
  }
  {
    prismd::ProfileRecord ws_diff = base;
    ws_diff.id = "prof-ws0000000003";
    ws_diff.name = "Alpha Profile ";
    const prismd::ProfileDiff d = prismd::CompareProfiles(base, ws_diff);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields == std::vector<std::string>{"name"});
  }

  // 2. Single-field drift: anchor_id only.
  {
    prismd::ProfileRecord anchor_diff = base;
    anchor_diff.id = "prof-anc000000004";
    anchor_diff.anchor_id = "linux-x86_64-amd";
    const prismd::ProfileDiff d = prismd::CompareProfiles(base, anchor_diff);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields == std::vector<std::string>{"anchor_id"});
  }

  // 3. Single-field drift: engine_flavor only.
  {
    prismd::ProfileRecord engine_diff = base;
    engine_diff.id = "prof-eng000000005";
    engine_diff.engine_flavor = "gecko";
    const prismd::ProfileDiff d = prismd::CompareProfiles(base, engine_diff);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields == std::vector<std::string>{"engine_flavor"});
  }

  // 4. Pairwise two-field drift combinations.
  {
    prismd::ProfileRecord p = base;
    p.id = "prof-pair00000006";
    p.name = "Beta Profile";
    p.anchor_id = "windows-11-rtx3060";
    const prismd::ProfileDiff d = prismd::CompareProfiles(base, p);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields.size() == 2);
    REQUIRE(d.changed_fields[0] == "name");
    REQUIRE(d.changed_fields[1] == "anchor_id");
  }
  {
    prismd::ProfileRecord p = base;
    p.id = "prof-pair00000007";
    p.name = "Gamma Profile";
    p.engine_flavor = "gecko";
    const prismd::ProfileDiff d = prismd::CompareProfiles(base, p);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields.size() == 2);
    REQUIRE(d.changed_fields[0] == "name");
    REQUIRE(d.changed_fields[1] == "engine_flavor");
  }
  {
    prismd::ProfileRecord p = base;
    p.id = "prof-pair00000008";
    p.anchor_id = "windows-11-rtx3060";
    p.engine_flavor = "gecko";
    const prismd::ProfileDiff d = prismd::CompareProfiles(base, p);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields.size() == 2);
    REQUIRE(d.changed_fields[0] == "anchor_id");
    REQUIRE(d.changed_fields[1] == "engine_flavor");
  }

  // 5. All three fields drifted + symmetry check.
  {
    prismd::ProfileRecord drifted;
    drifted.id = "prof-all000000009";
    drifted.name = "Delta Profile";
    drifted.anchor_id = "windows-11-rtx4090";
    drifted.engine_flavor = "gecko";

    const prismd::ProfileDiff fwd = prismd::CompareProfiles(base, drifted);
    const prismd::ProfileDiff rev = prismd::CompareProfiles(drifted, base);
    const std::vector<std::string> expected = {"name", "anchor_id",
                                               "engine_flavor"};
    REQUIRE(!fwd.identical);
    REQUIRE(!rev.identical);
    REQUIRE(fwd.profile_a_id == base.id);
    REQUIRE(fwd.profile_b_id == drifted.id);
    REQUIRE(rev.profile_a_id == drifted.id);
    REQUIRE(rev.profile_b_id == base.id);
    REQUIRE(fwd.changed_fields == expected);
    REQUIRE(rev.changed_fields == expected);
  }

  // 6. Empty record vs populated record detects all three fields.
  {
    const prismd::ProfileRecord empty;
    const prismd::ProfileDiff d = prismd::CompareProfiles(empty, base);
    REQUIRE(!d.identical);
    REQUIRE(d.changed_fields.size() == 3);
    REQUIRE(ContainsField(d.changed_fields, "name"));
    REQUIRE(ContainsField(d.changed_fields, "anchor_id"));
    REQUIRE(ContainsField(d.changed_fields, "engine_flavor"));
  }
}

void TestCloneEdgeCases() {
  TempDirGuard tmp(MakeTempDir("clone"));
  prismd::ProfileStore store(tmp.path);

  // Cloning missing, empty, or unsafe/path-traversal source IDs returns nullopt.
  const std::vector<std::string> bad_ids = {
      "",
      ".",
      "..",
      "../profiles.wal.tsv",
      "prof/slash",
      "prof\\backslash",
      "prof\x01ctrl",
      "prof-nonexistent",
  };
  for (const std::string& bad_id : bad_ids) {
    REQUIRE(!prismd::CloneProfileRecord(store, bad_id).has_value());
    REQUIRE(!prismd::CloneProfileRecord(store, bad_id, "Custom").has_value());
  }
  REQUIRE(store.ListProfiles().empty());

  // Default clone appends " (Clone)", preserves anchor_id and engine_flavor,
  // and allocates a distinct safe profile ID.
  const prismd::ProfileRecord src_gecko =
      store.CreateProfile("Ops Gecko", "linux-ubuntu-2404", "gecko");
  REQUIRE(prismd::IsSafeProfileId(src_gecko.id));

  const std::optional<prismd::ProfileRecord> default_clone =
      prismd::CloneProfileRecord(store, src_gecko.id);
  REQUIRE(default_clone.has_value());
  REQUIRE(default_clone->id != src_gecko.id);
  REQUIRE(prismd::IsSafeProfileId(default_clone->id));
  REQUIRE(default_clone->name == "Ops Gecko (Clone)");
  REQUIRE(default_clone->anchor_id == src_gecko.anchor_id);
  REQUIRE(default_clone->engine_flavor == "gecko");
  REQUIRE(!default_clone->deleted);

  const prismd::ProfileDiff default_diff =
      prismd::CompareProfiles(src_gecko, *default_clone);
  REQUIRE(!default_diff.identical);
  REQUIRE(default_diff.changed_fields == std::vector<std::string>{"name"});

  // Chained clone of a clone produces nested "(Clone)" suffix and unique ID.
  const std::optional<prismd::ProfileRecord> chained_clone =
      prismd::CloneProfileRecord(store, default_clone->id, "");
  REQUIRE(chained_clone.has_value());
  REQUIRE(chained_clone->id != src_gecko.id);
  REQUIRE(chained_clone->id != default_clone->id);
  REQUIRE(chained_clone->name == "Ops Gecko (Clone) (Clone)");
  REQUIRE(chained_clone->anchor_id == src_gecko.anchor_id);
  REQUIRE(chained_clone->engine_flavor == src_gecko.engine_flavor);

  // Cloning with the exact same name produces zero diff despite distinct IDs.
  const std::optional<prismd::ProfileRecord> same_name_clone =
      prismd::CloneProfileRecord(store, src_gecko.id, src_gecko.name);
  REQUIRE(same_name_clone.has_value());
  REQUIRE(same_name_clone->id != src_gecko.id);
  const prismd::ProfileDiff zero_diff =
      prismd::CompareProfiles(src_gecko, *same_name_clone);
  REQUIRE(zero_diff.identical);
  REQUIRE(zero_diff.changed_fields.empty());

  REQUIRE(store.ListProfiles().size() == 4);
}

void TestDeleteAndRenameEdgeCases() {
  TempDirGuard tmp(MakeTempDir("delete_rename"));
  prismd::ProfileStore store(tmp.path);

  const prismd::ProfileRecord original =
      store.CreateProfile("Legacy Name", "windows-11-rtx3060", "chromium");

  // Deleting invalid or nonexistent IDs fails cleanly.
  REQUIRE(!store.DeleteProfile(""));
  REQUIRE(!store.DeleteProfile("../escape"));
  REQUIRE(!store.DeleteProfile("prof-missing123"));

  // Rename workflow via CloneProfileRecord + DeleteProfile.
  const std::optional<prismd::ProfileRecord> renamed =
      prismd::CloneProfileRecord(store, original.id, "Renamed Primary");
  REQUIRE(renamed.has_value());
  REQUIRE(renamed->id != original.id);
  REQUIRE(renamed->name == "Renamed Primary");
  REQUIRE(renamed->anchor_id == original.anchor_id);
  REQUIRE(renamed->engine_flavor == original.engine_flavor);

  const prismd::ProfileDiff rename_diff =
      prismd::CompareProfiles(original, *renamed);
  REQUIRE(!rename_diff.identical);
  REQUIRE(rename_diff.changed_fields == std::vector<std::string>{"name"});

  // Delete original; double delete must return false; deleted source cannot be
  // fetched or cloned.
  REQUIRE(store.DeleteProfile(original.id));
  REQUIRE(!store.DeleteProfile(original.id));
  REQUIRE(!store.GetProfile(original.id).has_value());
  REQUIRE(!prismd::CloneProfileRecord(store, original.id).has_value());
  REQUIRE(
      !prismd::CloneProfileRecord(store, original.id, "After Delete").has_value());

  // Renamed clone remains live and intact after source deletion.
  const std::optional<prismd::ProfileRecord> fetched =
      store.GetProfile(renamed->id);
  REQUIRE(fetched.has_value());
  REQUIRE(prismd::CompareProfiles(*renamed, *fetched).identical);

  // Clone with delimiter characters (tab/newline) in new_name survives WAL
  // persistence and reload without corrupting TSV fields.
  const std::optional<prismd::ProfileRecord> sanitized_clone =
      prismd::CloneProfileRecord(store, renamed->id, "Renamed\tWith\nBreaks");
  REQUIRE(sanitized_clone.has_value());

  // Deleting a clone does not affect its source.
  const std::optional<prismd::ProfileRecord> ephemeral_clone =
      prismd::CloneProfileRecord(store, renamed->id, "Ephemeral");
  REQUIRE(ephemeral_clone.has_value());
  REQUIRE(store.DeleteProfile(ephemeral_clone->id));
  REQUIRE(!store.GetProfile(ephemeral_clone->id).has_value());
  REQUIRE(store.GetProfile(renamed->id).has_value());

  // Reload from disk in a fresh ProfileStore instance and verify persistence.
  prismd::ProfileStore reloaded(tmp.path);
  REQUIRE(!reloaded.GetProfile(original.id).has_value());
  REQUIRE(!reloaded.GetProfile(ephemeral_clone->id).has_value());
  REQUIRE(!prismd::CloneProfileRecord(reloaded, original.id).has_value());

  const std::optional<prismd::ProfileRecord> reloaded_renamed =
      reloaded.GetProfile(renamed->id);
  REQUIRE(reloaded_renamed.has_value());
  REQUIRE(prismd::CompareProfiles(*renamed, *reloaded_renamed).identical);

  const std::optional<prismd::ProfileRecord> reloaded_sanitized =
      reloaded.GetProfile(sanitized_clone->id);
  REQUIRE(reloaded_sanitized.has_value());
  REQUIRE(reloaded_sanitized->name == "Renamed With Breaks");
  REQUIRE(reloaded_sanitized->anchor_id == renamed->anchor_id);
  REQUIRE(reloaded_sanitized->engine_flavor == renamed->engine_flavor);

  const prismd::ProfileDiff reloaded_diff =
      prismd::CompareProfiles(*reloaded_renamed, *reloaded_sanitized);
  REQUIRE(!reloaded_diff.identical);
  REQUIRE(reloaded_diff.changed_fields == std::vector<std::string>{"name"});
  REQUIRE(reloaded.ListProfiles().size() == 2);
}

}  // namespace

int main() {
  TestIdenticalProfilesZeroDiff();
  TestSingleAndMultiFieldDriftDetection();
  TestCloneEdgeCases();
  TestDeleteAndRenameEdgeCases();
  std::cout
      << R"({"suite":"prismd_profile_ops_and_diff_edge_cases","status":"PASS"})"
      << "\n";
  return 0;
}
