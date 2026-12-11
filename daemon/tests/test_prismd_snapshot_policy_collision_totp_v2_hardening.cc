// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Adversarial Hardening Unit Test Suite for:
//   - profile_snapshot.{h,cc}
//   - policy_engine.{h,cc}
//   - collision_audit.{h,cc}
//   - totp_rfc6238.{h,cc}

#include "../src/profiles/collision_audit.h"
#include "../src/profiles/policy_engine.h"
#include "../src/profiles/profile_snapshot.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_relay.h"
#include "../src/vault/totp_rfc6238.h"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

int g_tests_run = 0;

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

void RunTest(const char* name, void (*fn)()) {
  fn();
  ++g_tests_run;
  std::cout << "[PASS] " << name << '\n';
}

class ScopedTempDir {
 public:
  explicit ScopedTempDir(std::string_view prefix) {
    static std::atomic<uint64_t> counter{0};
    const auto now_ns =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream name;
    name << prefix << '_' << static_cast<long long>(::getpid()) << '_' << now_ns
         << '_' << seq;
    path_ = std::filesystem::temp_directory_path() / name.str();
    std::error_code ec;
    std::filesystem::create_directories(path_, ec);
    PRISM_REQUIRE(!ec);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

void WriteBinaryFile(const std::filesystem::path& file_path,
                     std::string_view content) {
  std::error_code ec;
  std::filesystem::create_directories(file_path.parent_path(), ec);
  PRISM_REQUIRE(!ec);
  std::ofstream out(file_path,
                    std::ios::out | std::ios::binary | std::ios::trunc);
  PRISM_REQUIRE(out.is_open());
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  out.flush();
  PRISM_REQUIRE(out.good());
}

std::string ReadBinaryFile(const std::filesystem::path& file_path) {
  std::ifstream in(file_path, std::ios::in | std::ios::binary);
  PRISM_REQUIRE(in.is_open());
  std::ostringstream ss;
  ss << in.rdbuf();
  PRISM_REQUIRE(!in.bad());
  return ss.str();
}

bool IsLowerHex64(std::string_view s) {
  if (s.size() != 64) {
    return false;
  }
  for (unsigned char c : s) {
    const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    if (!ok) {
      return false;
    }
  }
  return true;
}

bool IsAllAsciiDigits(std::string_view s) {
  for (unsigned char c : s) {
    if (c < '0' || c > '9') {
      return false;
    }
  }
  return true;
}

// ============================================================================
// 1. profile_snapshot.{h,cc} Adversarial Hardening Tests
// ============================================================================

void TestSnapshotIdValidationBoundaries() {
  PRISM_REQUIRE(prismd::IsSafeSnapshotId("snap-0123456789abcdef"));
  PRISM_REQUIRE(prismd::IsSafeSnapshotId("profile_alpha.v2-01"));

  // Empty, dot, traversal, path separators, whitespace, and control bytes.
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId(""));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("."));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId(".."));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("../escape"));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("a..b"));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("dir/file"));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("dir\\file"));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("snap with space"));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("snap:colon"));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId(std::string("snap\0null", 9)));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("snap\nnewline"));
  PRISM_REQUIRE(!prismd::IsSafeSnapshotId("snap\x7f"));
}

