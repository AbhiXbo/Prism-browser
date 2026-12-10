// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Security Posture Evaluator and Memory Safety
// Auditor

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "memory_safety_audit.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "proxy_relay.h"
#include "security_posture.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_sec_saf_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

const prismd::SecurityControlStatus* FindControl(
    const prismd::SecurityPostureReport& report, const std::string& id) {
  for (const prismd::SecurityControlStatus& ctrl : report.controls) {
    if (ctrl.id == id) {
      return &ctrl;
    }
  }
  return nullptr;
}

const prismd::SafetyInvariant* FindInvariant(
    const prismd::MemorySafetyAuditReport& report, const std::string& id) {
  for (const prismd::SafetyInvariant& inv : report.invariants) {
    if (inv.id == id) {
      return &inv;
    }
  }
  return nullptr;
}

void TestSecurityPostureClean100A() {
  ScopedTempDir temp_dir("posture_clean");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord profile =
      store.CreateProfile("SecureAlpha", "anc-win-01", "chromium");
  Require(!profile.id.empty(), "created profile should have non-empty id");

  const prismd::AuditEntry entry =
      ledger.Append("profile.create", "id=" + profile.id);
  Require(entry.seq == 1, "first audit entry should have seq == 1");

  prismd::ProxyRelayConfig relay_cfg{};
  relay_cfg.profile_id = profile.id;
  relay_cfg.upstream_scheme = "http";
  relay_cfg.upstream_host = "127.0.0.1";
  relay_cfg.upstream_port = 18082;
  Require(relays.StartRelay(relay_cfg).has_value(),
          "starting relay bound to active profile should succeed");

  const prismd::SecurityPostureReport report =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);

  relays.StopAll();

  Require(report.score == 100, "clean posture score should be 100");
  Require(report.grade == "A", "clean posture grade should be A");
  Require(report.loopback_only, "loopback_only should be true");
  Require(report.anti_dns_rebinding, "anti_dns_rebinding should be true");
  Require(report.anti_csrf, "anti_csrf should be true");
  Require(report.audit_chain_valid, "audit_chain_valid should be true");
  Require(report.vault_encrypted, "vault_encrypted should be true");
  Require(report.orphaned_relays == 0, "orphaned_relays should be 0");
  Require(report.controls.size() == 5,
          "security posture should report exactly 5 controls");

  const prismd::SecurityControlStatus* c1 =
      FindControl(report, "LOOPBACK_BINDING_ENFORCED");
  const prismd::SecurityControlStatus* c2 =
      FindControl(report, "ANTI_DNS_REBINDING_AND_CSRF");
  const prismd::SecurityControlStatus* c3 =
      FindControl(report, "AUDIT_CHAIN_INTEGRITY");
  const prismd::SecurityControlStatus* c4 =
      FindControl(report, "VAULT_DIRECTORY_READY");
  const prismd::SecurityControlStatus* c5 =
      FindControl(report, "ZERO_ORPHANED_RELAYS");

  Require(c1 != nullptr && c1->passed,
          "LOOPBACK_BINDING_ENFORCED should pass");
  Require(c2 != nullptr && c2->passed,
          "ANTI_DNS_REBINDING_AND_CSRF should pass");
  Require(c3 != nullptr && c3->passed, "AUDIT_CHAIN_INTEGRITY should pass");
  Require(c4 != nullptr && c4->passed, "VAULT_DIRECTORY_READY should pass");
  Require(c5 != nullptr && c5->passed, "ZERO_ORPHANED_RELAYS should pass");

  const std::string json = prismd::SecurityPostureToJson(report);
  Require(
      json.find(R"({"score":100,"grade":"A","loopback_only":true,"anti_dns_rebinding":true,"anti_csrf":true,"audit_chain_valid":true,"vault_encrypted":true,"orphaned_relays":0,"controls":[)") ==
          0,
      "clean SecurityPostureToJson header fields should match canonical JSON");
  Require(json.find(R"("id":"LOOPBACK_BINDING_ENFORCED","passed":true)") !=
              std::string::npos,
          "clean JSON should include LOOPBACK_BINDING_ENFORCED");
  Require(json.find(R"("id":"ZERO_ORPHANED_RELAYS","passed":true)") !=
              std::string::npos,
          "clean JSON should include ZERO_ORPHANED_RELAYS");
}

