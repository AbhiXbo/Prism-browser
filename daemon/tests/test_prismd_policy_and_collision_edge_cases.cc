// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Boundary & Adversarial Unit Tests for PolicyEngine and CollisionAudit

#include "../src/profiles/collision_audit.h"
#include "../src/profiles/policy_engine.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_relay.h"

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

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
  std::ofstream out(file_path,
                    std::ios::out | std::ios::binary | std::ios::trunc);
  PRISM_REQUIRE(out.is_open());
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  out.flush();
  PRISM_REQUIRE(out.good());
}

void TestCollisionAuditEmptyFleetAndAllDeleted() {
  ScopedTempDir tmp("prismd_collision_empty");
  prismd::ProfileStore store(tmp.path());

  // 1. Fresh empty fleet has zero profiles, zero collisions, score 100.
  const auto empty_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(empty_report.total_profiles == 0);
  PRISM_REQUIRE(empty_report.duplicate_names == 0);
  PRISM_REQUIRE(empty_report.duplicate_anchors == 0);
  PRISM_REQUIRE(empty_report.uniqueness_score == 100);
  PRISM_REQUIRE(empty_report.findings.empty());

  // 2. Fleet where all created profiles are deleted returns to clean empty state.
  const auto p1 = store.CreateProfile("Alpha", "anchor-shared", "chromium");
  const auto p2 = store.CreateProfile("Alpha", "anchor-shared", "gecko");
  PRISM_REQUIRE(store.DeleteProfile(p1.id));
  PRISM_REQUIRE(store.DeleteProfile(p2.id));

  const auto post_purge = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(post_purge.total_profiles == 0);
  PRISM_REQUIRE(post_purge.duplicate_names == 0);
  PRISM_REQUIRE(post_purge.duplicate_anchors == 0);
  PRISM_REQUIRE(post_purge.uniqueness_score == 100);
  PRISM_REQUIRE(post_purge.findings.empty());
}

void TestCollisionAuditUniqueAnchorsZeroCollisions() {
  ScopedTempDir tmp("prismd_collision_unique");
  prismd::ProfileStore store(tmp.path());

  // Single profile boundary.
  const auto single = store.CreateProfile("Solo", "anchor-001", "chromium");
  PRISM_REQUIRE(!single.id.empty());
  const auto single_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(single_report.total_profiles == 1);
  PRISM_REQUIRE(single_report.duplicate_names == 0);
  PRISM_REQUIRE(single_report.duplicate_anchors == 0);
  PRISM_REQUIRE(single_report.uniqueness_score == 100);
  PRISM_REQUIRE(single_report.findings.empty());

  // Multiple unique names and anchors (including case-distinct values).
  (void)store.CreateProfile("solo", "ANCHOR-001", "gecko");
  (void)store.CreateProfile("Work-EU", "anchor-002", "chromium");
  (void)store.CreateProfile("Research-US", "anchor-003", "gecko");
  (void)store.CreateProfile("QA-Lab", "anchor-004", "chromium");

  const auto unique_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(unique_report.total_profiles == 5);
  PRISM_REQUIRE(unique_report.duplicate_names == 0);
  PRISM_REQUIRE(unique_report.duplicate_anchors == 0);
  PRISM_REQUIRE(unique_report.uniqueness_score == 100);
  PRISM_REQUIRE(unique_report.findings.empty());
}

