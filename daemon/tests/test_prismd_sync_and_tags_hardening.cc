// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Tests for SyncBundle and ProfileMetaStore Hardening

#include "crypto_vault.h"
#include "profile_store.h"
#include "profile_tags.h"
#include "sync_bundle.h"

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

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
  explicit ScopedTempDir(std::string_view suffix) {
    static std::atomic<uint64_t> counter{0};
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream name;
    name << "prismd_sync_tags_hardening_" << suffix << '_'
         << static_cast<long long>(::getpid()) << '_' << now << '_' << seq;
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

char FlipHexChar(char c) {
  return (c == '0') ? '1' : '0';
}

std::vector<std::string> TraversalAndUnsafeIds() {
  return {
      "",
      " ",
      "   ",
      ".",
      "..",
      "../etc",
      "..\\etc",
      "prof..01",
      "a/b",
      "a\\b",
      "/etc/passwd",
      "prof\r\n01",
      "prof\r01",
      "prof\n01",
      "prof\t01",
      std::string("prof\x01" "01", 7),
      std::string("prof\x1f" "01", 7),
      std::string("prof\x7f" "01", 7),
      std::string("prof\0" "01", 7),
      std::string("\0", 1),
  };
}

void TestSyncBundleValidRoundTrip() {
  const std::string kPassphrase = "prismd-sync-hardening-passphrase-2026!";

  ScopedTempDir src_dir("sync_src");
  ScopedTempDir dst_dir("sync_dst");
  prismd::ProfileStore src_store(src_dir.path());
  prismd::ProfileStore dst_store(dst_dir.path());

  src_store.CreateProfile("Alpha Ops", "windows-11-rtx3060", "chromium");
  src_store.CreateProfile("Beta Research", "macos-15-m3", "gecko");
  const auto removed =
      src_store.CreateProfile("Deleted Temp", "linux-x64-01", "chromium");
  PRISM_REQUIRE(src_store.DeleteProfile(removed.id));

  const prismd::SyncExportResult exported =
      prismd::ExportEncryptedProfiles(src_store, kPassphrase);
  PRISM_REQUIRE(exported.ok);
  PRISM_REQUIRE(exported.error.empty());
  PRISM_REQUIRE(exported.profile_count == 2);
  PRISM_REQUIRE(!exported.envelope.salt_hex.empty());
  PRISM_REQUIRE(!exported.envelope.iv_hex.empty());
  PRISM_REQUIRE(!exported.envelope.tag_hex.empty());
  PRISM_REQUIRE(!exported.envelope.ciphertext_hex.empty());

  const prismd::SyncImportResult imported = prismd::ImportEncryptedProfiles(
      dst_store, exported.envelope, kPassphrase);
  PRISM_REQUIRE(imported.ok);
  PRISM_REQUIRE(imported.error.empty());
  PRISM_REQUIRE(imported.imported_count == 2);

  const auto profiles = dst_store.ListProfiles();
  PRISM_REQUIRE(profiles.size() == 2);
  PRISM_REQUIRE(profiles[0].name == "Alpha Ops");
  PRISM_REQUIRE(profiles[0].anchor_id == "windows-11-rtx3060");
  PRISM_REQUIRE(profiles[0].engine_flavor == "chromium");
  PRISM_REQUIRE(profiles[1].name == "Beta Research");
  PRISM_REQUIRE(profiles[1].anchor_id == "macos-15-m3");
  PRISM_REQUIRE(profiles[1].engine_flavor == "gecko");

  // Empty store round-trip succeeds with 0 profiles.
  ScopedTempDir empty_src_dir("sync_empty_src");
  ScopedTempDir empty_dst_dir("sync_empty_dst");
  prismd::ProfileStore empty_src(empty_src_dir.path());
  prismd::ProfileStore empty_dst(empty_dst_dir.path());
  const auto empty_exp =
      prismd::ExportEncryptedProfiles(empty_src, kPassphrase);
  PRISM_REQUIRE(empty_exp.ok);
  PRISM_REQUIRE(empty_exp.profile_count == 0);
  const auto empty_imp = prismd::ImportEncryptedProfiles(
      empty_dst, empty_exp.envelope, kPassphrase);
  PRISM_REQUIRE(empty_imp.ok);
  PRISM_REQUIRE(empty_imp.imported_count == 0);
  PRISM_REQUIRE(empty_dst.ListProfiles().empty());
}

void TestSyncBundleEmptyAndCorruptedRejection() {
  const std::string kPassphrase = "prismd-sync-corrupt-passphrase-2026!";

  ScopedTempDir src_dir("sync_corrupt_src");
  ScopedTempDir dst_dir("sync_corrupt_dst");
  prismd::ProfileStore src_store(src_dir.path());
  prismd::ProfileStore dst_store(dst_dir.path());

  src_store.CreateProfile("Primary", "anchor-win11", "chromium");
  const auto exported = prismd::ExportEncryptedProfiles(src_store, kPassphrase);
  PRISM_REQUIRE(exported.ok);

  // Empty passphrase rejected on export and import.
  PRISM_REQUIRE(!prismd::ExportEncryptedProfiles(src_store, "").ok);
  PRISM_REQUIRE(
      !prismd::ImportEncryptedProfiles(dst_store, exported.envelope, "").ok);

  // Empty envelope and missing required envelope fields rejected.
  {
    const auto res = prismd::ImportEncryptedProfiles(
        dst_store, prismd::EncryptedEnvelope{}, kPassphrase);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(!res.error.empty());
    PRISM_REQUIRE(res.imported_count == 0);

    prismd::EncryptedEnvelope no_salt = exported.envelope;
    no_salt.salt_hex.clear();
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, no_salt, kPassphrase).ok);

    prismd::EncryptedEnvelope no_iv = exported.envelope;
    no_iv.iv_hex.clear();
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, no_iv, kPassphrase).ok);

    prismd::EncryptedEnvelope no_tag = exported.envelope;
    no_tag.tag_hex.clear();
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, no_tag, kPassphrase).ok);
  }

  // Corrupted envelopes: oversized metadata, odd hex, non-hex, tampered
  // ciphertext/tag/IV/salt, and wrong passphrase.
  {
    prismd::EncryptedEnvelope oversized_salt = exported.envelope;
    oversized_salt.salt_hex = std::string(66, 'a');
    PRISM_REQUIRE(!prismd::ImportEncryptedProfiles(dst_store, oversized_salt,
                                                   kPassphrase)
                       .ok);

    prismd::EncryptedEnvelope odd_ct = exported.envelope;
    odd_ct.ciphertext_hex.pop_back();
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, odd_ct, kPassphrase).ok);

    prismd::EncryptedEnvelope non_hex_ct = exported.envelope;
    non_hex_ct.ciphertext_hex[0] = 'z';
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, non_hex_ct, kPassphrase)
             .ok);

    prismd::EncryptedEnvelope tampered_ct = exported.envelope;
    tampered_ct.ciphertext_hex[0] = FlipHexChar(tampered_ct.ciphertext_hex[0]);
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, tampered_ct, kPassphrase)
             .ok);

    prismd::EncryptedEnvelope tampered_tag = exported.envelope;
    tampered_tag.tag_hex[0] = FlipHexChar(tampered_tag.tag_hex[0]);
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, tampered_tag, kPassphrase)
             .ok);

    prismd::EncryptedEnvelope tampered_iv = exported.envelope;
    tampered_iv.iv_hex[0] = FlipHexChar(tampered_iv.iv_hex[0]);
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, tampered_iv, kPassphrase)
             .ok);

    prismd::EncryptedEnvelope tampered_salt = exported.envelope;
    tampered_salt.salt_hex[0] = FlipHexChar(tampered_salt.salt_hex[0]);
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(dst_store, tampered_salt, kPassphrase)
             .ok);

    PRISM_REQUIRE(!prismd::ImportEncryptedProfiles(dst_store, exported.envelope,
                                                   "wrong-passphrase")
                       .ok);
  }

  // Corrupted decrypted payloads (syntax errors, invalid engine, control chars)
  // must fail atomically with zero partial commits.
  const std::vector<std::string> corrupted_payloads = {
      "no-delimiters-at-all\n",
      "only-one-pipe|anchor-01\n",
      "too|many|pipes|chromium\n",
      "|anchor-01|chromium\n",
      "ValidName||chromium\n",
      "ValidName|anchor-01|webkit\n",
      "ValidName|anchor-01|\n",
      "Bad\tTab|anchor-01|chromium\n",
      std::string("Bad\x1f" "Ctrl|anchor-01|chromium\n", 28),
      std::string("Bad\x7f" "Del|anchor-01|chromium\n", 27),
      std::string("Bad\0Nul|anchor-01|chromium\n", 27),
      "GoodFirst|anchor-ok|gecko\nCorruptedSecond|anchor-bad\n",
  };

  for (const auto& payload : corrupted_payloads) {
    const auto crafted = prismd::EncryptAes256Gcm(payload, kPassphrase);
    PRISM_REQUIRE(crafted.has_value());
    const auto res =
        prismd::ImportEncryptedProfiles(dst_store, *crafted, kPassphrase);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(!res.error.empty());
    PRISM_REQUIRE(res.imported_count == 0);
    PRISM_REQUIRE(dst_store.ListProfiles().empty());
  }
}