void TestSnapshotCreateListVerifyRestoreDeleteLifecycle() {
  ScopedTempDir tmp("prismd_sub6_snap_lifecycle");
  prismd::ProfileStore profiles(tmp.path());
  prismd::SnapshotStore snapshots(tmp.path());

  const auto p =
      profiles.CreateProfile("Ops \"Primary\"\\EU", "anchor-linux-01", "chromium");
  PRISM_REQUIRE(!p.id.empty());

  // Create two snapshots with special characters in labels.
  const auto s1 = snapshots.CreateSnapshot(p, "baseline\t\"v1\"\\init");
  const auto s2 = snapshots.CreateSnapshot(p, "pre-upgrade\nstage-2");
  PRISM_REQUIRE(s1.has_value());
  PRISM_REQUIRE(s2.has_value());
  PRISM_REQUIRE(s1->snapshot_id != s2->snapshot_id);
  PRISM_REQUIRE(s1->profile_id == p.id);
  PRISM_REQUIRE(s2->profile_id == p.id);
  PRISM_REQUIRE(s1->label == "baseline\t\"v1\"\\init");
  PRISM_REQUIRE(s2->label == "pre-upgrade\nstage-2");
  PRISM_REQUIRE(IsLowerHex64(s1->sha256));
  PRISM_REQUIRE(IsLowerHex64(s2->sha256));

  // Verify no leftover .tmp files and strict 0600 permissions.
  const std::filesystem::path snap1_path =
      tmp.path() / "snapshots" / p.id / (s1->snapshot_id + ".json");
  const std::filesystem::path snap1_tmp =
      tmp.path() / "snapshots" / p.id / (s1->snapshot_id + ".json.tmp");
  PRISM_REQUIRE(std::filesystem::exists(snap1_path));
  PRISM_REQUIRE(!std::filesystem::exists(snap1_tmp));
  struct stat st {};
  PRISM_REQUIRE(::stat(snap1_path.c_str(), &st) == 0);
  PRISM_REQUIRE((st.st_mode & 0777) == 0600);

  // List returns both snapshots sorted deterministically.
  const auto listed = snapshots.ListSnapshots(p.id);
  PRISM_REQUIRE(listed.size() == 2);
  PRISM_REQUIRE(snapshots.VerifySnapshot(p.id, s1->snapshot_id));
  PRISM_REQUIRE(snapshots.VerifySnapshot(p.id, s2->snapshot_id));

  // Restore verification: reload from fresh SnapshotStore instance over same dir.
  prismd::SnapshotStore restored_store(tmp.path());
  const auto restored_list = restored_store.ListSnapshots(p.id);
  PRISM_REQUIRE(restored_list.size() == 2);
  PRISM_REQUIRE(restored_store.VerifySnapshot(p.id, s1->snapshot_id));
  PRISM_REQUIRE(restored_store.VerifySnapshot(p.id, s2->snapshot_id));

  // Deleting snapshot 1 removes it from listing and causes VerifySnapshot to fail.
  std::error_code ec;
  PRISM_REQUIRE(std::filesystem::remove(snap1_path, ec) && !ec);
  PRISM_REQUIRE(!restored_store.VerifySnapshot(p.id, s1->snapshot_id));
  const auto after_delete = restored_store.ListSnapshots(p.id);
  PRISM_REQUIRE(after_delete.size() == 1);
  PRISM_REQUIRE(after_delete[0].snapshot_id == s2->snapshot_id);
  PRISM_REQUIRE(restored_store.VerifySnapshot(p.id, s2->snapshot_id));
}

void TestSnapshotCorruptedAndTamperedFiles() {
  ScopedTempDir tmp("prismd_sub6_snap_corrupt");
  prismd::ProfileStore profiles(tmp.path());
  prismd::SnapshotStore snapshots(tmp.path());

  const auto p = profiles.CreateProfile("AuditTarget", "anchor-win-02", "gecko");
  const auto good = snapshots.CreateSnapshot(p, "clean-state");
  PRISM_REQUIRE(good.has_value());
  PRISM_REQUIRE(snapshots.VerifySnapshot(p.id, good->snapshot_id));

  const std::filesystem::path profile_dir = tmp.path() / "snapshots" / p.id;
  const std::filesystem::path good_path =
      profile_dir / (good->snapshot_id + ".json");
  const std::string original_json = ReadBinaryFile(good_path);

  // 1. Tamper label value while keeping old sha256 -> VerifySnapshot must fail.
  std::string tampered_label = original_json;
  const std::size_t pos = tampered_label.find("clean-state");
  PRISM_REQUIRE(pos != std::string::npos);
  tampered_label.replace(pos, std::string("clean-state").size(), "evil-state!");
  WriteBinaryFile(profile_dir / "snap-tamperedlabel.json", tampered_label);
  WriteBinaryFile(good_path, tampered_label);
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, good->snapshot_id));

  // Restore original and confirm verification recovers.
  WriteBinaryFile(good_path, original_json);
  PRISM_REQUIRE(snapshots.VerifySnapshot(p.id, good->snapshot_id));

  // 2. Trailing garbage after valid JSON object -> rejected.
  WriteBinaryFile(profile_dir / "snap-trailing.json", original_json + "junk");
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, "snap-trailing"));

  // 3. Truncated JSON -> rejected and skipped by ListSnapshots.
  WriteBinaryFile(profile_dir / "snap-truncated.json",
                  original_json.substr(0, original_json.size() / 2));
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, "snap-truncated"));

  // 4. Empty file and non-JSON binary garbage -> rejected.
  WriteBinaryFile(profile_dir / "snap-empty.json", "");
  WriteBinaryFile(profile_dir / "snap-binary.json",
                  std::string("\x00\xff\xfe\x01not-json", 12));
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, "snap-empty"));
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, "snap-binary"));

  // 5. Unknown extra key in JSON -> rejected by strict parser.
  std::string extra_key = original_json;
  const std::size_t close_pos = extra_key.rfind('}');
  PRISM_REQUIRE(close_pos != std::string::npos);
  extra_key.insert(close_pos, ", \"extra\": \"injected\"");
  WriteBinaryFile(profile_dir / "snap-extrakey.json", extra_key);
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, "snap-extrakey"));

  // 6. Uppercase SHA-256 hex -> rejected by IsLowerHex64 check.
  std::string upper_sha = original_json;
  std::string upper_hash = good->sha256;
  for (char& ch : upper_hash) {
    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  }
  const std::size_t sha_pos = upper_sha.find(good->sha256);
  PRISM_REQUIRE(sha_pos != std::string::npos);
  upper_sha.replace(sha_pos, good->sha256.size(), upper_hash);
  if (upper_hash == good->sha256) {
    upper_sha[sha_pos] = 'A';
  }
  WriteBinaryFile(good_path, upper_sha);
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, good->snapshot_id));
  WriteBinaryFile(good_path, original_json);

  // ListSnapshots must only return the single valid, matching snapshot.
  const auto listed = snapshots.ListSnapshots(p.id);
  PRISM_REQUIRE(listed.size() == 1);
  PRISM_REQUIRE(listed[0].snapshot_id == good->snapshot_id);
}