void TestCollisionAuditDuplicateAnchorsAndNames() {
  ScopedTempDir tmp("prismd_collision_dups");
  prismd::ProfileStore store(tmp.path());

  // Three profiles sharing the same anchor_id with unique names -> 2 duplicate anchors (-20).
  const auto p1 = store.CreateProfile("Node-A", "anchor-dup-x", "chromium");
  const auto p2 = store.CreateProfile("Node-B", "anchor-dup-x", "gecko");
  const auto p3 = store.CreateProfile("Node-C", "anchor-dup-x", "chromium");

  const auto anchor_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(anchor_report.total_profiles == 3);
  PRISM_REQUIRE(anchor_report.duplicate_names == 0);
  PRISM_REQUIRE(anchor_report.duplicate_anchors == 2);
  PRISM_REQUIRE(anchor_report.uniqueness_score == 80);
  PRISM_REQUIRE(anchor_report.findings.size() == 1);
  PRISM_REQUIRE(anchor_report.findings[0].find("Duplicate anchor_id") !=
                std::string::npos);
  PRISM_REQUIRE(anchor_report.findings[0].find("anchor-dup-x") !=
                std::string::npos);
  PRISM_REQUIRE(anchor_report.findings[0].find("3 active profiles") !=
                std::string::npos);
  PRISM_REQUIRE(anchor_report.findings[0].find(p1.id) != std::string::npos);
  PRISM_REQUIRE(anchor_report.findings[0].find(p2.id) != std::string::npos);
  PRISM_REQUIRE(anchor_report.findings[0].find(p3.id) != std::string::npos);

  // Deleting two of the three colliding profiles clears the anchor collision completely.
  PRISM_REQUIRE(store.DeleteProfile(p2.id));
  PRISM_REQUIRE(store.DeleteProfile(p3.id));

  const auto resolved_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(resolved_report.total_profiles == 1);
  PRISM_REQUIRE(resolved_report.duplicate_names == 0);
  PRISM_REQUIRE(resolved_report.duplicate_anchors == 0);
  PRISM_REQUIRE(resolved_report.uniqueness_score == 100);
  PRISM_REQUIRE(resolved_report.findings.empty());

  // Adversarial: empty name/anchor defaults collapse onto identical fallback values.
  (void)store.CreateProfile("", "", "chromium");
  (void)store.CreateProfile("", "", "gecko");
  const auto default_dup_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(default_dup_report.total_profiles == 3);
  PRISM_REQUIRE(default_dup_report.duplicate_names == 1);
  PRISM_REQUIRE(default_dup_report.duplicate_anchors == 1);
  PRISM_REQUIRE(default_dup_report.uniqueness_score == 75);
  PRISM_REQUIRE(default_dup_report.findings.size() == 2);
}

void TestCollisionAuditScoreFloorClampingAndReload() {
  ScopedTempDir tmp("prismd_collision_clamp");
  prismd::ProfileStore store(tmp.path());

  // Create 12 profiles with identical name and identical anchor -> 11 dup names, 11 dup anchors.
  // Raw penalty = 11*15 + 11*10 = 275; uniqueness_score must clamp cleanly to 0.
  for (int i = 0; i < 12; ++i) {
    const auto rec = store.CreateProfile("Cloned", "anchor-cloned", "chromium");
    PRISM_REQUIRE(!rec.id.empty());
  }

  const auto saturated = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(saturated.total_profiles == 12);
  PRISM_REQUIRE(saturated.duplicate_names == 11);
  PRISM_REQUIRE(saturated.duplicate_anchors == 11);
  PRISM_REQUIRE(saturated.uniqueness_score == 0);
  PRISM_REQUIRE(saturated.findings.size() == 2);

  // Verify persistence across ProfileStore reload produces identical audit output.
  prismd::ProfileStore reloaded(tmp.path());
  const auto reloaded_report = prismd::AuditProfileCollisions(reloaded);
  PRISM_REQUIRE(reloaded_report.total_profiles == saturated.total_profiles);
  PRISM_REQUIRE(reloaded_report.duplicate_names == saturated.duplicate_names);
  PRISM_REQUIRE(reloaded_report.duplicate_anchors == saturated.duplicate_anchors);
  PRISM_REQUIRE(reloaded_report.uniqueness_score == 0);
  PRISM_REQUIRE(reloaded_report.findings.size() == 2);
}

void TestPolicyEngineFailWithoutEngineOrFlavorMismatch() {
  ScopedTempDir tmp("prismd_policy_fail");
  prismd::ProfileStore store(tmp.path());
  prismd::ProxyRelayManager relays;

  const auto chromium_prof =
      store.CreateProfile("ChromiumUser", "anchor-c1", "chromium");
  const auto gecko_prof =
      store.CreateProfile("GeckoUser", "anchor-g1", "gecko");

  // 1. No engines registered and no relay -> blocked with 1 blocker and 1 warning.
  const auto empty_res =
      prismd::EvaluateLaunchPolicy(chromium_prof, store, relays);
  PRISM_REQUIRE(!empty_res.launch_allowed);
  PRISM_REQUIRE(!empty_res.verified_engine_present);
  PRISM_REQUIRE(!empty_res.proxy_relay_active);
  PRISM_REQUIRE(empty_res.blockers.size() == 1);
  PRISM_REQUIRE(empty_res.blockers[0].find("chromium") != std::string::npos);
  PRISM_REQUIRE(empty_res.warnings.size() == 1);
  PRISM_REQUIRE(empty_res.warnings[0].find("proxy relay") != std::string::npos);

  // 2. Register only a verified gecko engine -> chromium still blocked, gecko allowed with warning.
  const std::filesystem::path gecko_bin = tmp.path() / "prism-gecko-bin";
  WriteBinaryFile(gecko_bin, "PRISM_GECKO_BINARY_PAYLOAD_V159");
  PRISM_REQUIRE(store.RegisterEngine("gecko", "159.0", gecko_bin.string(), 35));

  const auto mismatch_res =
      prismd::EvaluateLaunchPolicy(chromium_prof, store, relays);
  PRISM_REQUIRE(!mismatch_res.launch_allowed);
  PRISM_REQUIRE(!mismatch_res.verified_engine_present);
  PRISM_REQUIRE(!mismatch_res.proxy_relay_active);
  PRISM_REQUIRE(mismatch_res.blockers.size() == 1);
  PRISM_REQUIRE(mismatch_res.warnings.size() == 1);

  const auto gecko_no_relay =
      prismd::EvaluateLaunchPolicy(gecko_prof, store, relays);
  PRISM_REQUIRE(gecko_no_relay.launch_allowed);
  PRISM_REQUIRE(gecko_no_relay.verified_engine_present);
  PRISM_REQUIRE(!gecko_no_relay.proxy_relay_active);
  PRISM_REQUIRE(gecko_no_relay.blockers.empty());
  PRISM_REQUIRE(gecko_no_relay.warnings.size() == 1);
}

