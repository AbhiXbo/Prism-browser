// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Proxy Relay Health Evaluator and Fleet
// Audit Timeline

#include <unistd.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "audit_ledger.h"
#include "crypto_vault.h"
#include "fleet_timeline.h"
#include "relay_health.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

bool IsLowerHex(const std::string& value, std::size_t expected_len) {
  if (value.size() != expected_len) {
    return false;
  }
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    const bool is_digit = (uch >= '0' && uch <= '9');
    const bool is_lower_hex = (uch >= 'a' && uch <= 'f');
    if (!is_digit && !is_lower_hex) {
      return false;
    }
  }
  return true;
}

class ScopedTempDir {
 public:
  explicit ScopedTempDir(const std::string& suffix) {
    static std::size_t counter = 0;
    ++counter;
    path_ = std::filesystem::temp_directory_path() /
            ("prismd_test_rh_tl_harden_" + std::to_string(::getpid()) + "_" +
             std::to_string(counter) + "_" + suffix);
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
    std::filesystem::create_directories(path_, ec);
    Require(!ec && std::filesystem::exists(path_),
            "failed to create temporary test directory");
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

prismd::ProfileRecord MakeProfile(const std::string& id,
                                  const std::string& name,
                                  const std::string& anchor_id,
                                  bool deleted = false,
                                  const std::string& engine_flavor = "chromium") {
  prismd::ProfileRecord rec;
  rec.id = id;
  rec.name = name;
  rec.anchor_id = anchor_id;
  rec.engine_flavor = engine_flavor;
  rec.created_at = "2026-12-08T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 uint16_t local_port,
                                 const std::string& upstream_scheme,
                                 bool authenticated,
                                 const std::string& local_host = "127.0.0.1",
                                 const std::string& upstream_host = "proxy.example.net",
                                 uint16_t upstream_port = 8080) {
  prismd::ProxyRelayInfo info;
  info.profile_id = profile_id;
  info.local_host = local_host;
  info.local_port = local_port;
  info.upstream_scheme = upstream_scheme;
  info.upstream_host = upstream_host;
  info.upstream_port = upstream_port;
  info.authenticated = authenticated;
  return info;
}

struct RawLedgerRow {
  uint64_t seq = 0;
  std::string timestamp_utc;
  std::string event;
  std::string detail;
};

std::vector<std::string> WriteHashChainedLedger(
    const std::filesystem::path& data_dir,
    const std::vector<RawLedgerRow>& rows) {
  const std::filesystem::path log_path = data_dir / "audit_ledger.log";
  std::ofstream out(log_path, std::ios::out | std::ios::binary | std::ios::trunc);
  Require(out.is_open(), "failed to open audit_ledger.log for writing");

  std::vector<std::string> hashes;
  hashes.reserve(rows.size());
  std::string prev_hash = "GENESIS";

  for (const RawLedgerRow& row : rows) {
    std::string payload;
    payload.append(prev_hash);
    payload.push_back('|');
    payload.append(std::to_string(row.seq));
    payload.push_back('|');
    payload.append(row.timestamp_utc);
    payload.push_back('|');
    payload.append(row.event);
    payload.push_back('|');
    payload.append(row.detail);

    const std::string hash = prismd::Sha256Hex(payload);
    Require(IsLowerHex(hash, 64), "computed SHA-256 hash must be 64 lower hex");

    out << row.seq << '\t' << row.timestamp_utc << '\t' << row.event << '\t'
        << row.detail << '\t' << prev_hash << '\t' << hash << '\n';
    prev_hash = hash;
    hashes.push_back(hash);
  }
  out.flush();
  Require(out.good(), "failed to flush audit_ledger.log");
  return hashes;
}

void TestEmptyRelayPoolsAndLedgers() {
  // 1. Empty relay pool with empty profile list
  {
    const prismd::RelayHealthReport report = prismd::EvaluateRelayHealth({}, {});
    Require(report.status == "healthy",
            "empty relay pool + empty profiles should be healthy");
    Require(report.total_relays == 0, "total_relays should be 0");
    Require(report.healthy_relays == 0, "healthy_relays should be 0");
    Require(report.orphaned_relays == 0, "orphaned_relays should be 0");
    Require(report.authenticated_relays == 0,
            "authenticated_relays should be 0");
    Require(report.unauthenticated_relays == 0,
            "unauthenticated_relays should be 0");
    Require(report.port_conflicts == 0, "port_conflicts should be 0");
    Require(report.by_scheme.empty(), "by_scheme should be empty");
    Require(report.issues.empty(), "issues should be empty");

    const std::string json = prismd::RelayHealthToJson(report);
    Require(
        json ==
            R"({"status":"healthy","total_relays":0,"healthy_relays":0,"orphaned_relays":0,"authenticated_relays":0,"unauthenticated_relays":0,"port_conflicts":0,"by_scheme":{},"issues":[]})",
        "empty relay pool JSON should match canonical empty representation");
  }

  // 2. Empty relay pool with active and deleted profiles
  {
    const std::vector<prismd::ProfileRecord> profiles = {
        MakeProfile("p-active-1", "Active", "anc-1", false),
        MakeProfile("p-deleted-1", "Deleted", "anc-2", true),
    };
    const prismd::RelayHealthReport report =
        prismd::EvaluateRelayHealth({}, profiles);
    Require(report.status == "healthy",
            "empty relay pool with profiles should remain healthy");
    Require(report.total_relays == 0 && report.issues.empty(),
            "empty relay pool with profiles should have zero relays and issues");
  }

  // 3. Empty AuditLedger across default and boundary limits
  {
    ScopedTempDir tmp("empty_ledger");
    const prismd::AuditLedger ledger(tmp.path());

    const prismd::FleetTimelineReport def = prismd::BuildFleetTimeline(ledger);
    Require(def.total_events == 0 && def.returned_events == 0,
            "empty ledger should report 0 events");
    Require(def.limit == 50, "default limit should be 50");
    Require(def.chain_valid, "empty ledger chain_valid should be true");
    Require(def.events.empty(), "empty ledger events vector should be empty");
    Require(
        prismd::FleetTimelineToJson(def) ==
            R"({"total_events":0,"returned_events":0,"limit":50,"chain_valid":true,"events":[]})",
        "empty timeline JSON should match canonical output");

    const prismd::FleetTimelineReport low =
        prismd::BuildFleetTimeline(ledger, 0);
    Require(low.limit == 1 && low.total_events == 0 && low.returned_events == 0 &&
                low.chain_valid,
            "empty ledger with limit 0 should clamp limit to 1");

    const prismd::FleetTimelineReport high =
        prismd::BuildFleetTimeline(ledger, 99999);
    Require(high.limit == 500 && high.total_events == 0 &&
                high.returned_events == 0 && high.chain_valid,
            "empty ledger with limit 99999 should clamp limit to 500");
  }
}

void TestActiveRelaysAndHardening() {
  // 1. Healthy active relays across normalized schemes and auth modes
  {
    const std::vector<prismd::ProfileRecord> profiles = {
        MakeProfile("prof-1", "One", "anc-1", false),
        MakeProfile("prof-2", "Two", "anc-2", false),
        MakeProfile("prof-3", "Three", "anc-3", false),
        MakeProfile("prof-4", "Four", "anc-4", false),
        MakeProfile("prof-5", "Five", "anc-5", false),
        MakeProfile("prof-6", "Six", "anc-6", false),
    };
    const std::vector<prismd::ProxyRelayInfo> relays = {
        MakeRelay("prof-1", 18101, "HTTP", true),
        MakeRelay("prof-2", 18102, "http", false),
        MakeRelay("prof-3", 18103, "HTTPS", true),
        MakeRelay("prof-4", 18104, "Socks5", false),
        MakeRelay("prof-5", 0, "socks5h", true),
        MakeRelay("prof-6", 0, "", false),
    };

    const prismd::RelayHealthReport report =
        prismd::EvaluateRelayHealth(relays, profiles);
    Require(report.status == "healthy", "active valid relays should be healthy");
    Require(report.total_relays == 6, "total_relays should be 6");
    Require(report.healthy_relays == 6, "healthy_relays should be 6");
    Require(report.orphaned_relays == 0, "orphaned_relays should be 0");
    Require(report.port_conflicts == 0, "port_conflicts should be 0");
    Require(report.authenticated_relays == 3,
            "authenticated_relays should be 3");
    Require(report.unauthenticated_relays == 3,
            "unauthenticated_relays should be 3");
    Require(report.issues.empty(), "no issues expected for healthy active pool");
    Require(report.by_scheme.size() == 5, "expected 5 scheme buckets");
    Require(report.by_scheme.at("http") == 2, "http bucket should be 2");
    Require(report.by_scheme.at("https") == 1, "https bucket should be 1");
    Require(report.by_scheme.at("socks5") == 1, "socks5 bucket should be 1");
    Require(report.by_scheme.at("socks5h") == 1, "socks5h bucket should be 1");
    Require(report.by_scheme.at("unknown") == 1, "unknown bucket should be 1");
  }

  // 2. Hardening against invalid schemes, hosts, profile IDs, orphans, and
  // 3-way port conflicts + credential redaction
  {
    const std::vector<prismd::ProfileRecord> profiles = {
        MakeProfile("p-ok", "OK", "anc-1", false),
        MakeProfile("p-conflict-a", "CA", "anc-2", false),
        MakeProfile("p-conflict-b", "CB", "anc-3", false),
        MakeProfile("p-bad-fields", "BF", "anc-4", false),
        MakeProfile("p-deleted", "Del", "anc-5", true),
    };

    std::string bad_profile_id = "http://alice:SuperSecretPass@relay.local/p";
    bad_profile_id.push_back('\x07');

    const std::vector<prismd::ProxyRelayInfo> relays = {
        MakeRelay("p-ok", 18200, "http", true),
        MakeRelay("p-conflict-a", 18250, "socks5", true),
        MakeRelay("p-conflict-b", 18250, "socks5", false),
        MakeRelay("p-deleted", 18250, "http", false),
        MakeRelay("p-bad-fields", 18260, "9bad scheme", true,
                  "127.0.0.1/bad", "user:secret@proxy.bad"),
        MakeRelay(bad_profile_id, 18270, "https", false),
    };

    const prismd::RelayHealthReport report =
        prismd::EvaluateRelayHealth(relays, profiles);

    Require(report.status == "degraded",
            "pool with conflicts/orphans/invalid fields must be degraded");
    Require(report.total_relays == 6, "total_relays should be 6");
    Require(report.healthy_relays == 1, "only p-ok relay should be healthy");
    Require(report.orphaned_relays == 2,
            "p-deleted and invalid profile_id relays should be orphaned");
    Require(report.port_conflicts == 3,
            "3-way shared port 18250 should yield 3 port_conflicts");
    Require(report.by_scheme.at("invalid") == 1,
            "invalid scheme should be bucketed under invalid");

    bool saw_invalid_scheme = false;
    bool saw_invalid_upstream = false;
    bool saw_invalid_local = false;
    bool saw_invalid_profile_id = false;
    bool saw_3way_conflict = false;

    for (const prismd::RelayHealthIssue& issue : report.issues) {
      if (issue.profile_id == "p-bad-fields" && issue.code == "INVALID_SCHEME") {
        saw_invalid_scheme = true;
      }
      if (issue.profile_id == "p-bad-fields" &&
          issue.code == "INVALID_UPSTREAM_HOST") {
        saw_invalid_upstream = true;
      }
      if (issue.profile_id == "p-bad-fields" &&
          issue.code == "INVALID_LOCAL_HOST") {
        saw_invalid_local = true;
      }
      if (issue.code == "INVALID_PROFILE_ID") {
        saw_invalid_profile_id = true;
        Require(issue.profile_id.find("alice") == std::string::npos &&
                    issue.profile_id.find("SuperSecretPass") == std::string::npos,
                "INVALID_PROFILE_ID issue must redact embedded credentials");
      }
      if (issue.code == "PORT_CONFLICT" &&
          issue.detail == "Local port 18250 is shared by 3 relays.") {
        saw_3way_conflict = true;
      }
    }

    Require(saw_invalid_scheme, "expected INVALID_SCHEME issue");
    Require(saw_invalid_upstream, "expected INVALID_UPSTREAM_HOST issue");
    Require(saw_invalid_local, "expected INVALID_LOCAL_HOST issue");
    Require(saw_invalid_profile_id, "expected INVALID_PROFILE_ID issue");
    Require(saw_3way_conflict, "expected 3-way PORT_CONFLICT detail");

    const std::string json = prismd::RelayHealthToJson(report);
    Require(json.find("SuperSecretPass") == std::string::npos &&
                json.find("user:secret@") == std::string::npos,
            "RelayHealthToJson must never leak embedded credentials");
  }
}

void TestFleetTimelineMixedTimestamps() {
  ScopedTempDir tmp("mixed_timestamps");

  // Valid hash-chained ledger containing mixed / non-monotonic timestamps:
  // UTC Z, fractional seconds, positive/negative timezone offsets, clock skew.
  const std::vector<RawLedgerRow> rows = {
      {1, "2026-12-08T10:00:00Z", "profile.create", "created p-1"},
      {2, "2025-12-31T23:59:59.999Z", "proxy.bind", "clock skew backward"},
      {3, "2026-06-15T14:30:00+05:30", "anchor.bind", "ist offset timestamp"},
      {4, "2024-02-29T00:00:00-08:00", "snapshot.take", "leap day negative offset"},
      {5, "2026-12-08T10:00:00.000001Z", "profile.launch", "sub-millisecond utc"},
  };

  const std::vector<std::string> hashes = WriteHashChainedLedger(tmp.path(), rows);
  const prismd::AuditLedger ledger(tmp.path());

  const prismd::FleetTimelineReport full = prismd::BuildFleetTimeline(ledger, 50);
  Require(full.chain_valid,
          "hash-chained ledger with mixed timestamps must verify as valid");
  Require(full.total_events == 5, "total_events should be 5");
  Require(full.returned_events == 5, "returned_events should be 5");
  Require(full.limit == 50, "limit should be 50");
  Require(full.events.size() == 5, "events size should be 5");

  // Timeline must preserve reverse sequence order (5 -> 1) without re-sorting
  // by skewed timestamps, and keep exact timestamp strings verbatim.
  for (std::size_t i = 0; i < rows.size(); ++i) {
    const std::size_t src_idx = rows.size() - 1 - i;
    const prismd::TimelineEvent& ev = full.events[i];
    const RawLedgerRow& src = rows[src_idx];
    Require(ev.index == static_cast<std::size_t>(src.seq),
            "mixed-timestamp timeline must stay in reverse seq order");
    Require(ev.timestamp == src.timestamp_utc,
            "mixed timestamp string must be preserved verbatim");
    Require(ev.event_type == src.event, "event_type must match");
    Require(ev.detail == src.detail, "detail must match");
    Require(ev.hash_prefix == hashes[src_idx].substr(0, 16),
            "hash_prefix must match first 16 chars of entry SHA-256 hash");
  }

  // Partial limit on mixed-timestamp ledger
  const prismd::FleetTimelineReport top3 = prismd::BuildFleetTimeline(ledger, 3);
  Require(top3.chain_valid, "top3 chain_valid should be true");
  Require(top3.total_events == 5 && top3.returned_events == 3 && top3.limit == 3,
          "top3 counts and limit should match");
  Require(top3.events.size() == 3 && top3.events[0].index == 5 &&
              top3.events[1].index == 4 && top3.events[2].index == 3,
          "top3 must return newest 3 sequence entries");

  // Tampering with a single timestamp byte invalidates chain_valid
  {
    const std::filesystem::path log_path = tmp.path() / "audit_ledger.log";
    std::string content;
    {
      std::ifstream in(log_path, std::ios::in | std::ios::binary);
      Require(in.is_open(), "failed to open ledger for timestamp tamper");
      std::ostringstream oss;
      oss << in.rdbuf();
      content = oss.str();
    }
    const std::string needle = "2026-06-15T14:30:00+05:30";
    const std::size_t pos = content.find(needle);
    Require(pos != std::string::npos, "expected mixed timestamp in log file");
    content.replace(pos, needle.size(), "2026-06-15T14:30:01+05:30");

    std::ofstream out(log_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    Require(out.is_open(), "failed to write tampered ledger");
    out << content;
    out.flush();
  }

  const prismd::AuditLedger tampered(tmp.path());
  const prismd::FleetTimelineReport tampered_report =
      prismd::BuildFleetTimeline(tampered, 10);
  Require(!tampered_report.chain_valid,
          "tampered timestamp must invalidate chain_valid");
  Require(prismd::FleetTimelineToJson(tampered_report)
                  .find("\"chain_valid\":false") != std::string::npos,
          "tampered timeline JSON must contain chain_valid:false");
}

void TestSpecialCharacterJsonEscaping() {
  // 1. RelayHealthToJson special character escaping & credential redaction
  {
    prismd::RelayHealthReport report{};
    report.status = "deg\"\\raded\n";
    report.total_relays = 2;
    report.healthy_relays = 1;
    report.orphaned_relays = 1;
    report.authenticated_relays = 1;
    report.unauthenticated_relays = 1;
    report.port_conflicts = 0;

    std::string scheme_key = "s\"\\c\t";
    scheme_key.push_back('\x01');
    report.by_scheme[scheme_key] = 2;

    std::string issue_detail = "quote\"slash\\ctrl:\b\f\n\r\t";
    issue_detail.push_back('\0');
    issue_detail.push_back('\x1f');
    issue_detail.push_back('\x7f');
    issue_detail.append(" url=https://bob:topsecret@relay.example:8443/v1");

    report.issues.push_back(prismd::RelayHealthIssue{
        "prof\"\\<1>",
        "ERR\"\\CODE",
        issue_detail,
    });

    const std::string json = prismd::RelayHealthToJson(report);
    const std::string expected =
        R"({"status":"deg\"\\raded\n","total_relays":2,"healthy_relays":1,"orphaned_relays":1,"authenticated_relays":1,"unauthenticated_relays":1,"port_conflicts":0,"by_scheme":{"s\"\\c\t\u0001":2},"issues":[{"profile_id":"prof\"\\<1>","code":"ERR\"\\CODE","detail":"quote\"slash\\ctrl:\b\f\n\r\t\u0000\u001f\u007f url=https://relay.example:8443/v1"}]})";
    Require(json == expected,
            "RelayHealthToJson must accurately escape quotes, backslashes, "
            "NUL/control/DEL bytes, and redact embedded credentials");
  }

  // 2. FleetTimelineToJson direct special character escaping
  {
    prismd::FleetTimelineReport report{};
    report.total_events = 1;
    report.returned_events = 1;
    report.limit = 10;
    report.chain_valid = true;

    prismd::TimelineEvent ev{};
    ev.index = 7;
    ev.timestamp = "2026-12-08T12:00:00Z\"\\";
    ev.event_type = "evt\"\\\t\n";
    ev.detail = "msg\"\\\b\f\n\r\t";
    ev.detail.push_back('\0');
    ev.detail.push_back('\x02');
    ev.detail.push_back('\x1f');
    ev.detail.append(" café");
    ev.hash_prefix = "0123456789abcdef";
    report.events.push_back(ev);

    const std::string json = prismd::FleetTimelineToJson(report);
    const std::string expected =
        std::string(
            R"({"total_events":1,"returned_events":1,"limit":10,"chain_valid":true,"events":[{"index":7,"timestamp":"2026-12-08T12:00:00Z\"\\","event_type":"evt\"\\\t\n","detail":"msg\"\\\b\f\n\r\t\u0000\u0002\u001f )") +
        "café" + R"(","hash_prefix":"0123456789abcdef"}]})";
    Require(json == expected,
            "FleetTimelineToJson must accurately escape quotes, backslashes, "
            "NUL, and control characters while preserving UTF-8");
  }

  // 3. End-to-end AuditLedger -> BuildFleetTimeline -> FleetTimelineToJson
  // with quotes, backslashes, and control characters
  {
    ScopedTempDir tmp("special_chars_e2e");
    prismd::AuditLedger ledger(tmp.path());

    std::string detail = R"(path="C:\Users\prism\vault" ctrl:)";
    detail.push_back('\x01');
    detail.push_back('\b');
    detail.push_back('\f');
    const prismd::AuditEntry entry =
        ledger.Append(R"(event."quoted"\type)", detail);
    Require(entry.seq == 1, "appended special-char entry should have seq 1");

    const prismd::FleetTimelineReport report =
        prismd::BuildFleetTimeline(ledger, 5);
    Require(report.chain_valid,
            "ledger with special characters must remain chain_valid");
    const std::string json = prismd::FleetTimelineToJson(report);

    Require(json.find(R"("event_type":"event.\"quoted\"\\type")") !=
                std::string::npos,
            "end-to-end timeline JSON must escape event_type quotes/slashes");
    for (const char ch : entry.detail) {
      const unsigned char uch = static_cast<unsigned char>(ch);
      Require(uch >= 0x20U && uch != 0x7FU,
              "AuditLedger::SanitizeField must leave zero raw control bytes");
    }
    Require(
        json.find(
            R"("detail":"path=\"C:\\Users\\prism\\vault\" ctrl:   ")") !=
            std::string::npos,
        "end-to-end timeline JSON must preserve escaped quotes/slashes with sanitized control bytes");
  }
}

