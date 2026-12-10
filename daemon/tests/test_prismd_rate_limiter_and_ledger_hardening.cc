// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Tests for LoopbackRateLimiter and AuditLedger Hardening

#include "audit_ledger.h"
#include "rate_limiter.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_rl_ledger_hardening_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

std::string ReadFileBytes(const std::filesystem::path& file_path) {
  std::ifstream in(file_path, std::ios::in | std::ios::binary);
  PRISM_REQUIRE(in.is_open());
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

void WriteFileBytes(const std::filesystem::path& file_path,
                    const std::string& data) {
  std::ofstream out(file_path,
                    std::ios::out | std::ios::binary | std::ios::trunc);
  PRISM_REQUIRE(out.is_open());
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
  PRISM_REQUIRE(out.good());
}

void TestRateLimiterParameterClamping() {
  // Default constructor parameters.
  prismd::LoopbackRateLimiter default_limiter;
  PRISM_REQUIRE(default_limiter.max_per_window() == 200);
  PRISM_REQUIRE(default_limiter.window_ms() == 1000);
  PRISM_REQUIRE(default_limiter.TrackedClientCount() == 0);

  // Zero and negative parameters clamp cleanly to 1.
  prismd::LoopbackRateLimiter zero_both(0, 0);
  PRISM_REQUIRE(zero_both.max_per_window() == 1);
  PRISM_REQUIRE(zero_both.window_ms() == 1);

  prismd::LoopbackRateLimiter zero_max_neg_window(0, -500);
  PRISM_REQUIRE(zero_max_neg_window.max_per_window() == 1);
  PRISM_REQUIRE(zero_max_neg_window.window_ms() == 1);

  prismd::LoopbackRateLimiter pos_max_neg_window(5, -1);
  PRISM_REQUIRE(pos_max_neg_window.max_per_window() == 5);
  PRISM_REQUIRE(pos_max_neg_window.window_ms() == 1);

  prismd::LoopbackRateLimiter zero_max_pos_window(0, 1000);
  PRISM_REQUIRE(zero_max_pos_window.max_per_window() == 1);
  PRISM_REQUIRE(zero_max_pos_window.window_ms() == 1000);

  // Clamped (1, 1ms) limiter enforces 1 req/ms and recovers at t + 1ms.
  const std::string client = "127.0.0.1:/v1/clamped";
  PRISM_REQUIRE(zero_max_neg_window.Allow(client, 5000));
  PRISM_REQUIRE(!zero_max_neg_window.Allow(client, 5000));
  PRISM_REQUIRE(zero_max_neg_window.Allow(client, 5001));
  PRISM_REQUIRE(!zero_max_neg_window.Allow(client, 5001));
}

void TestRateLimiterNormalAllowAnd429() {
  prismd::LoopbackRateLimiter limiter(3, 1000);
  PRISM_REQUIRE(limiter.max_per_window() == 3);
  PRISM_REQUIRE(limiter.window_ms() == 1000);

  const std::string client_a = "127.0.0.1:/v1/profiles";
  const std::string client_b = "127.0.0.1:/v1/health";

  // Allow first 3 requests within the window.
  PRISM_REQUIRE(limiter.Allow(client_a, 1000));
  PRISM_REQUIRE(limiter.Allow(client_a, 1100));
  PRISM_REQUIRE(limiter.Allow(client_a, 1200));

  // Enforce 429 on subsequent requests until oldest timestamp expires.
  PRISM_REQUIRE(!limiter.Allow(client_a, 1500));
  PRISM_REQUIRE(!limiter.Allow(client_a, 1999));

  // Independent client bucket is unaffected by client_a's 429 state.
  PRISM_REQUIRE(limiter.Allow(client_b, 1500));
  PRISM_REQUIRE(limiter.Allow(client_b, 1501));
  PRISM_REQUIRE(limiter.Allow(client_b, 1502));
  PRISM_REQUIRE(!limiter.Allow(client_b, 1503));

  // At t = 2000, the t = 1000 slot expires (2000 - 1000 >= 1000); 1 slot opens.
  PRISM_REQUIRE(limiter.Allow(client_a, 2000));
  PRISM_REQUIRE(!limiter.Allow(client_a, 2000));

  // At t = 2100, the t = 1100 slot expires; 1 more slot opens.
  PRISM_REQUIRE(limiter.Allow(client_a, 2100));
  PRISM_REQUIRE(!limiter.Allow(client_a, 2100));

  // Reset clears all buckets and allows immediate requests again.
  limiter.Reset();
  PRISM_REQUIRE(limiter.TrackedClientCount() == 0);
  PRISM_REQUIRE(limiter.Allow(client_a, 2100));
}

void TestRateLimiterTrackedClientCountAndBounds() {
  prismd::LoopbackRateLimiter limiter(2, 1000);
  PRISM_REQUIRE(limiter.TrackedClientCount() == 0);

  PRISM_REQUIRE(limiter.Allow("client-1", 10000));
  PRISM_REQUIRE(limiter.TrackedClientCount() == 1);

  // Repeated calls (allowed and denied) for the same key do not increase count.
  PRISM_REQUIRE(limiter.Allow("client-1", 10001));
  PRISM_REQUIRE(!limiter.Allow("client-1", 10002));
  PRISM_REQUIRE(limiter.TrackedClientCount() == 1);

  PRISM_REQUIRE(limiter.Allow("client-2", 10003));
  PRISM_REQUIRE(limiter.TrackedClientCount() == 2);

  limiter.Reset();
  PRISM_REQUIRE(limiter.TrackedClientCount() == 0);

  // Fill up to kMaxTrackedClients and verify bounded capacity under churn.
  constexpr std::size_t kCap = prismd::LoopbackRateLimiter::kMaxTrackedClients;
  for (std::size_t i = 0; i < kCap; ++i) {
    PRISM_REQUIRE(limiter.Allow("c-" + std::to_string(i), 20000));
  }
  PRISM_REQUIRE(limiter.TrackedClientCount() == kCap);

  // Adding new clients within the active window evicts stale buckets to stay bounded.
  for (std::size_t i = 0; i < 32; ++i) {
    PRISM_REQUIRE(limiter.Allow("overflow-" + std::to_string(i), 20100));
    PRISM_REQUIRE(limiter.TrackedClientCount() == kCap);
  }

  // Once the window expires, inserting a new client prunes all expired buckets.
  PRISM_REQUIRE(limiter.Allow("post-expiry-client", 22000));
  PRISM_REQUIRE(limiter.TrackedClientCount() == 1);
}

void TestAuditLedgerInjectionSanitization() {
  ScopedTempDir temp_dir("sanitize");
  prismd::AuditLedger ledger(temp_dir.path);

  const std::string fake_hash(64, 'a');
  std::string raw_event = "profile.create\tadmin\r\ninjected";
  raw_event.push_back('\0');
  raw_event.append("tail");

  std::string raw_detail =
      "id=p1\taction=ok\r\n2\t2026-12-08T00:00:00Z\tfake_event\tfake_detail\t"
      "GENESIS\t" +
      fake_hash;
  raw_detail.push_back('\0');
  raw_detail.append("end");

  const prismd::AuditEntry entry = ledger.Append(raw_event, raw_detail);
  PRISM_REQUIRE(entry.seq == 1);
  PRISM_REQUIRE(entry.prev_hash == "GENESIS");
  PRISM_REQUIRE(entry.hash.size() == 64);

  // Verify no disallowed control characters remain in sanitized fields.
  auto has_control = [](const std::string& s) {
    for (char c : s) {
      if (c == '\t' || c == '\r' || c == '\n' || c == '\0') {
        return true;
      }
    }
    return false;
  };
  PRISM_REQUIRE(!has_control(entry.event));
  PRISM_REQUIRE(!has_control(entry.detail));

  // Verify control bytes were replaced 1-for-1 with spaces.
  PRISM_REQUIRE(entry.event == "profile.create admin  injected tail");
  const std::string expected_detail =
      "id=p1 action=ok  2 2026-12-08T00:00:00Z fake_event fake_detail GENESIS " +
      fake_hash + " end";
  PRISM_REQUIRE(entry.detail == expected_detail);

  // Verify on-disk log has exactly 1 line and 5 tab delimiters (6 columns).
  const std::string raw_file = ReadFileBytes(temp_dir.path / "audit_ledger.log");
  std::size_t newline_count = 0;
  std::size_t tab_count = 0;
  for (char c : raw_file) {
    if (c == '\n') {
      ++newline_count;
    } else if (c == '\t') {
      ++tab_count;
    }
  }
  PRISM_REQUIRE(newline_count == 1);
  PRISM_REQUIRE(tab_count == 5);
  PRISM_REQUIRE(ledger.VerifyChain());

  // Freshly reloaded ledger verifies cleanly with single sanitized entry.
  prismd::AuditLedger reloaded(temp_dir.path);
  PRISM_REQUIRE(reloaded.VerifyChain());
  const auto entries = reloaded.Tail(10);
  PRISM_REQUIRE(entries.size() == 1);
  PRISM_REQUIRE(entries[0].seq == 1);
  PRISM_REQUIRE(entries[0].event == entry.event);
  PRISM_REQUIRE(entries[0].detail == entry.detail);
  PRISM_REQUIRE(entries[0].hash == entry.hash);
}

void TestAuditLedgerPreservesJsonEscapableBytes() {
  ScopedTempDir temp_dir("json_bytes");
  prismd::AuditLedger ledger(temp_dir.path);

  const std::string event_with_specials =
      R"(policy."update"\v1/check<strict>)";
  const std::string detail_with_json_bytes =
      R"({"quote":"\"hello\"","backslash":"C:\\Users\\prism\\vault","slash":"a/b/c","escaped":"\\u003cscript\\u003e","pipe":"k1|k2","utf8":"caf\xc3\xa9"})";

  const prismd::AuditEntry entry =
      ledger.Append(event_with_specials, detail_with_json_bytes);
  PRISM_REQUIRE(entry.seq == 1);
  PRISM_REQUIRE(entry.event == event_with_specials);
  PRISM_REQUIRE(entry.detail == detail_with_json_bytes);
  PRISM_REQUIRE(ledger.VerifyChain());

  // Reload from disk and verify exact byte preservation across persistence.
  prismd::AuditLedger reloaded(temp_dir.path);
  PRISM_REQUIRE(reloaded.VerifyChain());
  const auto entries = reloaded.Tail(5);
  PRISM_REQUIRE(entries.size() == 1);
  PRISM_REQUIRE(entries[0].event == event_with_specials);
  PRISM_REQUIRE(entries[0].detail == detail_with_json_bytes);
  PRISM_REQUIRE(entries[0].hash == entry.hash);
}

