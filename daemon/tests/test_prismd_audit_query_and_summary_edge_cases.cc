// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Boundary and edge-case unit tests for audit_query.h and audit_summary.h.

#include <unistd.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "audit_ledger.h"
#include "audit_query.h"
#include "audit_summary.h"
#include "crypto_vault.h"

namespace {

void Require(bool cond, const char* expr, int line) {
  if (!cond) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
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

  TempDirGuard(const TempDirGuard&) = delete;
  TempDirGuard& operator=(const TempDirGuard&) = delete;
};

std::filesystem::path MakeTempDir(const std::string& prefix) {
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      (prefix + "_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
       std::to_string(static_cast<long long>(now)));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::in | std::ios::binary);
  REQUIRE(in.is_open());
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

void WriteFile(const std::filesystem::path& path, const std::string& content) {
  std::ofstream out(path, std::ios::out | std::ios::binary | std::ios::trunc);
  REQUIRE(out.is_open());
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  REQUIRE(out.good());
}

std::string ComputeTestEntryHash(uint64_t seq,
                                 const std::string& timestamp_utc,
                                 const std::string& event,
                                 const std::string& detail,
                                 const std::string& prev_hash) {
  std::string payload;
  payload.append(prev_hash);
  payload.push_back('|');
  payload.append(std::to_string(seq));
  payload.push_back('|');
  payload.append(timestamp_utc);
  payload.push_back('|');
  payload.append(event);
  payload.push_back('|');
  payload.append(detail);
  return prismd::Sha256Hex(payload);
}

void TestEmptyLedger() {
  TempDirGuard tmp(MakeTempDir("prismd_audit_empty"));
  prismd::AuditLedger ledger(tmp.path);

  REQUIRE(prismd::FilterAuditByEvent(ledger, "", 0).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "", 1).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "", 1000).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "profile", 0).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "profile", 1).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "profile", 1000).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "profile").empty());

  const prismd::AuditSummary summary = prismd::SummarizeAuditLedger(ledger);
  REQUIRE(summary.total_entries == 0);
  REQUIRE(summary.chain_valid == true);
  REQUIRE(summary.latest_hash.empty());
  REQUIRE(summary.event_counts.empty());
}

void TestPrefixFilteringBoundaries() {
  TempDirGuard tmp(MakeTempDir("prismd_audit_prefix"));
  prismd::AuditLedger ledger(tmp.path);

  const auto e1 = ledger.Append("profile.create", "p1");
  const auto e2 = ledger.Append("Profile.Update", "p1-upd");
  const auto e3 = ledger.Append("engine.register", "chromium");
  const auto e4 = ledger.Append("profile.create.bulk", "p2,p3");
  const auto e5 = ledger.Append("PROFILE.delete", "p1-del");
  const auto e6 = ledger.Append("", "empty-event-name");
  REQUIRE(e1.seq == 1);
  REQUIRE(e6.seq == 6);
  REQUIRE(ledger.VerifyChain());

  // Empty prefix returns tail of all entries in chronological order.
  const auto all = prismd::FilterAuditByEvent(ledger, "", 100);
  REQUIRE(all.size() == 6);
  REQUIRE(all.front().seq == 1);
  REQUIRE(all.back().seq == 6);

  // Case-insensitive ASCII prefix matching across mixed-case events.
  const auto prof_lower = prismd::FilterAuditByEvent(ledger, "profile.", 100);
  REQUIRE(prof_lower.size() == 4);
  REQUIRE(prof_lower[0].seq == 1);
  REQUIRE(prof_lower[1].seq == 2);
  REQUIRE(prof_lower[2].seq == 4);
  REQUIRE(prof_lower[3].seq == 5);

  const auto prof_mixed = prismd::FilterAuditByEvent(ledger, "PrOfIlE.", 100);
  REQUIRE(prof_mixed.size() == 4);
  REQUIRE(prof_mixed[0].event == "profile.create");
  REQUIRE(prof_mixed[1].event == "Profile.Update");
  REQUIRE(prof_mixed[2].event == "profile.create.bulk");
  REQUIRE(prof_mixed[3].event == "PROFILE.delete");

  // Exact event name as prefix also matches longer suffixed events.
  const auto exact_and_extended =
      prismd::FilterAuditByEvent(ledger, "PROFILE.CREATE", 100);
  REQUIRE(exact_and_extended.size() == 2);
  REQUIRE(exact_and_extended[0].seq == 1);
  REQUIRE(exact_and_extended[1].seq == 4);

  // Substring in the middle (not a prefix) must not match.
  REQUIRE(prismd::FilterAuditByEvent(ledger, "create", 100).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "update", 100).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "register", 100).empty());

  // Prefix longer than any stored event name must return empty safely.
  const std::string long_prefix(256, 'p');
  REQUIRE(prismd::FilterAuditByEvent(ledger, long_prefix, 100).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "profile.create.bulk.extra", 100)
              .empty());

  // Summary event_counts preserves exact event string keys (case-sensitive).
  const prismd::AuditSummary summary = prismd::SummarizeAuditLedger(ledger);
  REQUIRE(summary.chain_valid == true);
  REQUIRE(summary.total_entries == 6);
  REQUIRE(summary.latest_hash == e6.hash);
  REQUIRE(summary.event_counts.size() == 6);
  REQUIRE(summary.event_counts.at("profile.create") == 1);
  REQUIRE(summary.event_counts.at("Profile.Update") == 1);
  REQUIRE(summary.event_counts.at("PROFILE.delete") == 1);
  REQUIRE(summary.event_counts.at("") == 1);
}

