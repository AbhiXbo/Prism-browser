// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (CryptoVault, AuditLedger, CollisionAudit)

#include "../src/audit/audit_ledger.h"
#include "../src/profiles/collision_audit.h"
#include "../src/vault/crypto_vault.h"
#include "../src/profiles/profile_store.h"

#include <unistd.h>

#include <atomic>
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

void TestCryptoVault() {
  constexpr std::string_view kPlaintext =
      "prism-browser-vault-secret-payload-2026";
  constexpr std::string_view kPassphrase = "correct-horse-battery-staple-!@#";

  const auto envelope = prismd::EncryptAes256Gcm(kPlaintext, kPassphrase);
  PRISM_REQUIRE(envelope.has_value());
  PRISM_REQUIRE(!envelope->salt_hex.empty());
  PRISM_REQUIRE(!envelope->iv_hex.empty());
  PRISM_REQUIRE(!envelope->tag_hex.empty());
  PRISM_REQUIRE(!envelope->ciphertext_hex.empty());

  // 1. Round-trip decryption succeeds with the original passphrase.
  const auto decrypted = prismd::DecryptAes256Gcm(*envelope, kPassphrase);
  PRISM_REQUIRE(decrypted.has_value());
  PRISM_REQUIRE(*decrypted == kPlaintext);

  // 2. Wrong passphrase fails authentication and returns std::nullopt.
  const auto wrong_pass =
      prismd::DecryptAes256Gcm(*envelope, "wrong-passphrase-value");
  PRISM_REQUIRE(!wrong_pass.has_value());

  // 3. Authentication tag tamper fails decryption and returns std::nullopt.
  prismd::EncryptedEnvelope tampered = *envelope;
  tampered.tag_hex[0] = (tampered.tag_hex[0] == '0') ? '1' : '0';
  const auto tampered_result = prismd::DecryptAes256Gcm(tampered, kPassphrase);
  PRISM_REQUIRE(!tampered_result.has_value());
}

void TestAuditLedger() {
  ScopedTempDir tmp("prismd_audit_test");
  prismd::AuditLedger ledger(tmp.path());

  PRISM_REQUIRE(ledger.VerifyChain());

  const auto e1 = ledger.Append("profile.create", "id=prof-1");
  const auto e2 = ledger.Append("policy.check", "allow=true");
  const auto e3 = ledger.Append("session.launch", "engine=chromium");

  PRISM_REQUIRE(e1.seq == 1);
  PRISM_REQUIRE(e1.prev_hash == "GENESIS");
  PRISM_REQUIRE(!e1.hash.empty());

  PRISM_REQUIRE(e2.seq == 2);
  PRISM_REQUIRE(e2.prev_hash == e1.hash);
  PRISM_REQUIRE(!e2.hash.empty());

  PRISM_REQUIRE(e3.seq == 3);
  PRISM_REQUIRE(e3.prev_hash == e2.hash);
  PRISM_REQUIRE(!e3.hash.empty());

  PRISM_REQUIRE(ledger.VerifyChain());
  PRISM_REQUIRE(ledger.Tail(10).size() == 3);

  // Fresh reload from disk verifies cleanly.
  {
    prismd::AuditLedger reloaded(tmp.path());
    PRISM_REQUIRE(reloaded.VerifyChain());
    PRISM_REQUIRE(reloaded.Tail(10).size() == 3);
  }

  // Tamper with the on-disk audit log file and confirm detection.
  const std::filesystem::path log_path = tmp.path() / "audit_ledger.log";
  std::string content;
  {
    std::ifstream in(log_path, std::ios::in | std::ios::binary);
    PRISM_REQUIRE(in.is_open());
    std::ostringstream buf;
    buf << in.rdbuf();
    content = buf.str();
  }

  const std::size_t pos = content.find("allow=true");
  PRISM_REQUIRE(pos != std::string::npos);
  content.replace(pos, 10, "allow=evil");

  {
    std::ofstream out(log_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    PRISM_REQUIRE(out.is_open());
    out << content;
    out.flush();
    PRISM_REQUIRE(out.good());
  }

  PRISM_REQUIRE(!ledger.VerifyChain());

  prismd::AuditLedger tampered_reload(tmp.path());
  PRISM_REQUIRE(!tampered_reload.VerifyChain());
}

void TestCollisionAudit() {
  ScopedTempDir tmp("prismd_collision_test");
  prismd::ProfileStore store(tmp.path());

  const auto p1 = store.CreateProfile("Work", "anchor-001", "chromium");
  const auto p2 = store.CreateProfile("Personal", "anchor-002", "gecko");
  PRISM_REQUIRE(!p1.id.empty());
  PRISM_REQUIRE(!p2.id.empty());

  // Baseline: no duplicates, full uniqueness score.
  const auto clean_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(clean_report.total_profiles == 2);
  PRISM_REQUIRE(clean_report.duplicate_names == 0);
  PRISM_REQUIRE(clean_report.duplicate_anchors == 0);
  PRISM_REQUIRE(clean_report.uniqueness_score == 100);
  PRISM_REQUIRE(clean_report.findings.empty());

  // Introduce 1 duplicate name (-15) and 1 duplicate anchor (-10).
  const auto p3 = store.CreateProfile("Work", "anchor-003", "chromium");
  const auto p4 = store.CreateProfile("Research", "anchor-001", "gecko");
  PRISM_REQUIRE(!p3.id.empty());
  PRISM_REQUIRE(!p4.id.empty());

  const auto dup_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(dup_report.total_profiles == 4);
  PRISM_REQUIRE(dup_report.duplicate_names == 1);
  PRISM_REQUIRE(dup_report.duplicate_anchors == 1);
  PRISM_REQUIRE(dup_report.uniqueness_score == 75);
  PRISM_REQUIRE(dup_report.findings.size() == 2);

  // Deleting a duplicate-name profile restores the name penalty.
  PRISM_REQUIRE(store.DeleteProfile(p3.id));
  const auto post_delete_report = prismd::AuditProfileCollisions(store);
  PRISM_REQUIRE(post_delete_report.total_profiles == 3);
  PRISM_REQUIRE(post_delete_report.duplicate_names == 0);
  PRISM_REQUIRE(post_delete_report.duplicate_anchors == 1);
  PRISM_REQUIRE(post_delete_report.uniqueness_score == 90);
  PRISM_REQUIRE(post_delete_report.findings.size() == 1);
}

}  // namespace

int main() {
  TestCryptoVault();
  TestAuditLedger();
  TestCollisionAudit();
  std::cout << R"({"suite":"prismd_cpp20_units","status":"PASS"})" << '\n';
  return 0;
}
