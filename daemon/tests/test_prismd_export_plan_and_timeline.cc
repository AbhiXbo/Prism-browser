// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Profile Export Planner and Fleet Audit Timeline

#include <unistd.h>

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
#include "fleet_timeline.h"
#include "profile_export_plan.h"

namespace {

void Require(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << "\n";
    std::exit(1);
  }
}

bool ContainsWarning(const std::vector<std::string>& warnings,
                     const std::string& expected) {
  for (const auto& warning : warnings) {
    if (warning == expected) {
      return true;
    }
  }
  return false;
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
            ("prismd_test_exp_tl_" + std::to_string(::getpid()) + "_" +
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
  rec.created_at = "2026-12-07T00:00:00Z";
  rec.deleted = deleted;
  return rec;
}

prismd::SnapshotRecord MakeSnapshot(const std::string& snapshot_id,
                                    const std::string& profile_id,
                                    const std::string& label) {
  prismd::SnapshotRecord snap;
  snap.snapshot_id = snapshot_id;
  snap.profile_id = profile_id;
  snap.label = label;
  snap.created_at = "2026-12-07T00:00:00Z";
  snap.sha256 =
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  return snap;
}

void TestProfileExportPlanIncludeSnapshotsAndScaling() {
  const prismd::ProfileRecord profile =
      MakeProfile("p-exp-1", "Research Vault", "anc-win-1", false, "chromium");
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("snap-1", "p-exp-1", "baseline"),
      MakeSnapshot("snap-2", "p-exp-1", "logged-in"),
      MakeSnapshot("snap-3", "p-exp-1", "post-audit"),
  };
  const std::vector<std::string> tags = {"finance", "eu-west", "tier1"};
  // tag byte sum: 7 + 7 + 5 = 19

  // Default include_snapshots == true
  const prismd::ProfileExportPlan with_snaps =
      prismd::BuildProfileExportPlan(profile, snapshots, tags, false);

  Require(with_snaps.profile_id == "p-exp-1", "profile_id should match");
  Require(with_snaps.profile_name == "Research Vault",
          "profile_name should match");
  Require(with_snaps.anchor_id == "anc-win-1", "anchor_id should match");
  Require(with_snaps.engine_flavor == "chromium",
          "engine_flavor should match");
  Require(with_snaps.include_snapshots, "default include_snapshots should be true");
  Require(with_snaps.snapshot_count == 3,
          "snapshot_count should equal snapshots.size() when included");
  Require(with_snaps.tag_count == 3, "tag_count should equal tags.size()");
  Require(!with_snaps.has_active_relay, "has_active_relay should be false");
  Require(with_snaps.encryption_cipher == "AES-256-GCM",
          "encryption_cipher should be AES-256-GCM");
  Require(with_snaps.kdf == "PBKDF2-HMAC-SHA256",
          "kdf should be PBKDF2-HMAC-SHA256");
  // 512 base + 19 tag bytes + 3 * 1024 snapshot bytes = 3603
  Require(with_snaps.estimated_payload_bytes == 3603ULL,
          "estimated_payload_bytes should equal 512 + tag_bytes + 3*1024");
  Require(with_snaps.warnings.empty(),
          "clean active profile export with snapshots should have no warnings");

  // include_snapshots == false with existing snapshots
  const prismd::ProfileExportPlan without_snaps =
      prismd::BuildProfileExportPlan(profile, snapshots, tags, false, false);

  Require(!without_snaps.include_snapshots,
          "include_snapshots should be false");
  Require(without_snaps.snapshot_count == 0,
          "snapshot_count should be 0 when include_snapshots is false");
  Require(without_snaps.tag_count == 3, "tag_count should remain 3");
  // 512 base + 19 tag bytes = 531
  Require(without_snaps.estimated_payload_bytes == 531ULL,
          "estimated_payload_bytes should omit snapshot bytes when excluded");
  Require(with_snaps.estimated_payload_bytes -
                  without_snaps.estimated_payload_bytes ==
              3ULL * 1024ULL,
          "snapshot scaling delta should be exactly 1024 bytes per snapshot");
  Require(without_snaps.encryption_cipher == "AES-256-GCM",
          "encryption_cipher should remain AES-256-GCM");
  Require(without_snaps.kdf == "PBKDF2-HMAC-SHA256",
          "kdf should remain PBKDF2-HMAC-SHA256");
  Require(without_snaps.warnings.size() == 1,
          "excluding non-empty snapshots should emit 1 warning");
  Require(ContainsWarning(without_snaps.warnings,
                          "Existing snapshots excluded by export options."),
          "excluded-snapshot warning message should match");

  // Base scaling with zero snapshots and zero tags
  const prismd::ProfileExportPlan empty_extras =
      prismd::BuildProfileExportPlan(profile, {}, {}, false, false);
  Require(empty_extras.snapshot_count == 0, "empty snapshot_count should be 0");
  Require(empty_extras.tag_count == 0, "empty tag_count should be 0");
  Require(empty_extras.estimated_payload_bytes == 512ULL,
          "base estimated_payload_bytes with no tags/snapshots should be 512");
  Require(empty_extras.warnings.empty(),
          "include_snapshots=false with 0 snapshots should emit no warning");
}