void TestPolicyEnginePassWithRelayAndProfileIsolation() {
  ScopedTempDir tmp("prismd_policy_pass");
  prismd::ProfileStore store(tmp.path());
  prismd::ProxyRelayManager relays;

  const auto p1 = store.CreateProfile("Ops-1", "anchor-ops-1", "chromium");
  const auto p2 = store.CreateProfile("Ops-2", "anchor-ops-2", "chromium");

  const std::filesystem::path chromium_bin = tmp.path() / "prism-chromium-bin";
  WriteBinaryFile(chromium_bin, "PRISM_CHROMIUM_BINARY_PAYLOAD_M159");
  PRISM_REQUIRE(
      store.RegisterEngine("chromium", "159.0", chromium_bin.string(), 35));

  prismd::ProxyRelayConfig cfg;
  cfg.profile_id = p1.id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 18080;
  const auto started = relays.StartRelay(cfg);
  PRISM_REQUIRE(started.has_value());

  // 1. Target profile with verified engine + active relay passes cleanly with zero warnings/blockers.
  const auto pass_res = prismd::EvaluateLaunchPolicy(p1, store, relays);
  PRISM_REQUIRE(pass_res.launch_allowed);
  PRISM_REQUIRE(pass_res.verified_engine_present);
  PRISM_REQUIRE(pass_res.proxy_relay_active);
  PRISM_REQUIRE(pass_res.blockers.empty());
  PRISM_REQUIRE(pass_res.warnings.empty());

  // 2. Sibling profile without its own relay does NOT inherit p1's relay status.
  const auto sibling_res = prismd::EvaluateLaunchPolicy(p2, store, relays);
  PRISM_REQUIRE(sibling_res.launch_allowed);
  PRISM_REQUIRE(sibling_res.verified_engine_present);
  PRISM_REQUIRE(!sibling_res.proxy_relay_active);
  PRISM_REQUIRE(sibling_res.blockers.empty());
  PRISM_REQUIRE(sibling_res.warnings.size() == 1);

  // 3. Stopping p1's relay restores the missing-relay warning while keeping launch allowed.
  PRISM_REQUIRE(relays.StopRelay(p1.id));
  const auto post_stop = prismd::EvaluateLaunchPolicy(p1, store, relays);
  PRISM_REQUIRE(post_stop.launch_allowed);
  PRISM_REQUIRE(post_stop.verified_engine_present);
  PRISM_REQUIRE(!post_stop.proxy_relay_active);
  PRISM_REQUIRE(post_stop.blockers.empty());
  PRISM_REQUIRE(post_stop.warnings.size() == 1);
}

