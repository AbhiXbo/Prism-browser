// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Edge-Case Unit Tests for RelaySummary, RelayHealth,
// AuditSummary, and StorageBudget

#include "../src/audit/audit_ledger.h"
#include "../src/audit/audit_summary.h"
#include "../src/profiles/profile_snapshot.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_relay.h"
#include "../src/network/relay_health.h"
#include "../src/network/relay_summary.h"
#include "../src/core/storage_budget.h"

#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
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

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

bool HasRawControlChar(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    if (uc < 0x20U || uc == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool HasRelayIssue(const std::vector<prismd::RelayHealthIssue>& issues,
                   std::string_view profile_id,
                   std::string_view code) {
  for (const auto& issue : issues) {
    if (issue.profile_id == profile_id && issue.code == code) {
      return true;
    }
  }
  return false;
}

bool HasRelayIssueCode(const std::vector<prismd::RelayHealthIssue>& issues,
                       std::string_view code) {
  for (const auto& issue : issues) {
    if (issue.code == code) {
      return true;
    }
  }
  return false;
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

void TestRelaySummaryEdgeCases() {
  prismd::ProxyRelayManager manager;

  // 1. Empty relay pool.
  {
    const auto empty_1 = prismd::SummarizeRelays(manager);
    const auto empty_2 = prismd::SummarizeRelays(manager);
    PRISM_REQUIRE(empty_1.total_active == 0);
    PRISM_REQUIRE(empty_1.http_count == 0);
    PRISM_REQUIRE(empty_1.socks5_count == 0);
    PRISM_REQUIRE(empty_1.profile_ids.empty());
    PRISM_REQUIRE(empty_2.total_active == 0);
    PRISM_REQUIRE(empty_2.profile_ids.empty());
  }

  // 2. Rejected invalid configs must leave summary empty.
  {
    prismd::ProxyRelayConfig bad_port{"prof-bad-port", "http", "127.0.0.1", 0,
                                      "", ""};
    prismd::ProxyRelayConfig bad_scheme{"prof-bad-scheme", "ftp", "127.0.0.1",
                                        21, "", ""};
    prismd::ProxyRelayConfig bad_id{"", "http", "127.0.0.1", 8080, "", ""};
    PRISM_REQUIRE(!manager.StartRelay(bad_port).has_value());
    PRISM_REQUIRE(!manager.StartRelay(bad_scheme).has_value());
    PRISM_REQUIRE(!manager.StartRelay(bad_id).has_value());

    const auto summary = prismd::SummarizeRelays(manager);
    PRISM_REQUIRE(summary.total_active == 0);
    PRISM_REQUIRE(summary.http_count == 0);
    PRISM_REQUIRE(summary.socks5_count == 0);
    PRISM_REQUIRE(summary.profile_ids.empty());
  }

  // 3. Populated pool with mixed HTTP/SOCKS5 schemes inserted out of order,
  //    sorted profile_ids, replacement of existing profile relay, and determinism.
  {
    const auto r_zeta = manager.StartRelay(prismd::ProxyRelayConfig{
        "prof-zeta", "http", "127.0.0.1", 18081, "alice", "secret"});
    const auto r_alpha = manager.StartRelay(prismd::ProxyRelayConfig{
        "prof-alpha", "socks5", "127.0.0.1", 18082, "bob", "pw"});
    const auto r_mid = manager.StartRelay(prismd::ProxyRelayConfig{
        "prof-mid", "http", "127.0.0.1", 18083, "", ""});
    PRISM_REQUIRE(r_zeta.has_value());
    PRISM_REQUIRE(r_alpha.has_value());
    PRISM_REQUIRE(r_mid.has_value());

    const auto s1 = prismd::SummarizeRelays(manager);
    const auto s2 = prismd::SummarizeRelays(manager);
    PRISM_REQUIRE(s1.total_active == 3);
    PRISM_REQUIRE(s1.http_count == 2);
    PRISM_REQUIRE(s1.socks5_count == 1);
    PRISM_REQUIRE(s1.profile_ids ==
                  std::vector<std::string>({"prof-alpha", "prof-mid",
                                            "prof-zeta"}));
    PRISM_REQUIRE(s1.total_active == s2.total_active);
    PRISM_REQUIRE(s1.http_count == s2.http_count);
    PRISM_REQUIRE(s1.socks5_count == s2.socks5_count);
    PRISM_REQUIRE(s1.profile_ids == s2.profile_ids);

    // Replace existing relay for prof-mid from http -> socks5.
    const auto r_mid_replaced = manager.StartRelay(prismd::ProxyRelayConfig{
        "prof-mid", "socks5", "127.0.0.1", 18084, "", ""});
    PRISM_REQUIRE(r_mid_replaced.has_value());

    const auto s_replaced = prismd::SummarizeRelays(manager);
    PRISM_REQUIRE(s_replaced.total_active == 3);
    PRISM_REQUIRE(s_replaced.http_count == 1);
    PRISM_REQUIRE(s_replaced.socks5_count == 2);
    PRISM_REQUIRE(s_replaced.profile_ids ==
                  std::vector<std::string>({"prof-alpha", "prof-mid",
                                            "prof-zeta"}));

    // Stop one relay, verify counts drop accurately.
    PRISM_REQUIRE(manager.StopRelay("prof-zeta"));
    const auto s_after_stop = prismd::SummarizeRelays(manager);
    PRISM_REQUIRE(s_after_stop.total_active == 2);
    PRISM_REQUIRE(s_after_stop.http_count == 0);
    PRISM_REQUIRE(s_after_stop.socks5_count == 2);
    PRISM_REQUIRE(s_after_stop.profile_ids ==
                  std::vector<std::string>({"prof-alpha", "prof-mid"}));

    // StopAll returns summary to clean empty state.
    manager.StopAll();
    const auto s_final = prismd::SummarizeRelays(manager);
    PRISM_REQUIRE(s_final.total_active == 0);
    PRISM_REQUIRE(s_final.http_count == 0);
    PRISM_REQUIRE(s_final.socks5_count == 0);
    PRISM_REQUIRE(s_final.profile_ids.empty());
  }
}

void TestRelayHealthEdgeCases() {
  // 1. Empty relay pool (with empty and non-empty profile lists).
  {
    const auto empty_both = prismd::EvaluateRelayHealth({}, {});
    PRISM_REQUIRE(empty_both.status == "healthy");
    PRISM_REQUIRE(empty_both.total_relays == 0);
    PRISM_REQUIRE(empty_both.healthy_relays == 0);
    PRISM_REQUIRE(empty_both.orphaned_relays == 0);
    PRISM_REQUIRE(empty_both.authenticated_relays == 0);
    PRISM_REQUIRE(empty_both.unauthenticated_relays == 0);
    PRISM_REQUIRE(empty_both.port_conflicts == 0);
    PRISM_REQUIRE(empty_both.by_scheme.empty());
    PRISM_REQUIRE(empty_both.issues.empty());

    prismd::ProfileRecord p;
    p.id = "prof-unused";
    const auto empty_relays = prismd::EvaluateRelayHealth({}, {p});
    PRISM_REQUIRE(empty_relays.status == "healthy");
    PRISM_REQUIRE(empty_relays.total_relays == 0);

    const std::string j1 = prismd::RelayHealthToJson(empty_both);
    const std::string j2 = prismd::RelayHealthToJson(empty_relays);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(!HasRawControlChar(j1));
    PRISM_REQUIRE(j1.find("\"status\":\"healthy\"") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"by_scheme\":{}") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"issues\":[]") != std::string::npos);
  }

  // 2. Populated healthy relays: mixed-case schemes, auth/unauth split,
  //    zero local_port (non-conflicting), empty scheme -> "unknown".
  {
    prismd::ProfileRecord p1;
    p1.id = "prof-1";
    prismd::ProfileRecord p2;
    p2.id = "prof-2";
    prismd::ProfileRecord p3;
    p3.id = "prof-3";

    const std::vector<prismd::ProxyRelayInfo> relays = {
        {"prof-1", "127.0.0.1", 19001, "HTTP", "10.0.0.1", 8080, true},
        {"prof-2", "127.0.0.1", 0, "SoCkS5", "10.0.0.2", 1080, false},
        {"prof-3", "127.0.0.1", 0, "", "10.0.0.3", 3128, true},
    };

    const auto report = prismd::EvaluateRelayHealth(relays, {p1, p2, p3});
    PRISM_REQUIRE(report.status == "healthy");
    PRISM_REQUIRE(report.total_relays == 3);
    PRISM_REQUIRE(report.healthy_relays == 3);
    PRISM_REQUIRE(report.orphaned_relays == 0);
    PRISM_REQUIRE(report.authenticated_relays == 2);
    PRISM_REQUIRE(report.unauthenticated_relays == 1);
    PRISM_REQUIRE(report.port_conflicts == 0);
    PRISM_REQUIRE(report.by_scheme.size() == 3);
    PRISM_REQUIRE(report.by_scheme.at("http") == 1);
    PRISM_REQUIRE(report.by_scheme.at("socks5") == 1);
    PRISM_REQUIRE(report.by_scheme.at("unknown") == 1);
    PRISM_REQUIRE(report.issues.empty());
  }

  // 3. Degraded relays: deleted/missing/empty profile_id, port conflict,
  //    invalid scheme/host/profile_id, oversized identifiers, and order-independent determinism.
  ScopedTempDir tmp("prismd_relay_health_edge");
  {
    prismd::ProfileStore store(tmp.path() / "profiles");
    const auto active_a =
        store.CreateProfile("ActiveA", "windows-11-rtx3060", "chromium");
    const auto active_b =
        store.CreateProfile("ActiveB", "macos-14-m2", "gecko");
    const auto deleted_c =
        store.CreateProfile("DeletedC", "linux-ubuntu-mesa", "chromium");
    PRISM_REQUIRE(store.DeleteProfile(deleted_c.id));

    std::vector<prismd::ProfileRecord> profiles = store.ListProfiles();
    prismd::ProfileRecord explicit_deleted;
    explicit_deleted.id = deleted_c.id;
    explicit_deleted.deleted = true;
    profiles.push_back(explicit_deleted);

    const std::string oversized_scheme(prismd::kMaxRelaySchemeLength + 1U, 'a');
    const std::string oversized_host(prismd::kMaxRelayHostnameLength + 1U, 'h');
    const std::string oversized_id =
        "http://leakUser:leakPass@evil.local/" +
        std::string(prismd::kMaxRelayIdentifierLength, 'z');

    std::vector<prismd::ProxyRelayInfo> relays = {
        // Healthy active_a on shared port 20001 -> port conflict.
        {active_a.id, "127.0.0.1", 20001, "http", "10.0.1.1", 8080, true},
        // Orphaned (deleted profile) on same port 20001 -> orphan + port conflict.
        {deleted_c.id, "127.0.0.1", 20001, "socks5", "10.0.1.2", 1080, false},
        // Active profile with invalid scheme, invalid upstream_host, invalid local_host.
        {active_b.id, "127.0.0.1/bad", 20002, oversized_scheme,
         "user:pass@10.0.1.3", 8080, false},
        // Empty profile_id -> orphaned only (not INVALID_PROFILE_ID).
        {"", "127.0.0.1", 20003, "http", oversized_host, 8080, false},
        // Oversized profile_id with embedded credentials -> INVALID_PROFILE_ID + ORPHANED_RELAY.
        {oversized_id, "127.0.0.1", 20004, "1badscheme", "10.0.1.4", 8080,
         true},
    };

    const auto rep1 = prismd::EvaluateRelayHealth(relays, profiles);
    PRISM_REQUIRE(rep1.status == "degraded");
    PRISM_REQUIRE(rep1.total_relays == 5);
    PRISM_REQUIRE(rep1.healthy_relays == 0);
    PRISM_REQUIRE(rep1.orphaned_relays == 3);
    PRISM_REQUIRE(rep1.port_conflicts == 2);
    PRISM_REQUIRE(rep1.authenticated_relays == 2);
    PRISM_REQUIRE(rep1.unauthenticated_relays == 3);
    PRISM_REQUIRE(rep1.by_scheme.at("http") == 2);
    PRISM_REQUIRE(rep1.by_scheme.at("socks5") == 1);
    PRISM_REQUIRE(rep1.by_scheme.at("invalid") == 2);

    PRISM_REQUIRE(HasRelayIssue(rep1.issues, active_a.id, "PORT_CONFLICT"));
    PRISM_REQUIRE(HasRelayIssue(rep1.issues, deleted_c.id, "ORPHANED_RELAY"));
    PRISM_REQUIRE(HasRelayIssue(rep1.issues, deleted_c.id, "PORT_CONFLICT"));
    PRISM_REQUIRE(HasRelayIssue(rep1.issues, active_b.id, "INVALID_SCHEME"));
    PRISM_REQUIRE(
        HasRelayIssue(rep1.issues, active_b.id, "INVALID_UPSTREAM_HOST"));
    PRISM_REQUIRE(
        HasRelayIssue(rep1.issues, active_b.id, "INVALID_LOCAL_HOST"));
    PRISM_REQUIRE(HasRelayIssue(rep1.issues, "", "ORPHANED_RELAY"));
    PRISM_REQUIRE(HasRelayIssue(rep1.issues, "", "INVALID_UPSTREAM_HOST"));
    PRISM_REQUIRE(HasRelayIssueCode(rep1.issues, "INVALID_PROFILE_ID"));

    const std::string json1 = prismd::RelayHealthToJson(rep1);
    PRISM_REQUIRE(!HasRawControlChar(json1));
    PRISM_REQUIRE(json1.find("leakUser") == std::string::npos);
    PRISM_REQUIRE(json1.find("leakPass") == std::string::npos);

    // Reverse input order and confirm deterministic JSON output.
    std::reverse(relays.begin(), relays.end());
    const auto rep2 = prismd::EvaluateRelayHealth(relays, profiles);
    const std::string json2 = prismd::RelayHealthToJson(rep2);
    PRISM_REQUIRE(json1 == json2);
  }

  // 4. Direct RelayHealthToJson escaping of quotes, backslashes, control chars,
  //    NUL bytes, and embedded credentials.
  {
    prismd::RelayHealthReport adv;
    adv.status = "degraded\"\\status\n\r\t";
    adv.total_relays = 1;
    adv.orphaned_relays = 1;
    adv.by_scheme[std::string("sch\b\f\x01\x1f\x7f") +
                  std::string("\0end", 4)] = 1;
    adv.issues.push_back(prismd::RelayHealthIssue{
        "id-\"quoted\"\\slash\x02",
        "CODE\t\n",
        "See http://admin:topSecret@10.0.0.9:8080/path and "
        "socks5://u:p@10.0.0.10:1080",
    });

    const std::string json_a = prismd::RelayHealthToJson(adv);
    const std::string json_b = prismd::RelayHealthToJson(adv);
    PRISM_REQUIRE(json_a == json_b);
    PRISM_REQUIRE(!HasRawControlChar(json_a));
    PRISM_REQUIRE(json_a.find("topSecret") == std::string::npos);
    PRISM_REQUIRE(json_a.find("admin:") == std::string::npos);
    PRISM_REQUIRE(json_a.find("http://10.0.0.9:8080/path") !=
                  std::string::npos);
    PRISM_REQUIRE(json_a.find("socks5://10.0.0.10:1080") != std::string::npos);
    PRISM_REQUIRE(json_a.find("\\\"quoted\\\"\\\\slash\\u0002") !=
                  std::string::npos);
    PRISM_REQUIRE(json_a.find("\\b\\f\\u0001\\u001f\\u007f\\u0000end") !=
                  std::string::npos);
  }
}

void TestAuditSummaryEdgeCases() {
  ScopedTempDir tmp("prismd_audit_summary_edge");

  // 1. Empty AuditLedger.
  {
    prismd::AuditLedger empty_ledger(tmp.path() / "empty_ledger");
    const auto s1 = prismd::SummarizeAuditLedger(empty_ledger);
    const auto s2 = prismd::SummarizeAuditLedger(empty_ledger);
    PRISM_REQUIRE(s1.total_entries == 0);
    PRISM_REQUIRE(s1.chain_valid);
    PRISM_REQUIRE(s1.latest_hash.empty());
    PRISM_REQUIRE(s1.event_counts.empty());
    PRISM_REQUIRE(s1.total_entries == s2.total_entries);
    PRISM_REQUIRE(s1.chain_valid == s2.chain_valid);
    PRISM_REQUIRE(s1.latest_hash == s2.latest_hash);
    PRISM_REQUIRE(s1.event_counts == s2.event_counts);
  }

  // 2. Populated AuditLedger: repeated events, empty event name, special/control chars,
  //    and determinism across repeated calls and disk reload.
  const auto ledger_dir = tmp.path() / "populated_ledger";
  prismd::AuditSummary baseline;
  {
    prismd::AuditLedger ledger(ledger_dir);
    (void)ledger.Append("profile.create", "id=p1");
    (void)ledger.Append("profile.create", "id=p2");
    (void)ledger.Append("relay.start", "port=18080");
    (void)ledger.Append("", "empty event name");
    const auto last = ledger.Append(
        std::string("evt\"quoted\\slash\t\n\x01\x7f"), "detail=ok");

    const auto s1 = prismd::SummarizeAuditLedger(ledger);
    const auto s2 = prismd::SummarizeAuditLedger(ledger);
    PRISM_REQUIRE(s1.chain_valid);
    PRISM_REQUIRE(s1.total_entries == 5);
    PRISM_REQUIRE(s1.latest_hash == last.hash);
    PRISM_REQUIRE(!s1.latest_hash.empty());
    PRISM_REQUIRE(s1.event_counts.size() == 4);
    PRISM_REQUIRE(s1.event_counts.at("profile.create") == 2);
    PRISM_REQUIRE(s1.event_counts.at("relay.start") == 1);
    PRISM_REQUIRE(s1.event_counts.at("") == 1);
    PRISM_REQUIRE(s1.event_counts.at(last.event) == 1);
    PRISM_REQUIRE(!HasRawControlChar(last.event));

    PRISM_REQUIRE(s1.total_entries == s2.total_entries);
    PRISM_REQUIRE(s1.chain_valid == s2.chain_valid);
    PRISM_REQUIRE(s1.latest_hash == s2.latest_hash);
    PRISM_REQUIRE(s1.event_counts == s2.event_counts);
    baseline = s1;
  }

  // 3. Reloaded ledger determinism.
  {
    prismd::AuditLedger reloaded(ledger_dir);
    const auto s_reloaded = prismd::SummarizeAuditLedger(reloaded);
    PRISM_REQUIRE(s_reloaded.chain_valid);
    PRISM_REQUIRE(s_reloaded.total_entries == baseline.total_entries);
    PRISM_REQUIRE(s_reloaded.latest_hash == baseline.latest_hash);
    PRISM_REQUIRE(s_reloaded.event_counts == baseline.event_counts);
  }

  // 4. Tampered ledger on disk -> chain_valid == false.
  {
    bool tampered = false;
    for (const auto& entry : std::filesystem::directory_iterator(ledger_dir)) {
      if (entry.is_regular_file()) {
        std::ifstream in(entry.path());
        std::ostringstream buf;
        buf << in.rdbuf();
        std::string content = buf.str();
        const std::size_t pos = content.find("id=p1");
        if (pos != std::string::npos) {
          content.replace(pos, 5, "id=XX");
          std::ofstream out(entry.path(), std::ios::trunc);
          out << content;
          tampered = true;
          break;
        }
      }
    }
    PRISM_REQUIRE(tampered);

    prismd::AuditLedger tampered_ledger(ledger_dir);
    const auto s_tampered = prismd::SummarizeAuditLedger(tampered_ledger);
    PRISM_REQUIRE(!s_tampered.chain_valid);
    PRISM_REQUIRE(s_tampered.total_entries == baseline.total_entries);
    PRISM_REQUIRE(s_tampered.event_counts == baseline.event_counts);
  }
}

void TestStorageBudgetEdgeCases() {
  ScopedTempDir tmp("prismd_storage_budget_edge");

  // 1. Empty directory + empty stores + default and zero budgets.
  {
    const auto empty_dir = tmp.path() / "empty_data";
    std::error_code ec;
    std::filesystem::create_directories(empty_dir, ec);
    PRISM_REQUIRE(!ec);

    prismd::ProfileStore store(tmp.path() / "empty_profiles_only");
    prismd::SnapshotStore snapshots(tmp.path() / "empty_snapshots_only");

    const auto r_default =
        prismd::ComputeStorageBudget(empty_dir, store, snapshots);
    PRISM_REQUIRE(r_default.budget_bytes == 536870912ULL);
    PRISM_REQUIRE(r_default.total_bytes == 0);
    PRISM_REQUIRE(r_default.profiles_bytes == 0);
    PRISM_REQUIRE(r_default.snapshots_bytes == 0);
    PRISM_REQUIRE(r_default.audit_bytes == 0);
    PRISM_REQUIRE(r_default.other_bytes == 0);
    PRISM_REQUIRE(r_default.file_count == 0);
    PRISM_REQUIRE(r_default.profile_count == 0);
    PRISM_REQUIRE(r_default.snapshot_count == 0);
    PRISM_REQUIRE(r_default.utilization_pct == 0.0);
    PRISM_REQUIRE(!r_default.over_budget);

    const auto r_zero =
        prismd::ComputeStorageBudget(empty_dir, store, snapshots, 0ULL);
    PRISM_REQUIRE(r_zero.budget_bytes == 0);
    PRISM_REQUIRE(r_zero.utilization_pct == 0.0);
    PRISM_REQUIRE(!r_zero.over_budget);

    const std::string j_zero = prismd::StorageBudgetToJson(r_zero);
    PRISM_REQUIRE(!HasRawControlChar(j_zero));
    PRISM_REQUIRE(j_zero.find("\"budget_bytes\":0") != std::string::npos);
    PRISM_REQUIRE(j_zero.find("\"utilization_pct\":0.00") !=
                  std::string::npos);
    PRISM_REQUIRE(j_zero.find("\"over_budget\":false") != std::string::npos);
  }

  // 2. Non-existent directory, empty path, regular file as data_dir, control-char path.
  {
    prismd::ProfileStore store(tmp.path() / "missing_profiles_only");
    prismd::SnapshotStore snapshots(tmp.path() / "missing_snapshots_only");

    const auto r_missing = prismd::ComputeStorageBudget(
        tmp.path() / "does_not_exist", store, snapshots, 1024ULL);
    PRISM_REQUIRE(r_missing.total_bytes == 0);
    PRISM_REQUIRE(r_missing.file_count == 0);
    PRISM_REQUIRE(!r_missing.over_budget);

    const auto r_empty_path = prismd::ComputeStorageBudget(
        std::filesystem::path{}, store, snapshots, 1024ULL);
    PRISM_REQUIRE(r_empty_path.total_bytes == 0);
    PRISM_REQUIRE(r_empty_path.file_count == 0);

    const auto regular_file = tmp.path() / "not_a_dir.txt";
    {
      std::ofstream out(regular_file);
      out << "plain-file-content";
    }
    const auto r_file =
        prismd::ComputeStorageBudget(regular_file, store, snapshots, 1024ULL);
    PRISM_REQUIRE(r_file.total_bytes == 0);
    PRISM_REQUIRE(r_file.file_count == 0);

    const auto r_ctrl_path = prismd::ComputeStorageBudget(
        std::filesystem::path("/tmp/bad\npath"), store, snapshots, 1024ULL);
    PRISM_REQUIRE(r_ctrl_path.total_bytes == 0);
    PRISM_REQUIRE(r_ctrl_path.file_count == 0);
  }

  // 3. Populated data_dir with profiles, snapshots, audit ledger, other file,
  //    and symlink (excluded from regular-file accounting), plus boundary/zero budgets.
  {
    const auto data_dir = tmp.path() / "populated_data";
    std::error_code ec;
    std::filesystem::create_directories(data_dir, ec);
    PRISM_REQUIRE(!ec);

    prismd::ProfileStore store(data_dir);
    prismd::SnapshotStore snapshots(data_dir);
    prismd::AuditLedger ledger(data_dir);

    const auto p1 =
        store.CreateProfile("BudgetOne", "windows-11-rtx3060", "chromium");
    const auto p2 = store.CreateProfile("BudgetTwo", "macos-14-m2", "gecko");
    const auto snap1 = snapshots.CreateSnapshot(p1, "snap-initial");
    PRISM_REQUIRE(snap1.has_value());
    (void)ledger.Append("profile.create", "id=" + p1.id);

    const auto other_file = data_dir / "misc_notes.bin";
    {
      std::ofstream out(other_file, std::ios::binary);
      out << std::string(128, 'X');
    }

    // Create a symlink inside data_dir; ComputeStorageBudget uses symlink_status
    // and must NOT double-count symlinked files.
    const auto link_path = data_dir / "misc_symlink.bin";
    std::filesystem::create_symlink(other_file, link_path, ec);
    PRISM_REQUIRE(!ec);

    const auto r_exact_base =
        prismd::ComputeStorageBudget(data_dir, store, snapshots, 1000000ULL);
    PRISM_REQUIRE(r_exact_base.profile_count == 2);
    PRISM_REQUIRE(r_exact_base.snapshot_count == 1);
    PRISM_REQUIRE(r_exact_base.file_count > 0);
    PRISM_REQUIRE(r_exact_base.total_bytes > 0);
    PRISM_REQUIRE(r_exact_base.profiles_bytes > 0);
    PRISM_REQUIRE(r_exact_base.snapshots_bytes > 0);
    PRISM_REQUIRE(r_exact_base.audit_bytes > 0);
    PRISM_REQUIRE(r_exact_base.other_bytes == 128ULL);
    PRISM_REQUIRE(r_exact_base.profiles_bytes + r_exact_base.snapshots_bytes +
                      r_exact_base.audit_bytes + r_exact_base.other_bytes ==
                  r_exact_base.total_bytes);

    // Zero budget on populated data_dir: no division by zero, over_budget == false.
    const auto r_zero =
        prismd::ComputeStorageBudget(data_dir, store, snapshots, 0ULL);
    PRISM_REQUIRE(r_zero.total_bytes == r_exact_base.total_bytes);
    PRISM_REQUIRE(r_zero.budget_bytes == 0);
    PRISM_REQUIRE(r_zero.utilization_pct == 0.0);
    PRISM_REQUIRE(!r_zero.over_budget);

    // Exact budget boundary (total_bytes == budget_bytes): 100.00%, not over budget.
    const auto r_at_limit = prismd::ComputeStorageBudget(
        data_dir, store, snapshots, r_exact_base.total_bytes);
    PRISM_REQUIRE(!r_at_limit.over_budget);
    PRISM_REQUIRE(r_at_limit.utilization_pct == 100.0);

    // 1 byte under total_bytes: over_budget == true, utilization_pct > 100.0.
    const auto r_over = prismd::ComputeStorageBudget(
        data_dir, store, snapshots, r_exact_base.total_bytes - 1ULL);
    PRISM_REQUIRE(r_over.over_budget);
    PRISM_REQUIRE(r_over.utilization_pct >= 100.0);

    // Double total_bytes: 50.00%, not over budget.
    const auto r_half = prismd::ComputeStorageBudget(
        data_dir, store, snapshots, r_exact_base.total_bytes * 2ULL);
    PRISM_REQUIRE(!r_half.over_budget);
    PRISM_REQUIRE(r_half.utilization_pct == 50.0);

    // Determinism across repeated ComputeStorageBudget + StorageBudgetToJson calls.
    const std::string j1 = prismd::StorageBudgetToJson(r_at_limit);
    const std::string j2 = prismd::StorageBudgetToJson(
        prismd::ComputeStorageBudget(data_dir, store, snapshots,
                                     r_exact_base.total_bytes));
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(!HasRawControlChar(j1));
    PRISM_REQUIRE(j1.find("\"utilization_pct\":100.00") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"over_budget\":false") != std::string::npos);
  }

  // 4. StorageBudgetToJson non-finite / negative utilization_pct sanitization.
  {
    prismd::StorageBudgetReport nan_rep;
    nan_rep.utilization_pct = std::numeric_limits<double>::quiet_NaN();
    const std::string j_nan = prismd::StorageBudgetToJson(nan_rep);
    PRISM_REQUIRE(!HasRawControlChar(j_nan));
    PRISM_REQUIRE(j_nan.find("\"utilization_pct\":0.00") != std::string::npos);

    prismd::StorageBudgetReport inf_rep;
    inf_rep.utilization_pct = std::numeric_limits<double>::infinity();
    const std::string j_inf = prismd::StorageBudgetToJson(inf_rep);
    PRISM_REQUIRE(!HasRawControlChar(j_inf));
    PRISM_REQUIRE(j_inf.find("\"utilization_pct\":0.00") != std::string::npos);

    prismd::StorageBudgetReport neg_rep;
    neg_rep.utilization_pct = -12.34;
    const std::string j_neg = prismd::StorageBudgetToJson(neg_rep);
    PRISM_REQUIRE(!HasRawControlChar(j_neg));
    PRISM_REQUIRE(j_neg.find("\"utilization_pct\":0.00") != std::string::npos);
  }
}

}  // namespace

int main() {
  TestRelaySummaryEdgeCases();
  TestRelayHealthEdgeCases();
  TestAuditSummaryEdgeCases();
  TestStorageBudgetEdgeCases();
  std::cout
      << R"({"suite":"prismd_relay_summary_audit_budget_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