void TestAuditLedgerVerifyChainIntegrityAndTamperDetection() {
  // 1. Fresh empty ledger verifies cleanly.
  ScopedTempDir empty_dir("empty");
  prismd::AuditLedger empty_ledger(empty_dir.path);
  PRISM_REQUIRE(empty_ledger.VerifyChain());
  PRISM_REQUIRE(empty_ledger.Tail(10).empty());

  // 2. Multi-entry hash chain integrity.
  ScopedTempDir chain_dir("chain");
  prismd::AuditLedger ledger(chain_dir.path);
  const auto e1 = ledger.Append("daemon.start", "port=18940");
  const auto e2 = ledger.Append("profile.launch", "profile=alpha");
  const auto e3 = ledger.Append("vault.seal", "status=ok");

  PRISM_REQUIRE(e1.seq == 1 && e1.prev_hash == "GENESIS");
  PRISM_REQUIRE(e2.seq == 2 && e2.prev_hash == e1.hash);
  PRISM_REQUIRE(e3.seq == 3 && e3.prev_hash == e2.hash);
  PRISM_REQUIRE(ledger.VerifyChain());

  const auto tail_two = ledger.Tail(2);
  PRISM_REQUIRE(tail_two.size() == 2);
  PRISM_REQUIRE(tail_two[0].seq == 2);
  PRISM_REQUIRE(tail_two[1].seq == 3);
  PRISM_REQUIRE(ledger.Tail(0).empty());

  const std::filesystem::path log_path = chain_dir.path / "audit_ledger.log";
  const std::string original_bytes = ReadFileBytes(log_path);

  // 3. Tamper detection: modify detail payload in-place on disk.
  {
    std::string tampered = original_bytes;
    const std::size_t pos = tampered.find("profile=alpha");
    PRISM_REQUIRE(pos != std::string::npos);
    tampered.replace(pos, 13, "profile=omega");
    WriteFileBytes(log_path, tampered);

    PRISM_REQUIRE(!ledger.VerifyChain());
    prismd::AuditLedger reloaded(chain_dir.path);
    PRISM_REQUIRE(!reloaded.VerifyChain());
  }

  // 4. Tamper detection: flip a single hex character in entry 2's hash.
  {
    std::string tampered = original_bytes;
    const std::size_t pos = tampered.find(e2.hash);
    PRISM_REQUIRE(pos != std::string::npos);
    tampered[pos] = (tampered[pos] == '0') ? '1' : '0';
    WriteFileBytes(log_path, tampered);

    PRISM_REQUIRE(!ledger.VerifyChain());
    prismd::AuditLedger reloaded(chain_dir.path);
    PRISM_REQUIRE(!reloaded.VerifyChain());
  }

  // 5. Tamper detection: truncated trailing newline causes parse/load corruption.
  {
    std::string truncated = original_bytes;
    PRISM_REQUIRE(!truncated.empty() && truncated.back() == '\n');
    truncated.pop_back();
    WriteFileBytes(log_path, truncated);

    PRISM_REQUIRE(!ledger.VerifyChain());
    prismd::AuditLedger corrupted_reload(chain_dir.path);
    PRISM_REQUIRE(!corrupted_reload.VerifyChain());
    // Appending to a corrupted ledger must fail closed (seq == 0).
    const auto rejected = corrupted_reload.Append("after.corrupt", "denied");
    PRISM_REQUIRE(rejected.seq == 0);
  }

  // 6. Tamper detection: extra bogus line appended on disk.
  {
    std::string appended = original_bytes + "4\t2026-12-08T00:00:00Z\trogue\tx\t" +
                           e3.hash + "\t" + std::string(64, 'b') + "\n";
    WriteFileBytes(log_path, appended);

    PRISM_REQUIRE(!ledger.VerifyChain());
    prismd::AuditLedger reloaded(chain_dir.path);
    PRISM_REQUIRE(!reloaded.VerifyChain());
  }

  // 7. Restore original bytes -> chain verifies again.
  WriteFileBytes(log_path, original_bytes);
  PRISM_REQUIRE(ledger.VerifyChain());

  // 8. Tamper detection: deleting log file while entries exist in memory.
  std::error_code ec;
  PRISM_REQUIRE(std::filesystem::remove(log_path, ec) && !ec);
  PRISM_REQUIRE(!ledger.VerifyChain());
}

}  // namespace

int main() {
  TestRateLimiterParameterClamping();
  TestRateLimiterNormalAllowAnd429();
  TestRateLimiterTrackedClientCountAndBounds();
  TestAuditLedgerInjectionSanitization();
  TestAuditLedgerPreservesJsonEscapableBytes();
  TestAuditLedgerVerifyChainIntegrityAndTamperDetection();

  std::cout << "{\"suite\":\"prismd_rate_limiter_and_ledger_hardening\","
               "\"status\":\"PASS\"}\n";
  return 0;
}