void TestSnapshotMissingProfileIdAndSymlinkDefense() {
  ScopedTempDir tmp("prismd_sub6_snap_missing");
  prismd::SnapshotStore snapshots(tmp.path());

  // Missing / unsafe profile IDs rejected on CreateSnapshot.
  prismd::ProfileRecord empty_id;
  empty_id.id = "";
  empty_id.name = "Ghost";
  empty_id.anchor_id = "anchor-x";
  empty_id.engine_flavor = "chromium";
  PRISM_REQUIRE(!snapshots.CreateSnapshot(empty_id, "lbl").has_value());

  prismd::ProfileRecord traversal_id = empty_id;
  traversal_id.id = "../escape";
  PRISM_REQUIRE(!snapshots.CreateSnapshot(traversal_id, "lbl").has_value());

  prismd::ProfileRecord slash_id = empty_id;
  slash_id.id = "sub/dir";
  PRISM_REQUIRE(!snapshots.CreateSnapshot(slash_id, "lbl").has_value());

  // Missing / nonexistent profile IDs return empty list and false verify.
  PRISM_REQUIRE(snapshots.ListSnapshots("").empty());
  PRISM_REQUIRE(snapshots.ListSnapshots("../escape").empty());
  PRISM_REQUIRE(snapshots.ListSnapshots("nonexistent-profile-404").empty());
  PRISM_REQUIRE(!snapshots.VerifySnapshot("nonexistent-profile-404", "snap-1"));
  PRISM_REQUIRE(!snapshots.VerifySnapshot("valid-id", "../outside"));

  // Symlink attack: snapshot file pointing outside root must be rejected.
  prismd::ProfileRecord p;
  p.id = "profile-symlink-test";
  p.name = "SymlinkTest";
  p.anchor_id = "anchor-sym";
  p.engine_flavor = "chromium";
  p.created_at = "2026-12-09T00:00:00Z";
  const auto valid = snapshots.CreateSnapshot(p, "real");
  PRISM_REQUIRE(valid.has_value());

  const std::filesystem::path outside_file = tmp.path() / "outside.json";
  const std::filesystem::path real_snap =
      tmp.path() / "snapshots" / p.id / (valid->snapshot_id + ".json");
  WriteBinaryFile(outside_file, ReadBinaryFile(real_snap));

  const std::filesystem::path sym_snap =
      tmp.path() / "snapshots" / p.id / "snap-symlinked.json";
  std::error_code ec;
  std::filesystem::create_symlink(outside_file, sym_snap, ec);
  PRISM_REQUIRE(!ec);
  PRISM_REQUIRE(!snapshots.VerifySnapshot(p.id, "snap-symlinked"));
  const auto listed = snapshots.ListSnapshots(p.id);
  PRISM_REQUIRE(listed.size() == 1);
  PRISM_REQUIRE(listed[0].snapshot_id == valid->snapshot_id);
}

// ============================================================================
// 2. policy_engine.{h,cc} Adversarial Hardening Tests
// ============================================================================