void TestProfileExportPlanWarnings() {
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("snap-a", "p-warn", "checkpoint"),
  };
  const std::vector<std::string> tags = {"ops"};

  // Relay-only warning
  const prismd::ProfileRecord active_profile =
      MakeProfile("p-relay", "Relay Profile", "anc-mac-1", false, "gecko");
  const prismd::ProfileExportPlan relay_plan =
      prismd::BuildProfileExportPlan(active_profile, snapshots, tags, true, true);
  Require(relay_plan.has_active_relay, "has_active_relay should be true");
  Require(relay_plan.warnings.size() == 1,
          "relay-only plan should have 1 warning");
  Require(ContainsWarning(
              relay_plan.warnings,
              "Active proxy relay credentials are excluded from encrypted profile bundles."),
          "active relay warning should be present");

  // Deleted-only warning
  const prismd::ProfileRecord deleted_profile =
      MakeProfile("p-del", "Archived", "anc-linux-1", true, "chromium");
  const prismd::ProfileExportPlan deleted_plan =
      prismd::BuildProfileExportPlan(deleted_profile, {}, tags, false, true);
  Require(deleted_plan.warnings.size() == 1,
          "deleted-only plan should have 1 warning");
  Require(ContainsWarning(deleted_plan.warnings, "Profile is marked deleted."),
          "deleted profile warning should be present");

  // All three warnings combined in deterministic order:
  // deleted, active relay, excluded snapshots
  const prismd::ProfileExportPlan all_warnings =
      prismd::BuildProfileExportPlan(deleted_profile, snapshots, tags, true, false);
  Require(all_warnings.warnings.size() == 3,
          "combined scenario should emit all 3 warnings");
  Require(all_warnings.warnings[0] == "Profile is marked deleted.",
          "warning 0 should be deleted warning");
  Require(
      all_warnings.warnings[1] ==
          "Active proxy relay credentials are excluded from encrypted profile bundles.",
      "warning 1 should be active relay warning");
  Require(all_warnings.warnings[2] ==
              "Existing snapshots excluded by export options.",
          "warning 2 should be excluded-snapshot warning");
}

