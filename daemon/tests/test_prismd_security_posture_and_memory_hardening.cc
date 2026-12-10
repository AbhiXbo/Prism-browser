// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Security Posture Evaluator and Memory
// Safety Auditor

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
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
           ("prismd_sec_mem_harden_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

struct ScopedRelayStopper {
  prismd::ProxyRelayManager& relays;
  explicit ScopedRelayStopper(prismd::ProxyRelayManager& manager)
      : relays(manager) {}
  ~ScopedRelayStopper() { relays.StopAll(); }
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

bool SecurityReportsEqual(const prismd::SecurityPostureReport& a,
                          const prismd::SecurityPostureReport& b) {
  if (a.score != b.score || a.grade != b.grade ||
      a.loopback_only != b.loopback_only ||
      a.anti_dns_rebinding != b.anti_dns_rebinding ||
      a.anti_csrf != b.anti_csrf ||
      a.audit_chain_valid != b.audit_chain_valid ||
      a.vault_encrypted != b.vault_encrypted ||
      a.orphaned_relays != b.orphaned_relays ||
      a.controls.size() != b.controls.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.controls.size(); ++i) {
    if (a.controls[i].id != b.controls[i].id ||
        a.controls[i].passed != b.controls[i].passed ||
        a.controls[i].detail != b.controls[i].detail) {
      return false;
    }
  }
  return true;
}

bool MemoryReportsEqual(const prismd::MemorySafetyAuditReport& a,
                        const prismd::MemorySafetyAuditReport& b) {
  if (a.status != b.status || a.cpp_standard != b.cpp_standard ||
      a.raii_enforced != b.raii_enforced || a.werror_clean != b.werror_clean ||
      a.bounded_limits_ok != b.bounded_limits_ok ||
      a.active_profiles != b.active_profiles ||
      a.total_snapshots != b.total_snapshots ||
      a.active_relays != b.active_relays ||
      a.invariants.size() != b.invariants.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.invariants.size(); ++i) {
    if (a.invariants[i].id != b.invariants[i].id ||
        a.invariants[i].satisfied != b.invariants[i].satisfied ||
        a.invariants[i].detail != b.invariants[i].detail) {
      return false;
    }
  }
  return true;
}

void VerifySecurityPostureInvariants(
    const prismd::SecurityPostureReport& report) {
  Require(report.score >= 0 && report.score <= 100,
          "security posture score must be clamped to [0, 100]");
  Require(report.controls.size() == 5,
          "security posture must emit exactly 5 controls");
  Require(report.controls[0].id == "LOOPBACK_BINDING_ENFORCED",
          "control[0] must be LOOPBACK_BINDING_ENFORCED");
  Require(report.controls[1].id == "ANTI_DNS_REBINDING_AND_CSRF",
          "control[1] must be ANTI_DNS_REBINDING_AND_CSRF");
  Require(report.controls[2].id == "AUDIT_CHAIN_INTEGRITY",
          "control[2] must be AUDIT_CHAIN_INTEGRITY");
  Require(report.controls[3].id == "VAULT_DIRECTORY_READY",
          "control[3] must be VAULT_DIRECTORY_READY");
  Require(report.controls[4].id == "ZERO_ORPHANED_RELAYS",
          "control[4] must be ZERO_ORPHANED_RELAYS");

  Require(report.controls[0].passed == report.loopback_only,
          "LOOPBACK_BINDING_ENFORCED must match loopback_only");
  Require(report.controls[1].passed ==
              (report.anti_dns_rebinding && report.anti_csrf),
          "ANTI_DNS_REBINDING_AND_CSRF must match anti_dns_rebinding && "
          "anti_csrf");
  Require(report.controls[2].passed == report.audit_chain_valid,
          "AUDIT_CHAIN_INTEGRITY must match audit_chain_valid");
  Require(report.controls[3].passed == report.vault_encrypted,
          "VAULT_DIRECTORY_READY must match vault_encrypted");
  Require(report.controls[4].passed == (report.orphaned_relays == 0),
          "ZERO_ORPHANED_RELAYS must match orphaned_relays == 0");

  for (const prismd::SecurityControlStatus& ctrl : report.controls) {
    Require(!ctrl.detail.empty(), "security control detail must be non-empty");
  }
}

void VerifyMemorySafetyInvariants(
    const prismd::MemorySafetyAuditReport& report) {
  Require(report.cpp_standard == "C++20", "cpp_standard must be C++20");
  Require(report.raii_enforced, "raii_enforced must be true");
  Require(report.werror_clean, "werror_clean must be true");
  Require(report.invariants.size() == 4,
          "memory safety audit must emit exactly 4 invariants");
  Require(report.invariants[0].id == "RAII_OWNERSHIP_DISCIPLINE",
          "invariant[0] must be RAII_OWNERSHIP_DISCIPLINE");
  Require(report.invariants[1].id == "BOUNDED_PROFILE_CAPACITY",
          "invariant[1] must be BOUNDED_PROFILE_CAPACITY");
  Require(report.invariants[2].id == "BOUNDED_SNAPSHOT_CAPACITY",
          "invariant[2] must be BOUNDED_SNAPSHOT_CAPACITY");
  Require(report.invariants[3].id == "BOUNDED_RELAY_CAPACITY",
          "invariant[3] must be BOUNDED_RELAY_CAPACITY");

  bool all_satisfied = true;
  for (const prismd::SafetyInvariant& inv : report.invariants) {
    Require(!inv.detail.empty(), "safety invariant detail must be non-empty");
    all_satisfied = all_satisfied && inv.satisfied;
  }
  Require(report.bounded_limits_ok == all_satisfied,
          "bounded_limits_ok must equal conjunction of all invariants");
  Require(report.status == (report.bounded_limits_ok ? "ok" : "warning"),
          "status must reflect bounded_limits_ok");
}

void TestSecurityPostureEmptyStoresCleanAndMissingDir() {
  ScopedTempDir temp_dir("posture_empty");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  const std::filesystem::path missing_dir = temp_dir.path / "missing_vault";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::SecurityPostureReport clean =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);
  VerifySecurityPostureInvariants(clean);

  Require(clean.score == 100, "empty clean store should score 100");
  Require(clean.grade == "A", "empty clean store should be grade A");
  Require(clean.loopback_only, "empty clean loopback_only should be true");
  Require(clean.anti_dns_rebinding,
          "empty clean anti_dns_rebinding should be true");
  Require(clean.anti_csrf, "empty clean anti_csrf should be true");
  Require(clean.audit_chain_valid,
          "empty clean audit_chain_valid should be true");
  Require(clean.vault_encrypted, "empty clean vault_encrypted should be true");
  Require(clean.orphaned_relays == 0, "empty clean orphaned_relays should be 0");
  Require(clean.controls[4].detail ==
              "All 0 active proxy relay(s) bound to active profiles.",
          "empty relay control detail should report 0 active relays");

  const std::string expected_clean_json =
      R"({"score":100,"grade":"A","loopback_only":true,"anti_dns_rebinding":true,"anti_csrf":true,"audit_chain_valid":true,"vault_encrypted":true,"orphaned_relays":0,"controls":[{"id":"LOOPBACK_BINDING_ENFORCED","passed":true,"detail":"Control plane restricted to 127.0.0.1 loopback."},{"id":"ANTI_DNS_REBINDING_AND_CSRF","passed":true,"detail":"Host allowlist and Sec-Fetch-Site cross-site rejection active."},{"id":"AUDIT_CHAIN_INTEGRITY","passed":true,"detail":"Audit log hash chain verified intact."},{"id":"VAULT_DIRECTORY_READY","passed":true,"detail":"Vault data directory exists and is ready."},{"id":"ZERO_ORPHANED_RELAYS","passed":true,"detail":"All 0 active proxy relay(s) bound to active profiles."}]})";
  Require(prismd::SecurityPostureToJson(clean) == expected_clean_json,
          "empty clean SecurityPostureToJson should match exact canonical JSON");

  const prismd::SecurityPostureReport missing =
      prismd::EvaluateSecurityPosture(store, relays, ledger, missing_dir);
  VerifySecurityPostureInvariants(missing);
  Require(missing.score == 75, "missing data_dir should score 75");
  Require(missing.grade == "C", "missing data_dir should be grade C");
  Require(!missing.vault_encrypted, "missing data_dir vault_encrypted false");

  const prismd::SecurityPostureReport empty_path =
      prismd::EvaluateSecurityPosture(store, relays, ledger,
                                      std::filesystem::path{});
  VerifySecurityPostureInvariants(empty_path);
  Require(empty_path.score == 75, "empty path data_dir should score 75");
  Require(empty_path.grade == "C", "empty path data_dir should be grade C");
  Require(!empty_path.vault_encrypted,
          "empty path data_dir vault_encrypted should be false");
}

void TestSecurityPosturePopulatedAndRelayBindingTransitions() {
  ScopedTempDir temp_dir("posture_populated");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  ScopedRelayStopper stopper(relays);
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord p1 =
      store.CreateProfile("Alpha", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Beta", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("Gamma", "anc-lin-01", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profiles should have non-empty ids");

  Require(ledger.Append("profile.create", p1.id).seq == 1,
          "audit append 1 should succeed");
  Require(ledger.Append("profile.create", p2.id).seq == 2,
          "audit append 2 should succeed");
  Require(ledger.Append("profile.create", p3.id).seq == 3,
          "audit append 3 should succeed");

  prismd::ProxyRelayConfig cfg1{};
  cfg1.profile_id = p1.id;
  cfg1.upstream_scheme = "http";
  cfg1.upstream_host = "127.0.0.1";
  cfg1.upstream_port = 18411;

  prismd::ProxyRelayConfig cfg2{};
  cfg2.profile_id = p2.id;
  cfg2.upstream_scheme = "socks5";
  cfg2.upstream_host = "127.0.0.1";
  cfg2.upstream_port = 18412;

  Require(relays.StartRelay(cfg1).has_value(), "relay 1 start should succeed");
  Require(relays.StartRelay(cfg2).has_value(), "relay 2 start should succeed");

  const prismd::SecurityPostureReport bound_report =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);
  VerifySecurityPostureInvariants(bound_report);
  Require(bound_report.score == 100, "all-bound relays should score 100");
  Require(bound_report.grade == "A", "all-bound relays should be grade A");
  Require(bound_report.orphaned_relays == 0,
          "all-bound relays should have 0 orphaned relays");
  Require(bound_report.controls[4].detail ==
              "All 2 active proxy relay(s) bound to active profiles.",
          "bound relay detail should report 2 bound relays");

  // Start one relay for p3 (then soft-delete p3) and one for an unknown id.
  prismd::ProxyRelayConfig cfg3{};
  cfg3.profile_id = p3.id;
  cfg3.upstream_scheme = "http";
  cfg3.upstream_host = "127.0.0.1";
  cfg3.upstream_port = 18413;

  prismd::ProxyRelayConfig cfg_unknown{};
  cfg_unknown.profile_id = "prof_nonexistent_orphan";
  cfg_unknown.upstream_scheme = "http";
  cfg_unknown.upstream_host = "127.0.0.1";
  cfg_unknown.upstream_port = 18414;

  Require(relays.StartRelay(cfg3).has_value(), "relay 3 start should succeed");
  Require(relays.StartRelay(cfg_unknown).has_value(),
          "unknown profile relay start should succeed");
  Require(store.DeleteProfile(p3.id), "deleting p3 should succeed");

  const prismd::SecurityPostureReport multi_orphan =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);
  VerifySecurityPostureInvariants(multi_orphan);
  Require(multi_orphan.orphaned_relays == 2,
          "deleted-profile relay and unknown-profile relay should yield 2 "
          "orphaned relays");
  Require(multi_orphan.score == 80,
          "multiple orphaned relays should apply single flat -20 penalty");
  Require(multi_orphan.grade == "B", "score 80 should map to grade B");
  const prismd::SecurityControlStatus* relay_ctrl =
      FindControl(multi_orphan, "ZERO_ORPHANED_RELAYS");
  Require(relay_ctrl != nullptr && !relay_ctrl->passed,
          "ZERO_ORPHANED_RELAYS should fail when 2 relays are orphaned");
  Require(relay_ctrl->detail ==
              "2 of 4 active proxy relay(s) not bound to an active profile.",
          "orphan detail should report 2 of 4 active relays");

  // Stop the two orphaned relays and verify immediate recovery to 100/A.
  Require(relays.StopRelay(p3.id), "stopping deleted profile relay should work");
  Require(relays.StopRelay("prof_nonexistent_orphan"),
          "stopping unknown profile relay should work");

  const prismd::SecurityPostureReport recovered =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);
  VerifySecurityPostureInvariants(recovered);
  Require(recovered.orphaned_relays == 0,
          "stopping orphaned relays should restore orphaned_relays == 0");
  Require(recovered.score == 100 && recovered.grade == "A",
          "stopping orphaned relays should restore score 100 / grade A");
}