void TestSyncBundleTraversalRejection() {
  const std::string kPassphrase = "prismd-sync-traversal-passphrase-2026!";

  ScopedTempDir dst_dir("sync_traversal_dst");
  prismd::ProfileStore dst_store(dst_dir.path());

  const std::vector<std::string> traversal_payloads = {
      // Traversal in profile name
      ".|anchor-01|chromium\n",
      "..|anchor-01|chromium\n",
      "../etc/passwd|anchor-01|chromium\n",
      "..\\windows\\system32|anchor-01|gecko\n",
      "prof..escape|anchor-01|chromium\n",
      // Traversal and path separators in anchor_id
      "ValidName|.|chromium\n",
      "ValidName|..|chromium\n",
      "ValidName|../etc|chromium\n",
      "ValidName|..\\etc|gecko\n",
      "ValidName|anchor..01|chromium\n",
      "ValidName|a/b|chromium\n",
      "ValidName|a\\b|gecko\n",
      "ValidName|/etc/passwd|chromium\n",
      // Atomic rejection: valid first record followed by traversal second record
      "GoodProfile|anchor-ok|chromium\nValidName|../escape|gecko\n",
      "GoodProfile|anchor-ok|gecko\n../escape|anchor-ok|chromium\n",
  };

  for (const auto& payload : traversal_payloads) {
    const auto crafted = prismd::EncryptAes256Gcm(payload, kPassphrase);
    PRISM_REQUIRE(crafted.has_value());
    const auto res =
        prismd::ImportEncryptedProfiles(dst_store, *crafted, kPassphrase);
    PRISM_REQUIRE(!res.ok);
    PRISM_REQUIRE(!res.error.empty());
    PRISM_REQUIRE(res.imported_count == 0);
    PRISM_REQUIRE(dst_store.ListProfiles().empty());
  }
}