void TestPolicyEngineStrictBalancedAndBlockedModes() {
  ScopedTempDir tmp("prismd_sub6_policy_modes");
  prismd::ProfileStore store(tmp.path());
  prismd::ProxyRelayManager relays;

  const auto p = store.CreateProfile("StrictProfile", "anchor-linux-x64", "chromium");

  // 1. Blocked state: no engine registered and no proxy relay.
  const auto blocked = prismd::EvaluateLaunchPolicy(p, store, relays);
  PRISM_REQUIRE(!blocked.launch_allowed);
  PRISM_REQUIRE(!blocked.verified_engine_present);
  PRISM_REQUIRE(!blocked.proxy_relay_active);
  PRISM_REQUIRE(blocked.blockers.size() == 1);
  PRISM_REQUIRE(blocked.warnings.size() == 1);
  PRISM_REQUIRE(blocked.blockers[0].find("chromium") != std::string::npos);

  // 2. Balanced/warn-only state: register verified chromium engine, still no relay.
  const std::filesystem::path engine_bin = tmp.path() / "prism-chromium";
  WriteBinaryFile(engine_bin, "ELF-clean-room-prism-chromium-binary-v1");
  PRISM_REQUIRE(store.RegisterEngine("chromium", "134.0.1", engine_bin.string(), 35));

  const auto balanced = prismd::EvaluateLaunchPolicy(p, store, relays);
  PRISM_REQUIRE(balanced.launch_allowed);
  PRISM_REQUIRE(balanced.verified_engine_present);
  PRISM_REQUIRE(!balanced.proxy_relay_active);
  PRISM_REQUIRE(balanced.blockers.empty());
  PRISM_REQUIRE(balanced.warnings.size() == 1);

  // 3. Strict/full-ready state: start loopback proxy relay for this profile.
  prismd::ProxyRelayConfig rcfg;
  rcfg.profile_id = p.id;
  rcfg.upstream_scheme = "http";
  rcfg.upstream_host = "127.0.0.1";
  rcfg.upstream_port = 18080;
  const auto relay_info = relays.StartRelay(rcfg);
  PRISM_REQUIRE(relay_info.has_value());

  const auto strict_ready = prismd::EvaluateLaunchPolicy(p, store, relays);
  PRISM_REQUIRE(strict_ready.launch_allowed);
  PRISM_REQUIRE(strict_ready.verified_engine_present);
  PRISM_REQUIRE(strict_ready.proxy_relay_active);
  PRISM_REQUIRE(strict_ready.blockers.empty());
  PRISM_REQUIRE(strict_ready.warnings.empty());

  // Cross-profile isolation: another profile must NOT inherit p's relay.
  const auto other = store.CreateProfile("OtherProfile", "anchor-mac-arm64", "chromium");
  const auto other_res = prismd::EvaluateLaunchPolicy(other, store, relays);
  PRISM_REQUIRE(other_res.launch_allowed);
  PRISM_REQUIRE(other_res.verified_engine_present);
  PRISM_REQUIRE(!other_res.proxy_relay_active);
  PRISM_REQUIRE(other_res.warnings.size() == 1);

  // Stopping relay immediately returns p to warn-only state.
  PRISM_REQUIRE(relays.StopRelay(p.id));
  const auto after_stop = prismd::EvaluateLaunchPolicy(p, store, relays);
  PRISM_REQUIRE(after_stop.launch_allowed);
  PRISM_REQUIRE(!after_stop.proxy_relay_active);
  PRISM_REQUIRE(after_stop.warnings.size() == 1);
  relays.StopAll();
}