void TestSecurityPostureAllPenaltyCombinationsAndGrades() {
  ScopedTempDir temp_dir("posture_penalties");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  const std::filesystem::path missing_dir = temp_dir.path / "vault_missing";
  const std::filesystem::path clean_audit_dir = temp_dir.path / "audit_clean";
  const std::filesystem::path bad_audit_dir = temp_dir.path / "audit_tampered";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager clean_relays;
  prismd::ProxyRelayManager orphan_relays;
  ScopedRelayStopper clean_stopper(clean_relays);
  ScopedRelayStopper orphan_stopper(orphan_relays);

  prismd::AuditLedger clean_ledger(clean_audit_dir);
  prismd::AuditLedger bad_ledger(bad_audit_dir);

  Require(clean_ledger.Append("daemon.init", "ok").seq == 1,
          "clean ledger append should succeed");
  Require(bad_ledger.Append("daemon.init", "ok").seq == 1,
          "bad ledger append should succeed");
  {
    std::ofstream out(bad_audit_dir / "audit_ledger.log",
                      std::ios::out | std::ios::binary | std::ios::trunc);
    Require(out.is_open(), "tampered audit log should open for overwrite");
    out << "tampered_invalid_chain_entry\n";
  }

  prismd::ProxyRelayConfig orphan_cfg{};
  orphan_cfg.profile_id = "orphan_profile_id";
  orphan_cfg.upstream_scheme = "http";
  orphan_cfg.upstream_host = "127.0.0.1";
  orphan_cfg.upstream_port = 18415;
  Require(orphan_relays.StartRelay(orphan_cfg).has_value(),
          "orphan relay should start");

  // 1. Clean: 100 / A
  const auto r100 = prismd::EvaluateSecurityPosture(store, clean_relays,
                                                    clean_ledger, data_dir);
  VerifySecurityPostureInvariants(r100);
  Require(r100.score == 100 && r100.grade == "A", "clean must be 100/A");

  // 2. Orphan only (-20): 80 / B
  const auto r80 = prismd::EvaluateSecurityPosture(store, orphan_relays,
                                                   clean_ledger, data_dir);
  VerifySecurityPostureInvariants(r80);
  Require(r80.score == 80 && r80.grade == "B", "orphan only must be 80/B");

  // 3. Missing dir only (-25): 75 / C
  const auto r75 = prismd::EvaluateSecurityPosture(store, clean_relays,
                                                   clean_ledger, missing_dir);
  VerifySecurityPostureInvariants(r75);
  Require(r75.score == 75 && r75.grade == "C", "missing dir only must be 75/C");

  // 4. Tampered audit only (-35): 65 / D
  const auto r65 = prismd::EvaluateSecurityPosture(store, clean_relays,
                                                   bad_ledger, data_dir);
  VerifySecurityPostureInvariants(r65);
  Require(r65.score == 65 && r65.grade == "D",
          "tampered audit only must be 65/D");

  // 5. Missing dir + orphan (-45): 55 / F
  const auto r55 = prismd::EvaluateSecurityPosture(store, orphan_relays,
                                                   clean_ledger, missing_dir);
  VerifySecurityPostureInvariants(r55);
  Require(r55.score == 55 && r55.grade == "F",
          "missing dir + orphan must be 55/F");

  // 6. Tampered audit + orphan (-55): 45 / F
  const auto r45 = prismd::EvaluateSecurityPosture(store, orphan_relays,
                                                   bad_ledger, data_dir);
  VerifySecurityPostureInvariants(r45);
  Require(r45.score == 45 && r45.grade == "F",
          "tampered audit + orphan must be 45/F");

  // 7. Tampered audit + missing dir (-60): 40 / F
  const auto r40 = prismd::EvaluateSecurityPosture(store, clean_relays,
                                                   bad_ledger, missing_dir);
  VerifySecurityPostureInvariants(r40);
  Require(r40.score == 40 && r40.grade == "F",
          "tampered audit + missing dir must be 40/F");

  // 8. All three penalties (-80): 20 / F
  const auto r20 = prismd::EvaluateSecurityPosture(store, orphan_relays,
                                                   bad_ledger, missing_dir);
  VerifySecurityPostureInvariants(r20);
  Require(r20.score == 20 && r20.grade == "F",
          "all three penalties must be 20/F");
}