void TestSecurityPostureTamperedAuditChainPenalty() {
  ScopedTempDir temp_dir("posture_tampered_audit");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  const std::filesystem::path audit_dir = temp_dir.path / "audit";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(audit_dir);

  Require(ledger.Append("daemon.start", "ok").seq == 1,
          "audit append 1 should succeed");
  Require(ledger.Append("vault.unlock", "ok").seq == 2,
          "audit append 2 should succeed");
  Require(ledger.VerifyChain(), "audit chain should be valid before tampering");

  // Tamper with the persisted audit log on disk.
  const std::filesystem::path log_file = audit_dir / "audit_ledger.log";
  std::ifstream in(log_file, std::ios::in | std::ios::binary);
  Require(in.is_open(), "audit_ledger.log should exist for tampering test");
  std::ostringstream buffer;
  buffer << in.rdbuf();
  in.close();

  std::string content = buffer.str();
  const std::size_t pos = content.find("vault.unlock");
  Require(pos != std::string::npos, "audit log should contain vault.unlock");
  content.replace(pos, std::string("vault.unlock").size(), "vault.forged");

  std::ofstream out(log_file,
                    std::ios::out | std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "tampering write stream should open");
  out << content;
  out.close();

  const prismd::SecurityPostureReport report =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);

  Require(!report.audit_chain_valid,
          "tampered audit chain must set audit_chain_valid == false");
  Require(report.vault_encrypted,
          "existing data_dir should keep vault_encrypted == true");
  Require(report.orphaned_relays == 0, "orphaned_relays should remain 0");
  Require(report.score == 65,
          "tampered audit chain should apply -35 penalty (100 - 35 = 65)");
  Require(report.grade == "D", "score 65 should map to grade D");
  Require(report.controls.size() == 5, "should still emit 5 controls");

  const prismd::SecurityControlStatus* audit_ctrl =
      FindControl(report, "AUDIT_CHAIN_INTEGRITY");
  Require(audit_ctrl != nullptr && !audit_ctrl->passed,
          "AUDIT_CHAIN_INTEGRITY control should fail on tampered chain");

  const std::string json = prismd::SecurityPostureToJson(report);
  Require(json.find(R"("score":65,"grade":"D")") != std::string::npos,
          "tampered JSON should report score 65 and grade D");
  Require(json.find(R"("audit_chain_valid":false)") != std::string::npos,
          "tampered JSON should report audit_chain_valid false");
}

void TestSecurityPostureMissingDataDirPenalty() {
  ScopedTempDir temp_dir("posture_missing_dir");
  const std::filesystem::path missing_data_dir =
      temp_dir.path / "nonexistent_vault_dir";

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::SecurityPostureReport report =
      prismd::EvaluateSecurityPosture(store, relays, ledger, missing_data_dir);

  Require(report.audit_chain_valid, "empty clean ledger should be valid");
  Require(!report.vault_encrypted,
          "missing data_dir must set vault_encrypted == false");
  Require(report.orphaned_relays == 0, "orphaned_relays should be 0");
  Require(report.score == 75,
          "missing data_dir should apply -25 penalty (100 - 25 = 75)");
  Require(report.grade == "C", "score 75 should map to grade C");
  Require(report.controls.size() == 5, "should emit 5 controls");

  const prismd::SecurityControlStatus* vault_ctrl =
      FindControl(report, "VAULT_DIRECTORY_READY");
  Require(vault_ctrl != nullptr && !vault_ctrl->passed,
          "VAULT_DIRECTORY_READY control should fail when data_dir is missing");

  const std::string json = prismd::SecurityPostureToJson(report);
  Require(json.find(R"("score":75,"grade":"C")") != std::string::npos,
          "missing data_dir JSON should report score 75 and grade C");
  Require(json.find(R"("vault_encrypted":false)") != std::string::npos,
          "missing data_dir JSON should report vault_encrypted false");
}

void TestSecurityPostureOrphanedRelayAndCombinedPenalties() {
  ScopedTempDir temp_dir("posture_combined");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  const std::filesystem::path missing_dir = temp_dir.path / "does_not_exist";
  const std::filesystem::path audit_dir = temp_dir.path / "audit";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(audit_dir);

  const prismd::ProfileRecord prof =
      store.CreateProfile("TempProfile", "anc-mac-01", "gecko");
  prismd::ProxyRelayConfig relay_cfg{};
  relay_cfg.profile_id = prof.id;
  relay_cfg.upstream_scheme = "socks5";
  relay_cfg.upstream_host = "127.0.0.1";
  relay_cfg.upstream_port = 11082;
  Require(relays.StartRelay(relay_cfg).has_value(),
          "starting relay should succeed");
  Require(store.DeleteProfile(prof.id), "deleting profile should succeed");

  // Single orphaned relay penalty (-20 -> 80/B).
  const prismd::SecurityPostureReport orphan_only =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);
  Require(orphan_only.orphaned_relays == 1,
          "deleted profile relay should count as 1 orphaned relay");
  Require(orphan_only.score == 80,
          "orphaned relay should apply -20 penalty (100 - 20 = 80)");
  Require(orphan_only.grade == "B", "score 80 should map to grade B");

  // Combine with tampered audit (-35) and missing data_dir (-25) -> 20/F.
  Require(ledger.Append("event.one", "detail").seq == 1,
          "append before tampering should succeed");
  {
    std::ofstream out(audit_dir / "audit_ledger.log",
                      std::ios::out | std::ios::binary | std::ios::trunc);
    out << "corrupted_line_without_tabs\n";
  }

  const prismd::SecurityPostureReport combined =
      prismd::EvaluateSecurityPosture(store, relays, ledger, missing_dir);
  relays.StopAll();

  Require(!combined.audit_chain_valid, "combined audit_chain_valid false");
  Require(!combined.vault_encrypted, "combined vault_encrypted false");
  Require(combined.orphaned_relays == 1, "combined orphaned_relays == 1");
  Require(combined.score == 20,
          "combined penalties should yield 100 - 35 - 25 - 20 = 20");
  Require(combined.grade == "F", "score 20 should map to grade F");
}