void TestPolicyEngineUnknownFlavorAnchorAndTamperedEngine() {
  ScopedTempDir tmp("prismd_sub6_policy_edge");
  prismd::ProfileStore store(tmp.path());
  prismd::ProxyRelayManager relays;

  const std::filesystem::path gecko_v1 = tmp.path() / "prism-gecko-v1";
  const std::filesystem::path gecko_v2 = tmp.path() / "prism-gecko-v2";
  WriteBinaryFile(gecko_v1, "gecko-binary-v1-payload");
  WriteBinaryFile(gecko_v2, "gecko-binary-v2-payload");
  PRISM_REQUIRE(!store.RegisterEngine("gecko", "128.0.0", gecko_v1.string(), 34));
  PRISM_REQUIRE(store.RegisterEngine("gecko", "128.0.0", gecko_v1.string(), 35));

  // Unknown engine flavor & unknown/empty anchor edge cases.
  prismd::ProfileRecord unknown_flavor;
  unknown_flavor.id = "prof-unknown-os";
  unknown_flavor.name = "UnknownOS";
  unknown_flavor.anchor_id = "anchor-unknown-os-plan9";
  unknown_flavor.engine_flavor = "custom-unknown-engine";
  const auto unknown_res = prismd::EvaluateLaunchPolicy(unknown_flavor, store, relays);
  PRISM_REQUIRE(!unknown_res.launch_allowed);
  PRISM_REQUIRE(!unknown_res.verified_engine_present);
  PRISM_REQUIRE(unknown_res.blockers.size() == 1);
  PRISM_REQUIRE(unknown_res.blockers[0].find("custom-unknown-engine") !=
                std::string::npos);

  prismd::ProfileRecord empty_fields;
  empty_fields.id = "prof-empty";
  empty_fields.name = "EmptyFields";
  empty_fields.anchor_id = "";
  empty_fields.engine_flavor = "";
  const auto empty_res = prismd::EvaluateLaunchPolicy(empty_fields, store, relays);
  PRISM_REQUIRE(!empty_res.launch_allowed);
  PRISM_REQUIRE(!empty_res.verified_engine_present);

  // Tamper gecko_v1 on disk -> integrity fails -> launch blocked.
  const auto gecko_profile =
      store.CreateProfile("GeckoOps", "anchor-freebsd-unknown", "gecko");
  PRISM_REQUIRE(prismd::EvaluateLaunchPolicy(gecko_profile, store, relays).launch_allowed);

  WriteBinaryFile(gecko_v1, "gecko-binary-v1-TAMPERED");
  const auto tampered_res =
      prismd::EvaluateLaunchPolicy(gecko_profile, store, relays);
  PRISM_REQUIRE(!tampered_res.launch_allowed);
  PRISM_REQUIRE(!tampered_res.verified_engine_present);
  PRISM_REQUIRE(tampered_res.blockers.size() == 1);

  // Register intact second version -> fallback finds verified v2 and allows launch.
  PRISM_REQUIRE(store.RegisterEngine("gecko", "128.1.0", gecko_v2.string(), 35));
  const auto recovered_res =
      prismd::EvaluateLaunchPolicy(gecko_profile, store, relays);
  PRISM_REQUIRE(recovered_res.launch_allowed);
  PRISM_REQUIRE(recovered_res.verified_engine_present);
  PRISM_REQUIRE(recovered_res.blockers.empty());

  // Determinism check across repeated evaluations.
  const auto repeat_res =
      prismd::EvaluateLaunchPolicy(gecko_profile, store, relays);
  PRISM_REQUIRE(repeat_res.launch_allowed == recovered_res.launch_allowed);
  PRISM_REQUIRE(repeat_res.verified_engine_present ==
                recovered_res.verified_engine_present);
  PRISM_REQUIRE(repeat_res.proxy_relay_active == recovered_res.proxy_relay_active);
  PRISM_REQUIRE(repeat_res.blockers == recovered_res.blockers);
  PRISM_REQUIRE(repeat_res.warnings == recovered_res.warnings);
}

// ============================================================================
// 3. collision_audit.{h,cc} Adversarial Hardening Tests
// ============================================================================

void TestCollisionAuditEmptyAndSingleProfileFleet() {
  ScopedTempDir tmp("prismd_sub6_coll_empty");
  prismd::ProfileStore store(tmp.path());

  // Empty fleet -> zero collisions, score 100, exact deterministic JSON.
  const auto empty_rep = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(empty_rep.total_profiles == 0);
  PRISM_REQUIRE(empty_rep.duplicate_names == 0);
  PRISM_REQUIRE(empty_rep.duplicate_anchors == 0);
  PRISM_REQUIRE(empty_rep.uniqueness_score == 100);
  PRISM_REQUIRE(empty_rep.findings.empty());
  PRISM_REQUIRE(
      prismd::FormatCollisionAuditJson(empty_rep) ==
      "{\"total_profiles\":0,\"duplicate_names\":0,\"duplicate_anchors\":0,"
      "\"uniqueness_score\":100,\"findings\":[]}");

  // Single profile -> zero collisions, score 100.
  const auto solo = store.CreateProfile("SoloProfile", "anchor-solo-1", "chromium");
  PRISM_REQUIRE(!solo.id.empty());
  const auto solo_rep = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(solo_rep.total_profiles == 1);
  PRISM_REQUIRE(solo_rep.duplicate_names == 0);
  PRISM_REQUIRE(solo_rep.duplicate_anchors == 0);
  PRISM_REQUIRE(solo_rep.uniqueness_score == 100);
  PRISM_REQUIRE(solo_rep.findings.empty());
}