void TestSecurityPostureToJsonEscapingAndEdgeCases() {
  // Empty controls array and all-false booleans.
  prismd::SecurityPostureReport empty_ctrl{};
  empty_ctrl.score = 0;
  empty_ctrl.grade = "F";
  empty_ctrl.loopback_only = false;
  empty_ctrl.anti_dns_rebinding = false;
  empty_ctrl.anti_csrf = false;
  empty_ctrl.audit_chain_valid = false;
  empty_ctrl.vault_encrypted = false;
  empty_ctrl.orphaned_relays = 0;

  Require(
      prismd::SecurityPostureToJson(empty_ctrl) ==
          R"({"score":0,"grade":"F","loopback_only":false,"anti_dns_rebinding":false,"anti_csrf":false,"audit_chain_valid":false,"vault_encrypted":false,"orphaned_relays":0,"controls":[]})",
      "SecurityPostureToJson should serialize empty controls and false flags");

  // Full control-character escaping including embedded NUL, 0x01, 0x1f, quotes,
  // backslashes, whitespace controls, UTF-8 passthrough, and multiple controls.
  prismd::SecurityPostureReport escaped{};
  escaped.score = 42;
  escaped.grade = "F\"\\";
  escaped.loopback_only = true;
  escaped.anti_dns_rebinding = false;
  escaped.anti_csrf = true;
  escaped.audit_chain_valid = false;
  escaped.vault_encrypted = true;
  escaped.orphaned_relays = 7;

  std::string detail1 = "q\"s\\b\bf\fn\nr\rt\t";
  detail1.push_back('\0');
  detail1.push_back('\x01');
  detail1.push_back('\x1f');
  detail1.append("utf8:\xC3\xA9");

  escaped.controls.push_back(
      prismd::SecurityControlStatus{"ID\"\n\\1", false, detail1});
  escaped.controls.push_back(
      prismd::SecurityControlStatus{"ID_2", true, "clean"});

  const std::string expected =
      std::string(
          R"({"score":42,"grade":"F\"\\","loopback_only":true,"anti_dns_rebinding":false,"anti_csrf":true,"audit_chain_valid":false,"vault_encrypted":true,"orphaned_relays":7,"controls":[{"id":"ID\"\n\\1","passed":false,"detail":"q\"s\\b\bf\fn\nr\rt\t\u0000\u0001\u001futf8:)") +
      "\xC3\xA9" + R"("},{"id":"ID_2","passed":true,"detail":"clean"}]})";

  Require(prismd::SecurityPostureToJson(escaped) == expected,
          "SecurityPostureToJson must escape all control chars, embedded NUL, "
          "and preserve UTF-8");
}