void TestProfileExportPlanToJson() {
  const prismd::ProfileRecord profile =
      MakeProfile("p-json", "Primary", "anc-win-2", true, "chromium");
  const std::vector<prismd::SnapshotRecord> snapshots = {
      MakeSnapshot("s-1", "p-json", "snap1"),
  };
  const std::vector<std::string> tags = {"alpha", "beta"};  // 5 + 4 = 9 bytes

  const prismd::ProfileExportPlan plan =
      prismd::BuildProfileExportPlan(profile, snapshots, tags, true, false);
  const std::string json = prismd::ProfileExportPlanToJson(plan);

  Require(
      json ==
          R"({"profile_id":"p-json","profile_name":"Primary","anchor_id":"anc-win-2","engine_flavor":"chromium","include_snapshots":false,"snapshot_count":0,"tag_count":2,"has_active_relay":true,"estimated_payload_bytes":521,"encryption_cipher":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","warnings":["Profile is marked deleted.","Active proxy relay credentials are excluded from encrypted profile bundles.","Existing snapshots excluded by export options."]})",
      "ProfileExportPlanToJson should match canonical JSON output");

  // Verify JSON escaping for quotes, backslashes, and control characters
  prismd::ProfileExportPlan custom{};
  custom.profile_id = "id\"\\1";
  custom.profile_name = "name\b\f\n\r\t";
  custom.profile_name.push_back('\x07');
  custom.anchor_id = "anc\"x";
  custom.engine_flavor = "chrom\\ium";
  custom.include_snapshots = true;
  custom.snapshot_count = 1;
  custom.tag_count = 0;
  custom.has_active_relay = false;
  custom.estimated_payload_bytes = 1536ULL;
  custom.encryption_cipher = "AES-256-GCM";
  custom.kdf = "PBKDF2-HMAC-SHA256";
  custom.warnings.push_back("warn\"\\\t\x03");

  const std::string escaped = prismd::ProfileExportPlanToJson(custom);
  Require(
      escaped ==
          R"({"profile_id":"id\"\\1","profile_name":"name\b\f\n\r\t\u0007","anchor_id":"anc\"x","engine_flavor":"chrom\\ium","include_snapshots":true,"snapshot_count":1,"tag_count":0,"has_active_relay":false,"estimated_payload_bytes":1536,"encryption_cipher":"AES-256-GCM","kdf":"PBKDF2-HMAC-SHA256","warnings":["warn\"\\\t\u0003"]})",
      "ProfileExportPlanToJson must escape quotes, backslashes, and control chars");
}

void TestFleetTimelineEmptyLedger() {
  ScopedTempDir tmp("empty");
  const prismd::AuditLedger ledger(tmp.path());

  const prismd::FleetTimelineReport report = prismd::BuildFleetTimeline(ledger);

  Require(report.total_events == 0, "empty ledger total_events should be 0");
  Require(report.returned_events == 0,
          "empty ledger returned_events should be 0");
  Require(report.limit == 50, "default timeline limit should be 50");
  Require(report.chain_valid, "empty ledger chain_valid should be true");
  Require(report.events.empty(), "empty ledger events should be empty");

  const std::string json = prismd::FleetTimelineToJson(report);
  Require(
      json ==
          R"({"total_events":0,"returned_events":0,"limit":50,"chain_valid":true,"events":[]})",
      "empty FleetTimelineToJson should match canonical output");
}