void TestProfileTagsValidationHelpers() {
  // Valid profile IDs.
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidProfileId("prof-01"));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidProfileId("user_alpha"));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidProfileId("profile.v1"));

  // Traversal, separator, whitespace-only, and control-char profile IDs.
  for (const auto& bad_id : TraversalAndUnsafeIds()) {
    PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidProfileId(bad_id));
  }

  // Valid tags including exact 64-byte boundary and padded valid tags.
  const std::string exact_64(prismd::ProfileMetaStore::kMaxTagBytes, 'a');
  const std::string over_64(prismd::ProfileMetaStore::kMaxTagBytes + 1, 'a');
  const std::string way_over_64(128, 'z');

  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag("prod"));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag("tier-1_us"));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag("  trimmed  "));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag(exact_64));
  PRISM_REQUIRE(prismd::ProfileMetaStore::IsValidTag("  " + exact_64 + "  "));

  // Empty, whitespace-only, oversized (>64B), comma, and control-char tags.
  const std::vector<std::string> invalid_tags = {
      "",
      " ",
      "     ",
      over_64,
      "  " + over_64 + "  ",
      way_over_64,
      "a,b",
      "tag\ttab",
      "tag\nnewline",
      "tag\rcarriage",
      "tag\r\ncrlf",
      std::string("tag\x01" "soh", 7),
      std::string("tag\x1f" "us", 6),
      std::string("tag\x7f" "del", 7),
      std::string("tag\0nul", 7),
      std::string("\0", 1),
  };

  for (const auto& bad_tag : invalid_tags) {
    PRISM_REQUIRE(!prismd::ProfileMetaStore::IsValidTag(bad_tag));
  }
}

