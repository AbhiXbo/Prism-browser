// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (SnapshotStore, RFC 6238 TOTP, Profile Cloning)

#include "../src/profiles/profile_ops.h"
#include "../src/profiles/profile_snapshot.h"
#include "../src/profiles/profile_store.h"
#include "../src/vault/totp_rfc6238.h"

#include <unistd.h>

#include <atomic>
#include <cctype>
#include <chrono>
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

void TestSnapshotStore() {
  ScopedTempDir tmp("prismd_snapshot_test");
  prismd::ProfileStore profile_store(tmp.path());
  prismd::SnapshotStore snapshot_store(tmp.path());

  const auto profile =
      profile_store.CreateProfile("Work Profile", "anchor-snap-001", "chromium");
  PRISM_REQUIRE(!profile.id.empty());

  // 1. Create snapshot.
  const auto created =
      snapshot_store.CreateSnapshot(profile, "pre-upgrade-checkpoint");
  PRISM_REQUIRE(created.has_value());
  PRISM_REQUIRE(!created->snapshot_id.empty());
  PRISM_REQUIRE(created->profile_id == profile.id);
  PRISM_REQUIRE(created->label == "pre-upgrade-checkpoint");
  PRISM_REQUIRE(!created->created_at.empty());
  PRISM_REQUIRE(created->sha256.size() == 64);

  // 2. List snapshots for the profile.
  const auto listed = snapshot_store.ListSnapshots(profile.id);
  PRISM_REQUIRE(listed.size() == 1);
  PRISM_REQUIRE(listed[0].snapshot_id == created->snapshot_id);
  PRISM_REQUIRE(listed[0].profile_id == profile.id);
  PRISM_REQUIRE(listed[0].label == "pre-upgrade-checkpoint");
  PRISM_REQUIRE(listed[0].sha256 == created->sha256);

  // 3. Verify intact snapshot returns true.
  PRISM_REQUIRE(snapshot_store.VerifySnapshot(profile.id, created->snapshot_id));

  // 4. Tamper with the snapshot file on disk and confirm VerifySnapshot returns false.
  const std::filesystem::path snap_path =
      tmp.path() / "snapshots" / profile.id / (created->snapshot_id + ".json");
  std::string content;
  {
    std::ifstream in(snap_path, std::ios::in | std::ios::binary);
    PRISM_REQUIRE(in.is_open());
    std::ostringstream buf;
    buf << in.rdbuf();
    content = buf.str();
  }

  const std::string target = "pre-upgrade-checkpoint";
  const std::size_t pos = content.find(target);
  PRISM_REQUIRE(pos != std::string::npos);
  content.replace(pos, target.size(), "tampered-checkpoint-xx");

  {
    std::ofstream out(snap_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    PRISM_REQUIRE(out.is_open());
    out << content;
    out.flush();
    PRISM_REQUIRE(out.good());
  }

  PRISM_REQUIRE(!snapshot_store.VerifySnapshot(profile.id, created->snapshot_id));
}

void TestTotpRfc6238() {
  constexpr const char* kRfc6238Sha1Secret =
      "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ";

  // 1. RFC 6238 Appendix B SHA-1 test vector at T=59 (8 digits -> "94287082").
  const auto rfc_vec =
      prismd::GenerateTotpRfc6238(kRfc6238Sha1Secret, 59, 30, 8);
  PRISM_REQUIRE(rfc_vec.ok);
  PRISM_REQUIRE(rfc_vec.code == "94287082");
  PRISM_REQUIRE(rfc_vec.remaining_seconds == 1);
  PRISM_REQUIRE(rfc_vec.error.empty());

  // 2. Standard 6-digit TOTP code (deterministic and current-time calls).
  const auto six_digit =
      prismd::GenerateTotpRfc6238(kRfc6238Sha1Secret, 59, 30, 6);
  PRISM_REQUIRE(six_digit.ok);
  PRISM_REQUIRE(six_digit.code.size() == 6);
  PRISM_REQUIRE(six_digit.code == "287082");
  PRISM_REQUIRE(six_digit.remaining_seconds == 1);

  const auto live_six_digit = prismd::GenerateTotpRfc6238(kRfc6238Sha1Secret);
  PRISM_REQUIRE(live_six_digit.ok);
  PRISM_REQUIRE(live_six_digit.code.size() == 6);
  for (unsigned char c : live_six_digit.code) {
    PRISM_REQUIRE(std::isdigit(c) != 0);
  }
  PRISM_REQUIRE(live_six_digit.remaining_seconds >= 1 &&
                live_six_digit.remaining_seconds <= 30);

  // 3. Invalid Base32 secret rejection.
  const auto bad_chars = prismd::GenerateTotpRfc6238("INVALID!BASE32#0189", 59);
  PRISM_REQUIRE(!bad_chars.ok);
  PRISM_REQUIRE(bad_chars.code.empty());
  PRISM_REQUIRE(!bad_chars.error.empty());

  const auto empty_secret = prismd::GenerateTotpRfc6238("", 59);
  PRISM_REQUIRE(!empty_secret.ok);
  PRISM_REQUIRE(empty_secret.code.empty());
  PRISM_REQUIRE(!empty_secret.error.empty());
}

void TestCloneProfileRecord() {
  ScopedTempDir tmp("prismd_clone_test");
  prismd::ProfileStore store(tmp.path());

  const auto source =
      store.CreateProfile("Research", "anchor-iso-042", "gecko");
  PRISM_REQUIRE(!source.id.empty());

  // Default clone name appends " (Clone)" and preserves anchor_id & engine_flavor.
  const auto cloned_default = prismd::CloneProfileRecord(store, source.id);
  PRISM_REQUIRE(cloned_default.has_value());
  PRISM_REQUIRE(!cloned_default->id.empty());
  PRISM_REQUIRE(cloned_default->id != source.id);
  PRISM_REQUIRE(cloned_default->name == "Research (Clone)");
  PRISM_REQUIRE(cloned_default->anchor_id == source.anchor_id);
  PRISM_REQUIRE(cloned_default->engine_flavor == source.engine_flavor);
  PRISM_REQUIRE(store.GetProfile(cloned_default->id).has_value());

  // Explicit clone name gets a distinct new ID with identical anchor_id & engine_flavor.
  const auto cloned_named =
      prismd::CloneProfileRecord(store, source.id, "Research Staging");
  PRISM_REQUIRE(cloned_named.has_value());
  PRISM_REQUIRE(!cloned_named->id.empty());
  PRISM_REQUIRE(cloned_named->id != source.id);
  PRISM_REQUIRE(cloned_named->id != cloned_default->id);
  PRISM_REQUIRE(cloned_named->name == "Research Staging");
  PRISM_REQUIRE(cloned_named->anchor_id == source.anchor_id);
  PRISM_REQUIRE(cloned_named->engine_flavor == source.engine_flavor);

  // Unknown source ID returns std::nullopt.
  const auto missing = prismd::CloneProfileRecord(store, "nonexistent-profile");
  PRISM_REQUIRE(!missing.has_value());
}

}  // namespace

int main() {
  TestSnapshotStore();
  TestTotpRfc6238();
  TestCloneProfileRecord();
  std::cout << R"({"suite":"prismd_snapshots_and_totp","status":"PASS"})"
            << '\n';
  return 0;
}