void TestFleetTimelinePopulatedOrderingClampingAndHashPrefix() {
  ScopedTempDir tmp("populated");
  prismd::AuditLedger ledger(tmp.path());

  const prismd::AuditEntry e1 =
      ledger.Append("profile.create", "created profile alpha");
  const prismd::AuditEntry e2 =
      ledger.Append("anchor.bind", "bound anc-win-1");
  const prismd::AuditEntry e3 =
      ledger.Append("proxy.bind", "attached socks5 relay");
  const prismd::AuditEntry e4 =
      ledger.Append("snapshot.take", "captured baseline snapshot");
  const prismd::AuditEntry e5 =
      ledger.Append("profile.launch", "started browser session");

  Require(e1.seq == 1 && e2.seq == 2 && e3.seq == 3 && e4.seq == 4 &&
              e5.seq == 5,
          "appended entries should have sequential seq 1..5");

  // Full report with default limit (50): verify reverse-chronological ordering
  const prismd::FleetTimelineReport full = prismd::BuildFleetTimeline(ledger);
  Require(full.total_events == 5, "total_events should be 5");
  Require(full.returned_events == 5, "returned_events should be 5");
  Require(full.limit == 50, "default limit should be 50");
  Require(full.chain_valid, "untampered ledger chain_valid should be true");
  Require(full.events.size() == 5, "events vector should have 5 items");

  const std::vector<prismd::AuditEntry> expected_rev = {e5, e4, e3, e2, e1};
  for (std::size_t i = 0; i < expected_rev.size(); ++i) {
    const prismd::TimelineEvent& ev = full.events[i];
    const prismd::AuditEntry& src = expected_rev[i];
    Require(ev.index == static_cast<std::size_t>(src.seq),
            "timeline events must be in reverse-chronological seq order");
    Require(ev.timestamp == src.timestamp_utc,
            "timeline event timestamp should match audit entry");
    Require(ev.event_type == src.event,
            "timeline event_type should match audit entry");
    Require(ev.detail == src.detail,
            "timeline detail should match audit entry");
    Require(IsLowerHex(ev.hash_prefix, 16),
            "hash_prefix must be a 16-char lowercase hex string");
    Require(ev.hash_prefix == src.hash.substr(0, 16),
            "hash_prefix must match first 16 chars of entry SHA-256 hash");
  }

  // Partial limit (2): returns only the 2 newest events (e5, e4)
  const prismd::FleetTimelineReport top2 =
      prismd::BuildFleetTimeline(ledger, 2);
  Require(top2.total_events == 5, "top2 total_events should still be 5");
  Require(top2.returned_events == 2, "top2 returned_events should be 2");
  Require(top2.limit == 2, "top2 limit should be 2");
  Require(top2.events.size() == 2, "top2 events size should be 2");
  Require(top2.events[0].index == 5 && top2.events[1].index == 4,
          "top2 should contain seq 5 then seq 4");

  // Lower-bound limit clamping: 0 -> 1
  const prismd::FleetTimelineReport clamped_low =
      prismd::BuildFleetTimeline(ledger, 0);
  Require(clamped_low.limit == 1, "limit 0 should clamp to 1");
  Require(clamped_low.total_events == 5,
          "clamped_low total_events should be 5");
  Require(clamped_low.returned_events == 1,
          "clamped_low returned_events should be 1");
  Require(clamped_low.events.size() == 1 && clamped_low.events[0].index == 5,
          "clamped_low should return only the newest event (seq 5)");

  // Upper-bound limit clamping: 9999 -> 500
  const prismd::FleetTimelineReport clamped_high =
      prismd::BuildFleetTimeline(ledger, 9999);
  Require(clamped_high.limit == 500, "limit 9999 should clamp to 500");
  Require(clamped_high.total_events == 5,
          "clamped_high total_events should be 5");
  Require(clamped_high.returned_events == 5,
          "clamped_high returned_events should be 5");
  Require(clamped_high.chain_valid, "clamped_high chain_valid should be true");
}