void TestProfileTagsCrudAndHardening() {
  ScopedTempDir dir("profile_tags");
  prismd::ProfileMetaStore store(dir.path());

  const std::string exact_64(prismd::ProfileMetaStore::kMaxTagBytes, 'x');
  const std::string over_64(prismd::ProfileMetaStore::kMaxTagBytes + 1, 'y');

  // 1. Valid CRUD: Create, Read, Update, and non-existent lookup.
  PRISM_REQUIRE(!store.GetMeta("prof-missing").has_value());

  const prismd::ProfileMeta created =
      store.SetMeta("prof-01", "Ops", "prod, us-east , " + exact_64,
                    "Primary operator profile");
  PRISM_REQUIRE(created.profile_id == "prof-01");
  PRISM_REQUIRE(created.group_name == "Ops");
  PRISM_REQUIRE(created.tags_csv == "prod,us-east," + exact_64);
  PRISM_REQUIRE(created.notes == "Primary operator profile");

  const auto fetched = store.GetMeta("prof-01");
  PRISM_REQUIRE(fetched.has_value());
  PRISM_REQUIRE(fetched->profile_id == "prof-01");
  PRISM_REQUIRE(fetched->group_name == "Ops");
  PRISM_REQUIRE(fetched->tags_csv == "prod,us-east," + exact_64);
  PRISM_REQUIRE(fetched->notes == "Primary operator profile");

  // Update existing profile metadata and add a second profile.
  const prismd::ProfileMeta updated =
      store.SetMeta("prof-01", "Ops-Tier2", "staging,canary", "Rotated notes");
  PRISM_REQUIRE(updated.group_name == "Ops-Tier2");
  PRISM_REQUIRE(updated.tags_csv == "staging,canary");
  PRISM_REQUIRE(updated.notes == "Rotated notes");

  const prismd::ProfileMeta second =
      store.SetMeta("prof-02", "Research", "gecko", "Lab profile");
  PRISM_REQUIRE(second.profile_id == "prof-02");

  // 2. Sanitization of mixed valid + invalid tags (empty, whitespace, >64B,
  //    control chars) via SetMeta.
  std::string mixed_tags = ", ,   ,good-one,";
  mixed_tags += over_64;
  mixed_tags += ",bad\ttab,bad\nline,bad\rcr,";
  mixed_tags += std::string("bad\x1f" "ctrl", 8);
  mixed_tags += ",";
  mixed_tags += std::string("bad\x7f" "del", 7);
  mixed_tags += ",";
  mixed_tags += std::string("bad\0nul", 7);
  mixed_tags += ",  good-two  ,";
  mixed_tags += exact_64;

  const prismd::ProfileMeta sanitized =
      store.SetMeta("prof-03", "QA", mixed_tags, "Mixed tag test");
  PRISM_REQUIRE(sanitized.profile_id == "prof-03");
  PRISM_REQUIRE(sanitized.tags_csv == "good-one,good-two," + exact_64);

  // All-invalid tag list collapses cleanly to empty tags_csv.
  const prismd::ProfileMeta cleared = store.SetMeta(
      "prof-04", "EmptyTags",
      " ,  ," + over_64 + ",bad\tctrl," + std::string("bad\0nul", 7), "Notes");
  PRISM_REQUIRE(cleared.profile_id == "prof-04");
  PRISM_REQUIRE(cleared.tags_csv.empty());

  // 3. Traversal and unsafe profile IDs rejected on SetMeta and GetMeta.
  for (const auto& bad_id : TraversalAndUnsafeIds()) {
    const prismd::ProfileMeta rejected =
        store.SetMeta(bad_id, "EvilGroup", "evil-tag", "Evil notes");
    PRISM_REQUIRE(rejected.profile_id.empty());
    PRISM_REQUIRE(rejected.group_name.empty());
    PRISM_REQUIRE(rejected.tags_csv.empty());
    PRISM_REQUIRE(rejected.notes.empty());
    PRISM_REQUIRE(!store.GetMeta(bad_id).has_value());
  }

  // 4. Persistence and reload hardening: inject traversal IDs and invalid tags
  //    directly into profile_meta.db and verify reload skips unsafe IDs and
  //    sanitizes tags while preserving valid records.
  const std::filesystem::path db_path = dir.path() / "profile_meta.db";
  {
    std::ofstream out(db_path, std::ios::out | std::ios::app | std::ios::binary);
    PRISM_REQUIRE(out.is_open());
    out << "../evil\tBadGroup\tbad-tag\tBadNote\n";
    out << "a/b\tSlashGroup\tslash-tag\tSlashNote\n";
    out << "prof-05\tReloaded\t ,ok-tag," << over_64
        << ",bad\\tctrl,ok-two\tReloadedNote\n";
    PRISM_REQUIRE(out.good());
  }

  prismd::ProfileMetaStore reloaded(dir.path());
  PRISM_REQUIRE(!reloaded.GetMeta("../evil").has_value());
  PRISM_REQUIRE(!reloaded.GetMeta("a/b").has_value());

  const auto r1 = reloaded.GetMeta("prof-01");
  PRISM_REQUIRE(r1.has_value());
  PRISM_REQUIRE(r1->group_name == "Ops-Tier2");
  PRISM_REQUIRE(r1->tags_csv == "staging,canary");
  PRISM_REQUIRE(r1->notes == "Rotated notes");

  const auto r2 = reloaded.GetMeta("prof-02");
  PRISM_REQUIRE(r2.has_value());
  PRISM_REQUIRE(r2->tags_csv == "gecko");

  const auto r3 = reloaded.GetMeta("prof-03");
  PRISM_REQUIRE(r3.has_value());
  PRISM_REQUIRE(r3->tags_csv == "good-one,good-two," + exact_64);

  const auto r5 = reloaded.GetMeta("prof-05");
  PRISM_REQUIRE(r5.has_value());
  PRISM_REQUIRE(r5->group_name == "Reloaded");
  PRISM_REQUIRE(r5->tags_csv == "ok-tag,ok-two");
  PRISM_REQUIRE(r5->notes == "ReloadedNote");
}

}  // namespace

int main() {
  TestSyncBundleValidRoundTrip();
  TestSyncBundleEmptyAndCorruptedRejection();
  TestSyncBundleTraversalRejection();
  TestProfileTagsValidationHelpers();
  TestProfileTagsCrudAndHardening();

  std::cout << "{\"suite\":\"prismd_sync_and_tags_hardening\","
               "\"status\":\"PASS\"}\n";
  return 0;
}