void TestDeterminism() {
  // 1. RelayHealth determinism across input permutations and repeated calls
  {
    const std::vector<prismd::ProfileRecord> profiles_a = {
        MakeProfile("p-alpha", "Alpha", "anc-1", false),
        MakeProfile("p-beta", "Beta", "anc-2", false),
        MakeProfile("p-gamma", "Gamma", "anc-3", false),
        MakeProfile("p-del", "Deleted", "anc-4", true),
    };
    const std::vector<prismd::ProfileRecord> profiles_b(profiles_a.rbegin(),
                                                        profiles_a.rend());

    const std::vector<prismd::ProxyRelayInfo> relays_a = {
        MakeRelay("p-alpha", 19101, "HTTP", true),
        MakeRelay("p-beta", 19102, "socks5", false),
        MakeRelay("p-gamma", 19102, "HTTPS", true),
        MakeRelay("p-del", 19103, "http", false),
        MakeRelay("p-missing", 19104, "", true),
        MakeRelay("p-alpha", 19105, "bad scheme!", false),
    };
    std::vector<prismd::ProxyRelayInfo> relays_b(relays_a.rbegin(),
                                                 relays_a.rend());
    std::vector<prismd::ProxyRelayInfo> relays_c = relays_a;
    std::rotate(relays_c.begin(), relays_c.begin() + 2, relays_c.end());

    const std::string json_a1 =
        prismd::RelayHealthToJson(prismd::EvaluateRelayHealth(relays_a, profiles_a));
    const std::string json_a2 =
        prismd::RelayHealthToJson(prismd::EvaluateRelayHealth(relays_a, profiles_a));
    const std::string json_b =
        prismd::RelayHealthToJson(prismd::EvaluateRelayHealth(relays_b, profiles_b));
    const std::string json_c =
        prismd::RelayHealthToJson(prismd::EvaluateRelayHealth(relays_c, profiles_b));

    Require(json_a1 == json_a2,
            "repeated EvaluateRelayHealth calls must be byte-for-byte identical");
    Require(json_a1 == json_b,
            "reversed relay/profile ordering must yield identical JSON");
    Require(json_a1 == json_c,
            "rotated relay ordering must yield identical JSON");
  }

  // 2. FleetTimeline determinism across repeated calls and reloaded ledgers
  {
    ScopedTempDir tmp("determinism");
    const std::vector<RawLedgerRow> rows = {
        {1, "2026-01-01T00:00:00Z", "boot", "init"},
        {2, "2026-01-02T01:02:03Z", "profile.create", "p-1"},
        {3, "2025-12-25T12:00:00Z", "relay.bind", "port=18080"},
        {4, "2026-12-08T15:00:00Z", "snapshot.take", "snap-1"},
    };
    WriteHashChainedLedger(tmp.path(), rows);

    const prismd::AuditLedger ledger1(tmp.path());
    const prismd::AuditLedger ledger2(tmp.path());

    const std::vector<std::size_t> limits = {0, 1, 2, 4, 50, 9999};
    for (const std::size_t limit : limits) {
      const std::string j1 =
          prismd::FleetTimelineToJson(prismd::BuildFleetTimeline(ledger1, limit));
      const std::string j2 =
          prismd::FleetTimelineToJson(prismd::BuildFleetTimeline(ledger1, limit));
      const std::string j3 =
          prismd::FleetTimelineToJson(prismd::BuildFleetTimeline(ledger2, limit));

      Require(j1 == j2,
              "repeated BuildFleetTimeline calls must be deterministic");
      Require(j1 == j3,
              "reloaded AuditLedger must produce identical timeline JSON");
    }
  }
}

}  // namespace

int main() {
  TestEmptyRelayPoolsAndLedgers();
  TestActiveRelaysAndHardening();
  TestFleetTimelineMixedTimestamps();
  TestSpecialCharacterJsonEscaping();
  TestDeterminism();

  std::cout << R"({"suite":"prismd_relay_health_and_timeline_hardening","status":"PASS"})"
            << "\n";
  return 0;
}