void TestFleetTimelineTamperedLedger() {
  ScopedTempDir tmp("tampered");
  prismd::AuditLedger ledger(tmp.path());

  const prismd::AuditEntry e1 =
      ledger.Append("profile.create", "initial profile");
  const prismd::AuditEntry e2 =
      ledger.Append("anchor.bind", "bound hardware anchor");
  const prismd::AuditEntry e3 =
      ledger.Append("profile.launch", "launched browser");
  Require(e1.seq == 1 && e2.seq == 2 && e3.seq == 3,
          "three entries should be appended before tampering");
  Require(prismd::BuildFleetTimeline(ledger).chain_valid,
          "untampered ledger should verify as valid");

  // Tamper with audit_ledger.log on disk by altering entry 2's detail text
  const std::filesystem::path log_path = tmp.path() / "audit_ledger.log";
  std::string content;
  {
    std::ifstream in(log_path, std::ios::in | std::ios::binary);
    Require(in.is_open(), "audit_ledger.log should exist on disk");
    std::ostringstream oss;
    oss << in.rdbuf();
    content = oss.str();
  }

  const std::string needle = "bound hardware anchor";
  const std::size_t pos = content.find(needle);
  Require(pos != std::string::npos,
          "expected entry detail should be present in audit_ledger.log");
  content.replace(pos, needle.size(), "TAMPERED hardware anchor");

  {
    std::ofstream out(log_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    Require(out.is_open(), "failed to open audit_ledger.log for tampering");
    out << content;
  }

  // Live ledger detects disk tampering via VerifyChain()
  const prismd::FleetTimelineReport live_report =
      prismd::BuildFleetTimeline(ledger, 10);
  Require(!live_report.chain_valid,
          "tampered ledger file must produce chain_valid == false on live ledger");
  Require(live_report.total_events == 3,
          "live tampered report should still reflect 3 events");
  Require(live_report.returned_events == 3,
          "live tampered report should return 3 events");

  // Reloaded ledger from tampered file also reports chain_valid == false
  const prismd::AuditLedger reloaded(tmp.path());
  const prismd::FleetTimelineReport reloaded_report =
      prismd::BuildFleetTimeline(reloaded, 10);
  Require(!reloaded_report.chain_valid,
          "reloaded tampered ledger must produce chain_valid == false");
  Require(reloaded_report.total_events == 3,
          "reloaded tampered ledger should parse all 3 events");
  Require(reloaded_report.events[0].index == 3 &&
              reloaded_report.events[1].index == 2 &&
              reloaded_report.events[2].index == 1,
          "reloaded tampered timeline should preserve reverse-chronological order");
  Require(reloaded_report.events[1].detail == "TAMPERED hardware anchor",
          "reloaded tampered event should reflect mutated detail");

  const std::string json = prismd::FleetTimelineToJson(reloaded_report);
  Require(json.find("\"chain_valid\":false") != std::string::npos,
          "tampered FleetTimelineToJson must serialize chain_valid as false");

  // Structurally malformed ledger file also reports chain_valid == false
  {
    std::ofstream out(log_path,
                      std::ios::out | std::ios::binary | std::ios::trunc);
    Require(out.is_open(), "failed to open audit_ledger.log for corruption");
    out << "corrupted-line-without-tabs\n";
  }
  const prismd::AuditLedger corrupted(tmp.path());
  const prismd::FleetTimelineReport corrupted_report =
      prismd::BuildFleetTimeline(corrupted, 10);
  Require(!corrupted_report.chain_valid,
          "corrupted ledger file must produce chain_valid == false");
}

void TestFleetTimelineToJsonFormattingAndEscaping() {
  ScopedTempDir tmp("json");
  prismd::AuditLedger ledger(tmp.path());

  const prismd::AuditEntry e1 = ledger.Append("profile.create", "first");
  const prismd::AuditEntry e2 = ledger.Append("profile.export", "second");

  const prismd::FleetTimelineReport report =
      prismd::BuildFleetTimeline(ledger, 10);
  const std::string json = prismd::FleetTimelineToJson(report);

  const std::string expected =
      "{\"total_events\":2,\"returned_events\":2,\"limit\":10,"
      "\"chain_valid\":true,\"events\":["
      "{\"index\":2,\"timestamp\":\"" +
      e2.timestamp_utc +
      "\",\"event_type\":\"profile.export\",\"detail\":\"second\","
      "\"hash_prefix\":\"" +
      e2.hash.substr(0, 16) +
      "\"},"
      "{\"index\":1,\"timestamp\":\"" +
      e1.timestamp_utc +
      "\",\"event_type\":\"profile.create\",\"detail\":\"first\","
      "\"hash_prefix\":\"" +
      e1.hash.substr(0, 16) + "\"}]}";
  Require(json == expected,
          "populated FleetTimelineToJson should match canonical JSON output");

  // Verify JSON escaping of quotes, backslashes, and control characters
  prismd::FleetTimelineReport custom{};
  custom.total_events = 1;
  custom.returned_events = 1;
  custom.limit = 1;
  custom.chain_valid = false;

  prismd::TimelineEvent ev{};
  ev.index = 42;
  ev.timestamp = "2026-12-07T12:00:00Z";
  ev.event_type = "evt\"\\type\n";
  ev.detail = "det\b\f\n\r\t";
  ev.detail.push_back('\x05');
  ev.hash_prefix = "0123456789abcdef";
  custom.events.push_back(ev);

  const std::string escaped = prismd::FleetTimelineToJson(custom);
  Require(
      escaped ==
          R"({"total_events":1,"returned_events":1,"limit":1,"chain_valid":false,"events":[{"index":42,"timestamp":"2026-12-07T12:00:00Z","event_type":"evt\"\\type\n","detail":"det\b\f\n\r\t\u0005","hash_prefix":"0123456789abcdef"}]})",
      "FleetTimelineToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestProfileExportPlanIncludeSnapshotsAndScaling();
  TestProfileExportPlanWarnings();
  TestProfileExportPlanToJson();

  TestFleetTimelineEmptyLedger();
  TestFleetTimelinePopulatedOrderingClampingAndHashPrefix();
  TestFleetTimelineTamperedLedger();
  TestFleetTimelineToJsonFormattingAndEscaping();

  std::cout << R"({"suite":"prismd_export_plan_and_timeline","status":"PASS"})"
            << "\n";
  return 0;
}