void TestSecurityPostureToJsonEscaping() {
  prismd::SecurityPostureReport custom{};
  custom.score = 65;
  custom.grade = "D";
  custom.loopback_only = true;
  custom.anti_dns_rebinding = true;
  custom.anti_csrf = false;
  custom.audit_chain_valid = false;
  custom.vault_encrypted = true;
  custom.orphaned_relays = 2;

  std::string detail = "bad \"quote\" \\slash\b\f\n\r\t";
  detail.push_back('\x07');
  custom.controls.push_back(
      prismd::SecurityControlStatus{"CTRL\"\\1", false, detail});

  Require(
      prismd::SecurityPostureToJson(custom) ==
          R"({"score":65,"grade":"D","loopback_only":true,"anti_dns_rebinding":true,"anti_csrf":false,"audit_chain_valid":false,"vault_encrypted":true,"orphaned_relays":2,"controls":[{"id":"CTRL\"\\1","passed":false,"detail":"bad \"quote\" \\slash\b\f\n\r\t\u0007"}]})",
      "SecurityPostureToJson must escape quotes, backslashes, and control "
      "chars");
}

void TestMemorySafetyAuditEmptyStore() {
  ScopedTempDir temp_dir("safety_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const prismd::MemorySafetyAuditReport report =
      prismd::BuildMemorySafetyAudit(store, snapshots, relays);

  Require(report.status == "ok", "empty store safety status should be ok");
  Require(report.cpp_standard == "C++20",
          "cpp_standard should be C++20");
  Require(report.raii_enforced, "raii_enforced should be true");
  Require(report.werror_clean, "werror_clean should be true");
  Require(report.bounded_limits_ok, "bounded_limits_ok should be true");
  Require(report.active_profiles == 0, "empty active_profiles should be 0");
  Require(report.total_snapshots == 0, "empty total_snapshots should be 0");
  Require(report.active_relays == 0, "empty active_relays should be 0");
  Require(report.invariants.size() == 4,
          "memory safety audit should report exactly 4 invariants");

  const prismd::SafetyInvariant* i1 =
      FindInvariant(report, "RAII_OWNERSHIP_DISCIPLINE");
  const prismd::SafetyInvariant* i2 =
      FindInvariant(report, "BOUNDED_PROFILE_CAPACITY");
  const prismd::SafetyInvariant* i3 =
      FindInvariant(report, "BOUNDED_SNAPSHOT_CAPACITY");
  const prismd::SafetyInvariant* i4 =
      FindInvariant(report, "BOUNDED_RELAY_CAPACITY");

  Require(i1 != nullptr && i1->satisfied,
          "RAII_OWNERSHIP_DISCIPLINE should be satisfied");
  Require(i2 != nullptr && i2->satisfied,
          "BOUNDED_PROFILE_CAPACITY should be satisfied");
  Require(i3 != nullptr && i3->satisfied,
          "BOUNDED_SNAPSHOT_CAPACITY should be satisfied");
  Require(i4 != nullptr && i4->satisfied,
          "BOUNDED_RELAY_CAPACITY should be satisfied");

  const std::string expected_json =
      R"({"status":"ok","cpp_standard":"C++20","raii_enforced":true,"werror_clean":true,"bounded_limits_ok":true,"active_profiles":0,"total_snapshots":0,"active_relays":0,"invariants":[{"id":"RAII_OWNERSHIP_DISCIPLINE","satisfied":true,"detail":"RAII ownership, scoped locks, and smart pointers enforced across daemon modules"},{"id":"BOUNDED_PROFILE_CAPACITY","satisfied":true,"detail":"active_profiles=0 limit=10000"},{"id":"BOUNDED_SNAPSHOT_CAPACITY","satisfied":true,"detail":"total_snapshots=0 limit=100000"},{"id":"BOUNDED_RELAY_CAPACITY","satisfied":true,"detail":"active_relays=0 limit=1000"}]})";
  Require(prismd::MemorySafetyAuditToJson(report) == expected_json,
          "empty MemorySafetyAuditToJson should match canonical JSON");
}

void TestMemorySafetyAuditPopulatedStore() {
  ScopedTempDir temp_dir("safety_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const prismd::ProfileRecord p1 =
      store.CreateProfile("SafeOne", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("SafeTwo", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p_del =
      store.CreateProfile("SafeDeleted", "anc-lin-01", "chromium");

  Require(snapshots.CreateSnapshot(p1, "snap-a").has_value(),
          "snapshot 1 for p1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "snap-b").has_value(),
          "snapshot 2 for p1 should succeed");
  Require(snapshots.CreateSnapshot(p2, "snap-c").has_value(),
          "snapshot 1 for p2 should succeed");

  Require(store.DeleteProfile(p_del.id),
          "deleting p_del should succeed");

  prismd::ProxyRelayConfig relay_cfg{};
  relay_cfg.profile_id = p1.id;
  relay_cfg.upstream_scheme = "http";
  relay_cfg.upstream_host = "127.0.0.1";
  relay_cfg.upstream_port = 18083;
  Require(relays.StartRelay(relay_cfg).has_value(),
          "starting relay for p1 should succeed");

  const prismd::MemorySafetyAuditReport report =
      prismd::BuildMemorySafetyAudit(store, snapshots, relays);

  relays.StopAll();

  Require(report.status == "ok", "populated store safety status should be ok");
  Require(report.cpp_standard == "C++20",
          "populated store cpp_standard should be C++20");
  Require(report.raii_enforced, "populated store raii_enforced should be true");
  Require(report.werror_clean, "populated store werror_clean should be true");
  Require(report.bounded_limits_ok,
          "populated store bounded_limits_ok should be true");
  Require(report.active_profiles == 2,
          "active_profiles should count only non-deleted profiles (2)");
  Require(report.total_snapshots == 3,
          "total_snapshots should equal 3");
  Require(report.active_relays == 1,
          "active_relays should equal 1");
  Require(report.invariants.size() == 4,
          "populated store should report exactly 4 invariants");

  for (const prismd::SafetyInvariant& inv : report.invariants) {
    Require(inv.satisfied, "all 4 invariants should be satisfied");
  }

  const std::string json = prismd::MemorySafetyAuditToJson(report);
  Require(
      json.find(R"({"status":"ok","cpp_standard":"C++20","raii_enforced":true,"werror_clean":true,"bounded_limits_ok":true,"active_profiles":2,"total_snapshots":3,"active_relays":1,"invariants":[)") ==
          0,
      "populated MemorySafetyAuditToJson header should match canonical JSON");
  Require(json.find(R"("detail":"active_profiles=2 limit=10000")") !=
              std::string::npos,
          "populated JSON should include active_profiles=2 limit=10000");
  Require(json.find(R"("detail":"total_snapshots=3 limit=100000")") !=
              std::string::npos,
          "populated JSON should include total_snapshots=3 limit=100000");
  Require(json.find(R"("detail":"active_relays=1 limit=1000")") !=
              std::string::npos,
          "populated JSON should include active_relays=1 limit=1000");
}

void TestMemorySafetyAuditToJsonEscaping() {
  prismd::MemorySafetyAuditReport custom{};
  custom.status = "warning";
  custom.cpp_standard = "C++20";
  custom.raii_enforced = true;
  custom.werror_clean = true;
  custom.bounded_limits_ok = false;
  custom.active_profiles = 10001;
  custom.total_snapshots = 5;
  custom.active_relays = 0;

  std::string detail = "cap \"over\"\\limit\b\f\n\r\t";
  detail.push_back('\x07');
  custom.invariants.push_back(
      prismd::SafetyInvariant{"INV\"\\1", false, detail});

  Require(
      prismd::MemorySafetyAuditToJson(custom) ==
          R"({"status":"warning","cpp_standard":"C++20","raii_enforced":true,"werror_clean":true,"bounded_limits_ok":false,"active_profiles":10001,"total_snapshots":5,"active_relays":0,"invariants":[{"id":"INV\"\\1","satisfied":false,"detail":"cap \"over\"\\limit\b\f\n\r\t\u0007"}]})",
      "MemorySafetyAuditToJson must escape special chars and serialize "
      "warning state");
}

}  // namespace

int main() {
  TestSecurityPostureClean100A();
  TestSecurityPostureTamperedAuditChainPenalty();
  TestSecurityPostureMissingDataDirPenalty();
  TestSecurityPostureOrphanedRelayAndCombinedPenalties();
  TestSecurityPostureToJsonEscaping();

  TestMemorySafetyAuditEmptyStore();
  TestMemorySafetyAuditPopulatedStore();
  TestMemorySafetyAuditToJsonEscaping();

  std::cout << R"({"suite":"prismd_security_posture_and_safety","status":"PASS"})"
            << "\n";
  return 0;
}