void TestSecurityPostureDeterminism() {
  ScopedTempDir temp_dir("posture_determinism");
  const std::filesystem::path data_dir = temp_dir.path / "vault_data";
  std::filesystem::create_directories(data_dir);

  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::ProxyRelayManager relays;
  ScopedRelayStopper stopper(relays);
  prismd::AuditLedger ledger(temp_dir.path / "audit");

  const prismd::ProfileRecord p1 =
      store.CreateProfile("DetOne", "anc-win-01", "chromium");
  Require(ledger.Append("profile.create", p1.id).seq == 1,
          "determinism audit append should succeed");

  prismd::ProxyRelayConfig cfg{};
  cfg.profile_id = p1.id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 18416;
  Require(relays.StartRelay(cfg).has_value(),
          "determinism relay start should succeed");

  const prismd::SecurityPostureReport first =
      prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);
  const std::string first_json = prismd::SecurityPostureToJson(first);

  for (int i = 0; i < 5; ++i) {
    const prismd::SecurityPostureReport next =
        prismd::EvaluateSecurityPosture(store, relays, ledger, data_dir);
    Require(SecurityReportsEqual(first, next),
            "repeated EvaluateSecurityPosture must produce identical reports");
    Require(prismd::SecurityPostureToJson(next) == first_json,
            "repeated SecurityPostureToJson must be byte-for-byte identical");
  }
}