void TestCollisionAuditDuplicatesClampingAndDeletion() {
  ScopedTempDir tmp("prismd_sub6_coll_dups");
  prismd::ProfileStore store(tmp.path());

  // 3 profiles sharing same anchor, 2 of them also sharing same name.
  const auto p1 = store.CreateProfile("SharedName", "anchor-dup-1", "chromium");
  const auto p2 = store.CreateProfile("SharedName", "anchor-dup-1", "gecko");
  const auto p3 = store.CreateProfile("UniqueName", "anchor-dup-1", "chromium");

  const auto rep = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(rep.total_profiles == 3);
  PRISM_REQUIRE(rep.duplicate_names == 1);    // 2 - 1
  PRISM_REQUIRE(rep.duplicate_anchors == 2);  // 3 - 1
  // Penalty: 1*15 + 2*10 = 35 -> uniqueness_score = 65.
  PRISM_REQUIRE(rep.uniqueness_score == 65);
  PRISM_REQUIRE(rep.findings.size() == 2);

  // Deleting p2 and p3 leaves a single active profile -> score returns to 100.
  PRISM_REQUIRE(store.DeleteProfile(p2.id));
  PRISM_REQUIRE(store.DeleteProfile(p3.id));
  const auto cleaned = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(cleaned.total_profiles == 1);
  PRISM_REQUIRE(cleaned.duplicate_names == 0);
  PRISM_REQUIRE(cleaned.duplicate_anchors == 0);
  PRISM_REQUIRE(cleaned.uniqueness_score == 100);
  PRISM_REQUIRE(cleaned.findings.empty());
  (void)p1;

  // Heavy fleet duplication must clamp uniqueness_score cleanly at 0 (no negative).
  ScopedTempDir tmp_heavy("prismd_sub6_coll_heavy");
  prismd::ProfileStore heavy_store(tmp_heavy.path());
  for (int i = 0; i < 12; ++i) {
    (void)heavy_store.CreateProfile("Clone", "anchor-clone", "chromium");
  }
  const auto heavy_rep = prismd::AuditProfileCollisions(heavy_store);
  PRISM_REQUIRE(heavy_rep.total_profiles == 12);
  PRISM_REQUIRE(heavy_rep.duplicate_names == 11);
  PRISM_REQUIRE(heavy_rep.duplicate_anchors == 11);
  PRISM_REQUIRE(heavy_rep.uniqueness_score == 0);
}

void TestCollisionAuditJsonEscapingAndDeterminism() {
  // Control bytes 0x00-0x1F, 0x7F, quotes, backslashes, standard escapes.
  const std::string tricky = std::string("a\"b\\c\bd\fe\nf\rg\th") +
                             std::string("\x00\x01\x1f\x7f", 4);
  const std::string escaped = prismd::EscapeCollisionAuditJson(tricky);
  PRISM_REQUIRE(escaped == "a\\\"b\\\\c\\bd\\fe\\nf\\rg\\th\\u0000\\u0001\\u001f\\u007f");

  // Direct FormatCollisionAuditJson score clamping for out-of-range scores.
  prismd::CollisionAuditReport low_rep;
  low_rep.total_profiles = 5;
  low_rep.duplicate_names = 4;
  low_rep.duplicate_anchors = 4;
  low_rep.uniqueness_score = -42;
  low_rep.findings = {"finding with \"quote\" and \n newline"};
  const std::string low_json_1 = prismd::FormatCollisionAuditJson(low_rep);
  const std::string low_json_2 = prismd::FormatCollisionAuditJson(low_rep);
  PRISM_REQUIRE(low_json_1 == low_json_2);
  PRISM_REQUIRE(low_json_1.find("\"uniqueness_score\":0") != std::string::npos);
  PRISM_REQUIRE(low_json_1.find("\\\"quote\\\" and \\n newline") !=
                std::string::npos);

  prismd::CollisionAuditReport high_rep;
  high_rep.uniqueness_score = 999;
  const std::string high_json = prismd::FormatCollisionAuditJson(high_rep);
  PRISM_REQUIRE(high_json.find("\"uniqueness_score\":100") != std::string::npos);
}

