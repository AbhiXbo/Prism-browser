// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Milestone M3 standalone C++20 error-path tests for crypto_vault, audit_ledger, and rate_limiter.

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

#include "audit_ledger.h"
#include "crypto_vault.h"
#include "rate_limiter.h"

namespace {

void TestCryptoVaultErrorPaths() {
  // 1. Valid encrypt/decrypt roundtrip including empty plaintext
  const auto enc_empty = prismd::EncryptAes256Gcm("", "strong-passphrase-2026");
  assert(enc_empty.has_value());
  const auto dec_empty = prismd::DecryptAes256Gcm(*enc_empty, "strong-passphrase-2026");
  assert(dec_empty.has_value() && dec_empty->empty());

  // 2. Wrong passphrase must fail authentication
  const auto enc = prismd::EncryptAes256Gcm("secret-profile-payload", "correct-passphrase");
  assert(enc.has_value());
  assert(!prismd::DecryptAes256Gcm(*enc, "wrong-passphrase").has_value());

  // 3. Tampered GCM authentication tag must fail
  auto bad_tag = *enc;
  assert(!bad_tag.tag_hex.empty());
  bad_tag.tag_hex[0] = (bad_tag.tag_hex[0] == 'a') ? 'b' : 'a';
  assert(!prismd::DecryptAes256Gcm(bad_tag, "correct-passphrase").has_value());

  // 4. Tampered ciphertext must fail
  auto bad_ct = *enc;
  assert(!bad_ct.ciphertext_hex.empty());
  bad_ct.ciphertext_hex[0] = (bad_ct.ciphertext_hex[0] == '0') ? '1' : '0';
  assert(!prismd::DecryptAes256Gcm(bad_ct, "correct-passphrase").has_value());

  // 5. Truncated IV / malformed hex must fail cleanly without throwing
  auto bad_iv = *enc;
  bad_iv.iv_hex = "abcd";
  assert(!prismd::DecryptAes256Gcm(bad_iv, "correct-passphrase").has_value());

  auto non_hex = *enc;
  non_hex.salt_hex = "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz";
  assert(!prismd::DecryptAes256Gcm(non_hex, "correct-passphrase").has_value());

  // 6. Oversized passphrase (> kMaxVaultPassphraseBytes) must be rejected
  const std::string huge_pass(prismd::kMaxVaultPassphraseBytes + 1, 'x');
  assert(!prismd::EncryptAes256Gcm("data", huge_pass).has_value());
}

void TestAuditLedgerTamperDetection() {
  namespace fs = std::filesystem;
  const fs::path tmp_dir = fs::temp_directory_path() / "prismd_m3_audit_ledger_test";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir, ec);

  {
    prismd::AuditLedger ledger(tmp_dir);
    assert(ledger.VerifyChain());
    const auto e1 = ledger.Append("profile.create", "id=m3_prof_1");
    const auto e2 = ledger.Append("vault.encrypt", "scope=m3_test");
    assert(e1.seq == 1);
    assert(e2.seq == 2);
    assert(e2.prev_hash == e1.hash);
    assert(ledger.VerifyChain());
    assert(ledger.Tail(10).size() == 2);
  }

  // Tamper the persisted ledger file and verify reload detects broken chain
  const fs::path log_file = tmp_dir / "audit.jsonl";
  if (fs::exists(log_file)) {
    std::ifstream in(log_file);
    std::string content((std::istreambuf_iterator<char>(in)),
                        std::istreambuf_iterator<char>());
    const auto pos = content.find("m3_prof_1");
    assert(pos != std::string::npos);
    content.replace(pos, 9, "TAMPERED!");
    std::ofstream out(log_file, std::ios::trunc);
    out << content;
    out.flush();

    prismd::AuditLedger reloaded(tmp_dir);
    assert(!reloaded.VerifyChain());
  }

  fs::remove_all(tmp_dir, ec);
}

void TestRateLimiterErrorPaths() {
  prismd::LoopbackRateLimiter rl(/*max_per_window=*/3, /*window_ms=*/1000);
  assert(rl.Allow("client-a", 1000));
  assert(rl.Allow("client-a", 1100));
  assert(rl.Allow("client-a", 1200));
  // 4th request in same window must be denied
  assert(!rl.Allow("client-a", 1300));
  // Independent client must still be allowed
  assert(rl.Allow("client-b", 1300));
  // After window expires, client-a is allowed again
  assert(rl.Allow("client-a", 2500));

  // NaN / Infinity timestamp sanitization must not crash or overflow
  const double nan_val = std::numeric_limits<double>::quiet_NaN();
  const double inf_val = std::numeric_limits<double>::infinity();
  assert(prismd::LoopbackRateLimiter::SanitizeTimestampMs(nan_val) >= 0);
  assert(prismd::LoopbackRateLimiter::SanitizeTimestampMs(inf_val) >= 0);
  assert(prismd::LoopbackRateLimiter::SanitizeTokenCount(-5.0) == 0);
  assert(prismd::LoopbackRateLimiter::SanitizeTokenCount(nan_val) == 0);

  // Oversized bucket key must be safely truncated/normalized without crashing
  const std::string huge_key(1024, 'k');
  assert(rl.Allow(huge_key, 3000));
}

}  // namespace

int main() {
  TestCryptoVaultErrorPaths();
  TestAuditLedgerTamperDetection();
  TestRateLimiterErrorPaths();
  std::cout << "PRISMD_M3_CORE_ERROR_PATHS_PASS\n";
  return 0;
}