void TestLimitBoundariesLargeLedger() {
  TempDirGuard tmp(MakeTempDir("prismd_audit_limits"));

  // Build a valid 1050-entry hash-chained ledger on disk to test
  // limit=0, limit=1, default limit=100, and limit=1000 deterministically.
  constexpr std::size_t kTotalEntries = 1050;
  std::ostringstream log_content;
  std::string prev_hash = "GENESIS";
  std::string last_hash;
  std::size_t expected_alpha_count = 0;
  std::size_t expected_beta_count = 0;

  for (std::size_t i = 1; i <= kTotalEntries; ++i) {
    const std::string ts = "2026-12-08T00:00:00Z";
    const std::string event = (i % 5 == 0) ? "beta.tick" : "alpha.event";
    if (event == "beta.tick") {
      ++expected_beta_count;
    } else {
      ++expected_alpha_count;
    }
    const std::string detail = "item-" + std::to_string(i);
    const std::string hash = ComputeTestEntryHash(
        static_cast<uint64_t>(i), ts, event, detail, prev_hash);
    log_content << i << '\t' << ts << '\t' << event << '\t' << detail << '\t'
                << prev_hash << '\t' << hash << '\n';
    prev_hash = hash;
    last_hash = hash;
  }

  WriteFile(tmp.path / "audit_ledger.log", log_content.str());

  prismd::AuditLedger ledger(tmp.path);
  REQUIRE(ledger.VerifyChain());

  // limit = 0 must always return empty.
  REQUIRE(prismd::FilterAuditByEvent(ledger, "", 0).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "alpha.", 0).empty());
  REQUIRE(prismd::FilterAuditByEvent(ledger, "beta.", 0).empty());

  // limit = 1 returns only the single most recent matching entry.
  const auto tail_one = prismd::FilterAuditByEvent(ledger, "", 1);
  REQUIRE(tail_one.size() == 1);
  REQUIRE(tail_one[0].seq == 1050);
  REQUIRE(tail_one[0].event == "beta.tick");

  const auto alpha_one = prismd::FilterAuditByEvent(ledger, "ALPHA.", 1);
  REQUIRE(alpha_one.size() == 1);
  REQUIRE(alpha_one[0].seq == 1049);
  REQUIRE(alpha_one[0].event == "alpha.event");

  // Default limit (100) returns the latest 100 matching entries.
  const auto default_all = prismd::FilterAuditByEvent(ledger, "");
  REQUIRE(default_all.size() == 100);
  REQUIRE(default_all.front().seq == 951);
  REQUIRE(default_all.back().seq == 1050);

  const auto default_beta = prismd::FilterAuditByEvent(ledger, "beta.");
  REQUIRE(default_beta.size() == 100);
  REQUIRE(default_beta.front().seq == 555);
  REQUIRE(default_beta.back().seq == 1050);

  // limit = 1000 truncates 1050-entry empty-prefix query to latest 1000.
  const auto limit_1000_all = prismd::FilterAuditByEvent(ledger, "", 1000);
  REQUIRE(limit_1000_all.size() == 1000);
  REQUIRE(limit_1000_all.front().seq == 51);
  REQUIRE(limit_1000_all.back().seq == 1050);

  // limit = 1000 with fewer than 1000 matching entries returns all matches.
  const auto limit_1000_alpha =
      prismd::FilterAuditByEvent(ledger, "alpha.", 1000);
  REQUIRE(limit_1000_alpha.size() == expected_alpha_count);
  REQUIRE(limit_1000_alpha.front().seq == 1);
  REQUIRE(limit_1000_alpha.back().seq == 1049);

  const auto limit_1000_beta = prismd::FilterAuditByEvent(ledger, "beta.", 1000);
  REQUIRE(limit_1000_beta.size() == expected_beta_count);
  REQUIRE(limit_1000_beta.front().seq == 5);
  REQUIRE(limit_1000_beta.back().seq == 1050);

  // Summary aggregates all 1050 entries and reports valid chain + latest hash.
  const prismd::AuditSummary summary = prismd::SummarizeAuditLedger(ledger);
  REQUIRE(summary.chain_valid == true);
  REQUIRE(summary.total_entries == kTotalEntries);
  REQUIRE(summary.latest_hash == last_hash);
  REQUIRE(summary.event_counts.size() == 2);
  REQUIRE(summary.event_counts.at("alpha.event") == expected_alpha_count);
  REQUIRE(summary.event_counts.at("beta.tick") == expected_beta_count);
}