// ============================================================================
// 4. totp_rfc6238.{h,cc} Adversarial Hardening Tests
// ============================================================================

void TestTotpRfc6238AppendixBSha1Vectors() {
  // RFC 6238 Appendix B SHA-1 test secret: ASCII "12345678901234567890"
  const std::string kRfcSecret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";

  struct Vector {
    int64_t unix_time;
    const char* expected_8;
    const char* expected_6;
    uint64_t expected_remaining;
  };

  const Vector vectors[] = {
      {int64_t{59}, "94287082", "287082", 1ULL},
      {int64_t{1111111109}, "07081804", "081804", 1ULL},
      {int64_t{1111111111}, "14050471", "050471", 29ULL},
      {int64_t{1234567890}, "89005924", "005924", 30ULL},
      {int64_t{2000000000}, "69279037", "279037", 10ULL},
      {int64_t{20000000000}, "65353130", "353130", 10ULL},
  };

  for (const auto& v : vectors) {
    const auto r8 = prismd::GenerateTotpRfc6238(kRfcSecret, v.unix_time, 30, 8);
    PRISM_REQUIRE(r8.ok);
    PRISM_REQUIRE(r8.code == v.expected_8);
    PRISM_REQUIRE(r8.remaining_seconds == v.expected_remaining);
    PRISM_REQUIRE(r8.error.empty());

    const auto r6 = prismd::GenerateTotpRfc6238(kRfcSecret, v.unix_time, 30, 6);
    PRISM_REQUIRE(r6.ok);
    PRISM_REQUIRE(r6.code == v.expected_6);
    PRISM_REQUIRE(r6.remaining_seconds == v.expected_remaining);
    PRISM_REQUIRE(r6.error.empty());
  }

  // Case-insensitive + whitespace/hyphen/padding tolerance must match exactly.
  const std::string messy_secret = "  gezd-gnbv\tgy3t-qojq\r\ngezd gnbv gy3t qojq====  ";
  const auto r_messy = prismd::GenerateTotpRfc6238(messy_secret, int64_t{1234567890}, 30, 8);
  PRISM_REQUIRE(r_messy.ok);
  PRISM_REQUIRE(r_messy.code == "89005924");
  PRISM_REQUIRE(r_messy.remaining_seconds == 30ULL);
}

void TestTotpInvalidBase32SecretRejection() {
  const std::vector<std::string> bad_secrets = {
      "",
      "   \t\r\n---===",
      "A",           // 5 bits -> 0 decoded bytes
      "GEZDGNBV01",  // '0' and '1' are invalid in RFC 4648 Base32
      "GEZDGNBV89",  // '8' and '9' are invalid in RFC 4648 Base32
      "GEZDGNBV!@",  // punctuation
      "GEZDGNBV/+",  // Base64 chars, not Base32
      std::string("GEZD\x80GNBV", 9),
      std::string(1025, 'A'),  // exceeds 1024-byte max encoded secret limit
  };

  for (const auto& secret : bad_secrets) {
    const auto res = prismd::GenerateTotpRfc6238(secret, int64_t{1234567890}, 30, 6);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(res.code.empty());
    PRISM_REQUIRE(!res.error.empty());
  }

  // Exact 1024-byte boundary must succeed.
  const auto max_ok =
      prismd::GenerateTotpRfc6238(std::string(1024, 'A'), int64_t{1234567890}, 30, 6);
  PRISM_REQUIRE(max_ok.ok);
  PRISM_REQUIRE(max_ok.code.size() == 6);
  PRISM_REQUIRE(IsAllAsciiDigits(max_ok.code));
}