void TestPolicyEngineAdversarialTamperFallbackAndRogueFlavor() {
  ScopedTempDir tmp("prismd_policy_adversarial");
  prismd::ProfileStore store(tmp.path());
  prismd::ProxyRelayManager relays;

  const auto prof =
      store.CreateProfile("Hardened", "anchor-hard-1", "chromium");

  const std::filesystem::path bin_v1 = tmp.path() / "prism-chromium-v1";
  const std::filesystem::path bin_v2 = tmp.path() / "prism-chromium-v2";
  WriteBinaryFile(bin_v1, "CHROMIUM_ENGINE_V1_ORIGINAL_BYTES");
  WriteBinaryFile(bin_v2, "CHROMIUM_ENGINE_V2_ORIGINAL_BYTES");

  PRISM_REQUIRE(
      store.RegisterEngine("chromium", "159.0.1", bin_v1.string(), 35));
  PRISM_REQUIRE(
      store.RegisterEngine("chromium", "159.0.2", bin_v2.string(), 35));

  prismd::ProxyRelayConfig cfg;
  cfg.profile_id = prof.id;
  cfg.upstream_scheme = "socks5";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 19050;
  PRISM_REQUIRE(relays.StartRelay(cfg).has_value());

  // 1. Tamper v1 on disk -> v2 is still SHA-256 valid, so policy still passes.
  WriteBinaryFile(bin_v1, "CHROMIUM_ENGINE_V1_TAMPERED_BYTES");
  const auto fallback_res = prismd::EvaluateLaunchPolicy(prof, store, relays);
  PRISM_REQUIRE(fallback_res.launch_allowed);
  PRISM_REQUIRE(fallback_res.verified_engine_present);
  PRISM_REQUIRE(fallback_res.proxy_relay_active);
  PRISM_REQUIRE(fallback_res.blockers.empty());
  PRISM_REQUIRE(fallback_res.warnings.empty());

  // 2. Tamper v2 as well -> no verified engine left, so policy blocks even with active relay.
  WriteBinaryFile(bin_v2, "CHROMIUM_ENGINE_V2_TAMPERED_BYTES");
  const auto all_tampered = prismd::EvaluateLaunchPolicy(prof, store, relays);
  PRISM_REQUIRE(!all_tampered.launch_allowed);
  PRISM_REQUIRE(!all_tampered.verified_engine_present);
  PRISM_REQUIRE(all_tampered.proxy_relay_active);
  PRISM_REQUIRE(all_tampered.blockers.size() == 1);
  PRISM_REQUIRE(all_tampered.warnings.empty());

  // 3. Delete binaries from disk -> remains cleanly blocked without crashing.
  std::error_code ec;
  std::filesystem::remove(bin_v1, ec);
  std::filesystem::remove(bin_v2, ec);
  const auto missing_bins = prismd::EvaluateLaunchPolicy(prof, store, relays);
  PRISM_REQUIRE(!missing_bins.launch_allowed);
  PRISM_REQUIRE(!missing_bins.verified_engine_present);
  PRISM_REQUIRE(missing_bins.proxy_relay_active);
  PRISM_REQUIRE(missing_bins.blockers.size() == 1);

  // 4. Adversarial ProfileRecord with unknown / empty engine_flavor is blocked.
  prismd::ProfileRecord rogue_profile;
  rogue_profile.id = "prof-rogue0000001";
  rogue_profile.name = "Rogue";
  rogue_profile.anchor_id = "anchor-rogue";
  rogue_profile.engine_flavor = "webkit-rogue";

  const auto rogue_res =
      prismd::EvaluateLaunchPolicy(rogue_profile, store, relays);
  PRISM_REQUIRE(!rogue_res.launch_allowed);
  PRISM_REQUIRE(!rogue_res.verified_engine_present);
  PRISM_REQUIRE(!rogue_res.proxy_relay_active);
  PRISM_REQUIRE(rogue_res.blockers.size() == 1);
  PRISM_REQUIRE(rogue_res.blockers[0].find("webkit-rogue") !=
                std::string::npos);
  PRISM_REQUIRE(rogue_res.warnings.size() == 1);

  rogue_profile.engine_flavor.clear();
  const auto empty_flavor_res =
      prismd::EvaluateLaunchPolicy(rogue_profile, store, relays);
  PRISM_REQUIRE(!empty_flavor_res.launch_allowed);
  PRISM_REQUIRE(!empty_flavor_res.verified_engine_present);
  PRISM_REQUIRE(empty_flavor_res.blockers.size() == 1);
}

}  // namespace

int main() {
  TestCollisionAuditEmptyFleetAndAllDeleted();
  TestCollisionAuditUniqueAnchorsZeroCollisions();
  TestCollisionAuditDuplicateAnchorsAndNames();
  TestCollisionAuditScoreFloorClampingAndReload();
  TestPolicyEngineFailWithoutEngineOrFlavorMismatch();
  TestPolicyEnginePassWithRelayAndProfileIsolation();
  TestPolicyEngineAdversarialTamperFallbackAndRogueFlavor();
  std::cout << R"({"suite":"prismd_policy_and_collision_edge_cases","status":"PASS"})"
            << '\n';
  return 0;
}