void TestChainVerificationReporting() {
  // 1. Live tampering on disk: detail mutated while keeping valid line format.
  {
    TempDirGuard tmp(MakeTempDir("prismd_audit_tamper_detail"));
    prismd::AuditLedger ledger(tmp.path);
    const auto e1 = ledger.Append("vault.unlock", "ok");
    const auto e2 = ledger.Append("vault.unlock", "ok-2");
    const auto e3 = ledger.Append("proxy.start", "socks5");
    REQUIRE(e1.seq == 1);
    REQUIRE(e2.seq == 2);
    REQUIRE(e3.seq == 3);

    const prismd::AuditSummary before = prismd::SummarizeAuditLedger(ledger);
    REQUIRE(before.chain_valid == true);
    REQUIRE(before.total_entries == 3);
    REQUIRE(before.latest_hash == e3.hash);
    REQUIRE(before.event_counts.at("vault.unlock") == 2);
    REQUIRE(before.event_counts.at("proxy.start") == 1);

    const std::filesystem::path log_path = tmp.path / "audit_ledger.log";
    std::string raw = ReadFile(log_path);
    const std::size_t pos = raw.find("socks5");
    REQUIRE(pos != std::string::npos);
    raw.replace(pos, 6, "SOCKS9");
    WriteFile(log_path, raw);

    // Live instance detects on-disk tampering via VerifyChain().
    const prismd::AuditSummary after_live = prismd::SummarizeAuditLedger(ledger);
    REQUIRE(after_live.chain_valid == false);
    REQUIRE(after_live.total_entries == 3);
    REQUIRE(after_live.latest_hash == e3.hash);

    // Reloaded instance also reports chain_valid == false.
    prismd::AuditLedger reloaded(tmp.path);
    const prismd::AuditSummary after_reload =
        prismd::SummarizeAuditLedger(reloaded);
    REQUIRE(after_reload.chain_valid == false);
    REQUIRE(after_reload.total_entries == 3);
    REQUIRE(after_reload.latest_hash == e3.hash);
    REQUIRE(after_reload.event_counts.at("vault.unlock") == 2);
    REQUIRE(after_reload.event_counts.at("proxy.start") == 1);
  }

  // 2. Deleted log file on disk after non-empty appends.
  {
    TempDirGuard tmp(MakeTempDir("prismd_audit_deleted_log"));
    prismd::AuditLedger ledger(tmp.path);
    const auto e1 = ledger.Append("profile.launch", "p-1");
    REQUIRE(e1.seq == 1);
    REQUIRE(prismd::SummarizeAuditLedger(ledger).chain_valid == true);

    std::error_code ec;
    REQUIRE(std::filesystem::remove(tmp.path / "audit_ledger.log", ec));
    REQUIRE(!ec);

    const prismd::AuditSummary after_delete =
        prismd::SummarizeAuditLedger(ledger);
    REQUIRE(after_delete.chain_valid == false);
    REQUIRE(after_delete.total_entries == 1);
    REQUIRE(after_delete.latest_hash == e1.hash);
  }

  // 3. Corrupted / truncated log file on reload.
  {
    TempDirGuard tmp(MakeTempDir("prismd_audit_corrupt_reload"));
    WriteFile(tmp.path / "audit_ledger.log",
              "1\t2026-12-08T00:00:00Z\tprofile.create\tcorrupt_without_newline");

    prismd::AuditLedger corrupted(tmp.path);
    const prismd::AuditSummary summary =
        prismd::SummarizeAuditLedger(corrupted);
    REQUIRE(summary.chain_valid == false);
    REQUIRE(summary.total_entries == 0);
    REQUIRE(summary.latest_hash.empty());
    REQUIRE(summary.event_counts.empty());
    REQUIRE(prismd::FilterAuditByEvent(corrupted, "", 1000).empty());
    REQUIRE(prismd::FilterAuditByEvent(corrupted, "profile", 1000).empty());
  }
}

}  // namespace

int main() {
  TestEmptyLedger();
  TestPrefixFilteringBoundaries();
  TestLimitBoundariesLargeLedger();
  TestChainVerificationReporting();
  std::cout
      << R"({"suite":"prismd_audit_query_and_summary_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