void TestTotpEpochBoundariesAndCodeLengthValidation() {
  const std::string kRfcSecret = "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";

  // unix_time <= 0 falls back to current system clock.
  const int64_t fallback_times[] = {
      int64_t{0},
      int64_t{-1},
      std::numeric_limits<int64_t>::min(),
  };
  for (int64_t ts : fallback_times) {
    const auto r = prismd::GenerateTotpRfc6238(kRfcSecret, ts, 30, 6);
    PRISM_REQUIRE(r.ok);
    PRISM_REQUIRE(r.code.size() == 6);
    PRISM_REQUIRE(IsAllAsciiDigits(r.code));
    PRISM_REQUIRE(r.remaining_seconds >= 1ULL && r.remaining_seconds <= 30ULL);
  }

  // Counter step transition at t=29 -> t=30.
  const auto t1 = prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{1}, 30, 6);
  const auto t29 = prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{29}, 30, 6);
  const auto t30 = prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{30}, 30, 6);
  PRISM_REQUIRE(t1.ok && t29.ok && t30.ok);
  PRISM_REQUIRE(t1.code == t29.code);
  PRISM_REQUIRE(t1.remaining_seconds == 29ULL);
  PRISM_REQUIRE(t29.remaining_seconds == 1ULL);
  PRISM_REQUIRE(t30.remaining_seconds == 30ULL);

  // Extreme positive 64-bit timestamp (INT64_MAX) must not overflow.
  const auto tmax = prismd::GenerateTotpRfc6238(
      kRfcSecret, std::numeric_limits<int64_t>::max(), 30, 6);
  PRISM_REQUIRE(tmax.ok);
  PRISM_REQUIRE(tmax.code.size() == 6);
  PRISM_REQUIRE(IsAllAsciiDigits(tmax.code));
  PRISM_REQUIRE(tmax.remaining_seconds >= 1ULL &&
                tmax.remaining_seconds <= 30ULL);

  // Code length validation: digits 1..10 succeed, 0 and >10 fail.
  for (uint32_t d = 1; d <= 10; ++d) {
    const auto rd = prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{1234567890}, 30, d);
    PRISM_REQUIRE(rd.ok);
    PRISM_REQUIRE(rd.code.size() == d);
    PRISM_REQUIRE(IsAllAsciiDigits(rd.code));
  }
  const uint32_t bad_digits[] = {
      0u, 11u, 64u, std::numeric_limits<uint32_t>::max()};
  for (uint32_t bad_d : bad_digits) {
    const auto rd =
        prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{1234567890}, 30, bad_d);
    PRISM_REQUIRE(!rd.ok);
    PRISM_REQUIRE(!rd.error.empty());
  }

  // Period validation: 1..3600 succeed, 0 and >3600 fail.
  const auto p_min = prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{1234567890}, 1, 6);
  const auto p_max =
      prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{1234567890}, 3600, 6);
  PRISM_REQUIRE(p_min.ok && p_min.remaining_seconds == 1ULL);
  PRISM_REQUIRE(p_max.ok && p_max.remaining_seconds >= 1ULL &&
                p_max.remaining_seconds <= 3600ULL);
  const uint32_t bad_periods[] = {
      0u, 3601u, std::numeric_limits<uint32_t>::max()};
  for (uint32_t bad_p : bad_periods) {
    const auto rp =
        prismd::GenerateTotpRfc6238(kRfcSecret, int64_t{1234567890}, bad_p, 6);
    PRISM_REQUIRE(!rp.ok);
    PRISM_REQUIRE(!rp.error.empty());
  }
}

}  // namespace

int main() {
  RunTest("SnapshotIdValidationBoundaries", TestSnapshotIdValidationBoundaries);
  RunTest("SnapshotCreateListVerifyRestoreDeleteLifecycle",
          TestSnapshotCreateListVerifyRestoreDeleteLifecycle);
  RunTest("SnapshotCorruptedAndTamperedFiles",
          TestSnapshotCorruptedAndTamperedFiles);
  RunTest("SnapshotMissingProfileIdAndSymlinkDefense",
          TestSnapshotMissingProfileIdAndSymlinkDefense);
  RunTest("PolicyEngineStrictBalancedAndBlockedModes",
          TestPolicyEngineStrictBalancedAndBlockedModes);
  RunTest("PolicyEngineUnknownFlavorAnchorAndTamperedEngine",
          TestPolicyEngineUnknownFlavorAnchorAndTamperedEngine);
  RunTest("CollisionAuditEmptyAndSingleProfileFleet",
          TestCollisionAuditEmptyAndSingleProfileFleet);
  RunTest("CollisionAuditDuplicatesClampingAndDeletion",
          TestCollisionAuditDuplicatesClampingAndDeletion);
  RunTest("CollisionAuditJsonEscapingAndDeterminism",
          TestCollisionAuditJsonEscapingAndDeterminism);
  RunTest("TotpRfc6238AppendixBSha1Vectors", TestTotpRfc6238AppendixBSha1Vectors);
  RunTest("TotpInvalidBase32SecretRejection",
          TestTotpInvalidBase32SecretRejection);
  RunTest("TotpEpochBoundariesAndCodeLengthValidation",
          TestTotpEpochBoundariesAndCodeLengthValidation);

  std::cout << "ALL " << g_tests_run << " HARDENING TEST CASES PASSED\n";
  return 0;
}