void TestMemorySafetyAuditEmptyStores() {
  ScopedTempDir temp_dir("memory_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;

  const prismd::MemorySafetyAuditReport report =
      prismd::BuildMemorySafetyAudit(store, snapshots, relays);
  VerifyMemorySafetyInvariants(report);

  Require(report.status == "ok", "empty memory audit status should be ok");
  Require(report.bounded_limits_ok,
          "empty memory audit bounded_limits_ok should be true");
  Require(report.active_profiles == 0, "empty active_profiles should be 0");
  Require(report.total_snapshots == 0, "empty total_snapshots should be 0");
  Require(report.active_relays == 0, "empty active_relays should be 0");

  Require(report.invariants[1].detail == "active_profiles=0 limit=10000",
          "empty profile capacity detail mismatch");
  Require(report.invariants[2].detail == "total_snapshots=0 limit=100000",
          "empty snapshot capacity detail mismatch");
  Require(report.invariants[3].detail == "active_relays=0 limit=1000",
          "empty relay capacity detail mismatch");

  const std::string expected_json =
      R"({"status":"ok","cpp_standard":"C++20","raii_enforced":true,"werror_clean":true,"bounded_limits_ok":true,"active_profiles":0,"total_snapshots":0,"active_relays":0,"invariants":[{"id":"RAII_OWNERSHIP_DISCIPLINE","satisfied":true,"detail":"RAII ownership, scoped locks, and smart pointers enforced across daemon modules"},{"id":"BOUNDED_PROFILE_CAPACITY","satisfied":true,"detail":"active_profiles=0 limit=10000"},{"id":"BOUNDED_SNAPSHOT_CAPACITY","satisfied":true,"detail":"total_snapshots=0 limit=100000"},{"id":"BOUNDED_RELAY_CAPACITY","satisfied":true,"detail":"active_relays=0 limit=1000"}]})";
  Require(prismd::MemorySafetyAuditToJson(report) == expected_json,
          "empty MemorySafetyAuditToJson should match exact canonical JSON");
}

void TestMemorySafetyAuditPopulatedAndLifecycleInvariants() {
  ScopedTempDir temp_dir("memory_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  ScopedRelayStopper stopper(relays);

  const prismd::ProfileRecord p1 =
      store.CreateProfile("MemOne", "anc-win-01", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("MemTwo", "anc-mac-01", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("MemThree", "anc-lin-01", "chromium");

  Require(snapshots.CreateSnapshot(p1, "s1").has_value(),
          "p1 snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "s2").has_value(),
          "p1 snapshot 2 should succeed");
  Require(snapshots.CreateSnapshot(p2, "s3").has_value(),
          "p2 snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p3, "s4").has_value(),
          "p3 snapshot 1 should succeed");

  prismd::ProxyRelayConfig r1{};
  r1.profile_id = p1.id;
  r1.upstream_scheme = "http";
  r1.upstream_host = "127.0.0.1";
  r1.upstream_port = 18417;

  prismd::ProxyRelayConfig r2{};
  r2.profile_id = p2.id;
  r2.upstream_scheme = "socks5";
  r2.upstream_host = "127.0.0.1";
  r2.upstream_port = 18418;

  Require(relays.StartRelay(r1).has_value(), "relay r1 should start");
  Require(relays.StartRelay(r2).has_value(), "relay r2 should start");

  const prismd::MemorySafetyAuditReport before_delete =
      prismd::BuildMemorySafetyAudit(store, snapshots, relays);
  VerifyMemorySafetyInvariants(before_delete);
  Require(before_delete.active_profiles == 3,
          "before delete active_profiles should be 3");
  Require(before_delete.total_snapshots == 4,
          "before delete total_snapshots should be 4");
  Require(before_delete.active_relays == 2,
          "before delete active_relays should be 2");

  // Delete p3 (which owned snapshot s4) and stop one relay.
  Require(store.DeleteProfile(p3.id), "deleting p3 should succeed");
  Require(relays.StopRelay(p2.id), "stopping p2 relay should succeed");

  const prismd::MemorySafetyAuditReport after_delete =
      prismd::BuildMemorySafetyAudit(store, snapshots, relays);
  VerifyMemorySafetyInvariants(after_delete);
  Require(after_delete.active_profiles == 2,
          "active_profiles should exclude deleted p3");
  Require(after_delete.total_snapshots == 3,
          "total_snapshots should count snapshots of remaining active profiles "
          "(3)");
  Require(after_delete.active_relays == 1,
          "active_relays should drop to 1 after stopping p2 relay");

  const prismd::SafetyInvariant* prof_inv =
      FindInvariant(after_delete, "BOUNDED_PROFILE_CAPACITY");
  const prismd::SafetyInvariant* snap_inv =
      FindInvariant(after_delete, "BOUNDED_SNAPSHOT_CAPACITY");
  const prismd::SafetyInvariant* relay_inv =
      FindInvariant(after_delete, "BOUNDED_RELAY_CAPACITY");
  Require(prof_inv != nullptr &&
              prof_inv->detail == "active_profiles=2 limit=10000",
          "profile capacity detail should reflect 2 active profiles");
  Require(snap_inv != nullptr &&
              snap_inv->detail == "total_snapshots=3 limit=100000",
          "snapshot capacity detail should reflect 3 total snapshots");
  Require(relay_inv != nullptr &&
              relay_inv->detail == "active_relays=1 limit=1000",
          "relay capacity detail should reflect 1 active relay");

  // Stop remaining relays and verify active_relays == 0.
  relays.StopAll();
  const prismd::MemorySafetyAuditReport after_stop_all =
      prismd::BuildMemorySafetyAudit(store, snapshots, relays);
  VerifyMemorySafetyInvariants(after_stop_all);
  Require(after_stop_all.active_relays == 0,
          "active_relays should be 0 after StopAll");
  Require(after_stop_all.invariants[3].detail == "active_relays=0 limit=1000",
          "relay invariant detail should update to 0");
}

void TestMemorySafetyAuditToJsonEscapingAndWarningState() {
  // Empty invariants array and all-false booleans.
  prismd::MemorySafetyAuditReport empty_inv{};
  empty_inv.status = "warning";
  empty_inv.cpp_standard = "C++20";
  empty_inv.raii_enforced = false;
  empty_inv.werror_clean = false;
  empty_inv.bounded_limits_ok = false;
  empty_inv.active_profiles = 0;
  empty_inv.total_snapshots = 0;
  empty_inv.active_relays = 0;

  Require(
      prismd::MemorySafetyAuditToJson(empty_inv) ==
          R"({"status":"warning","cpp_standard":"C++20","raii_enforced":false,"werror_clean":false,"bounded_limits_ok":false,"active_profiles":0,"total_snapshots":0,"active_relays":0,"invariants":[]})",
      "MemorySafetyAuditToJson should serialize empty invariants and false "
      "booleans");

  // Full escaping across status, cpp_standard, invariant id/detail, embedded
  // NUL, low control chars, UTF-8 passthrough, and multiple invariants.
  prismd::MemorySafetyAuditReport escaped{};
  escaped.status = "warn\"\\";
  escaped.cpp_standard = "C++\t20";
  escaped.raii_enforced = true;
  escaped.werror_clean = false;
  escaped.bounded_limits_ok = false;
  escaped.active_profiles = 10001;
  escaped.total_snapshots = 100001;
  escaped.active_relays = 1001;

  std::string detail = "cap\"\\b\bf\fn\nr\rt\t";
  detail.push_back('\0');
  detail.push_back('\x02');
  detail.push_back('\x1f');
  detail.append("utf8:\xE2\x9C\x93");

  escaped.invariants.push_back(
      prismd::SafetyInvariant{"INV\"\r\\A", false, detail});
  escaped.invariants.push_back(
      prismd::SafetyInvariant{"INV_B", true, "within_bounds"});

  const std::string expected =
      std::string(
          R"({"status":"warn\"\\","cpp_standard":"C++\t20","raii_enforced":true,"werror_clean":false,"bounded_limits_ok":false,"active_profiles":10001,"total_snapshots":100001,"active_relays":1001,"invariants":[{"id":"INV\"\r\\A","satisfied":false,"detail":"cap\"\\b\bf\fn\nr\rt\t\u0000\u0002\u001futf8:)") +
      "\xE2\x9C\x93" +
      R"("},{"id":"INV_B","satisfied":true,"detail":"within_bounds"}]})";

  Require(prismd::MemorySafetyAuditToJson(escaped) == expected,
          "MemorySafetyAuditToJson must escape all control chars, embedded "
          "NUL, and preserve UTF-8");
}

void TestMemorySafetyAuditDeterminism() {
  ScopedTempDir temp_dir("memory_determinism");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  prismd::ProxyRelayManager relays;
  ScopedRelayStopper stopper(relays);

  const prismd::ProfileRecord p1 =
      store.CreateProfile("DetMem", "anc-win-01", "chromium");
  Require(snapshots.CreateSnapshot(p1, "snap-det").has_value(),
          "determinism snapshot should succeed");

  prismd::ProxyRelayConfig cfg{};
  cfg.profile_id = p1.id;
  cfg.upstream_scheme = "http";
  cfg.upstream_host = "127.0.0.1";
  cfg.upstream_port = 18419;
  Require(relays.StartRelay(cfg).has_value(),
          "determinism relay should start");

  const prismd::MemorySafetyAuditReport first =
      prismd::BuildMemorySafetyAudit(store, snapshots, relays);
  const std::string first_json = prismd::MemorySafetyAuditToJson(first);

  for (int i = 0; i < 5; ++i) {
    const prismd::MemorySafetyAuditReport next =
        prismd::BuildMemorySafetyAudit(store, snapshots, relays);
    Require(MemoryReportsEqual(first, next),
            "repeated BuildMemorySafetyAudit must produce identical reports");
    Require(prismd::MemorySafetyAuditToJson(next) == first_json,
            "repeated MemorySafetyAuditToJson must be byte-for-byte identical");
  }
}

}  // namespace

int main() {
  TestSecurityPostureEmptyStoresCleanAndMissingDir();
  TestSecurityPosturePopulatedAndRelayBindingTransitions();
  TestSecurityPostureAllPenaltyCombinationsAndGrades();
  TestSecurityPostureToJsonEscapingAndEdgeCases();
  TestSecurityPostureDeterminism();

  TestMemorySafetyAuditEmptyStores();
  TestMemorySafetyAuditPopulatedAndLifecycleInvariants();
  TestMemorySafetyAuditToJsonEscapingAndWarningState();
  TestMemorySafetyAuditDeterminism();

  std::cout
      << R"({"suite":"prismd_security_posture_and_memory_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
