// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Profile Clone Planner and Proxy Relay Health Evaluator

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "profile_clone_plan.h"
#include "relay_health.h"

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

prismd::AnchorSummary MakeAnchor(const std::string& anchor_id,
                                 const std::string& os_family,
                                 const std::string& gpu_renderer = "NVIDIA RTX 4070") {
  prismd::AnchorSummary anchor;
  anchor.anchor_id = anchor_id;
  anchor.os_family = os_family;
  anchor.gpu_renderer = gpu_renderer;
  anchor.timezone = "UTC";
  return anchor;
}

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

prismd::ProxyRelayInfo MakeRelay(const std::string& profile_id,
                                 uint16_t local_port,
                                 const std::string& upstream_scheme,
                                 bool authenticated) {
  prismd::ProxyRelayInfo info;
  info.profile_id = profile_id;
  info.local_host = "127.0.0.1";
  info.local_port = local_port;
  info.upstream_scheme = upstream_scheme;
  info.upstream_host = "proxy.example.net";
  info.upstream_port = 8080;
  info.authenticated = authenticated;
  return info;
}

void TestProfileClonePlanCountClamping() {
  const prismd::ProfileRecord source =
      MakeProfile("p-src", "Research", "anc-win-1");
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-1", "windows"),
      MakeAnchor("anc-win-2", "windows"),
  };

  // Lower bound clamping: 0 -> 1
  const prismd::ProfileClonePlan low_plan =
      prismd::BuildProfileClonePlan(source, {source}, anchors, 0);
  Require(low_plan.requested_count == 0, "requested_count should be 0");
  Require(low_plan.clamped_count == 1, "count 0 should clamp to 1");
  Require(low_plan.slots.size() == 1, "clamped 0 should produce 1 slot");
  Require(low_plan.slots[0].index == 0, "first slot index should be 0");
  Require(low_plan.slots[0].suggested_name == "Research Clone 1",
          "first slot suggested_name should be Research Clone 1");
  Require(low_plan.slots[0].recommended_anchor_id == "anc-win-2",
          "first slot should select unused same-OS anchor");
  Require(ContainsWarning(
              low_plan.warnings,
              "Requested clone count was clamped to the supported range [1, 20]."),
          "clamping 0 -> 1 should emit clamping warning");

  // Upper bound clamping: 99 -> 20
  const prismd::ProfileClonePlan high_plan =
      prismd::BuildProfileClonePlan(source, {source}, anchors, 99);
  Require(high_plan.requested_count == 99, "requested_count should be 99");
  Require(high_plan.clamped_count == 20, "count 99 should clamp to 20");
  Require(high_plan.slots.size() == 20, "clamped 99 should produce 20 slots");
  for (std::size_t i = 0; i < 20; ++i) {
    Require(high_plan.slots[i].index == i,
            "slot indices should be sequential 0..19");
    Require(high_plan.slots[i].suggested_name ==
                ("Research Clone " + std::to_string(i + 1)),
            "high_plan suggested names should increment cleanly");
  }
  Require(ContainsWarning(
              high_plan.warnings,
              "Requested clone count was clamped to the supported range [1, 20]."),
          "clamping 99 -> 20 should emit clamping warning");
  Require(ContainsWarning(
              high_plan.warnings,
              "Insufficient distinct same-OS anchors in catalog; cycling available same-OS anchors."),
          "clamping 99 -> 20 with 2 anchors should emit cycling warning");

  // Valid boundary count = 1 should not emit clamping warning
  const prismd::ProfileClonePlan exact_one =
      prismd::BuildProfileClonePlan(source, {source}, anchors, 1);
  Require(exact_one.requested_count == 1 && exact_one.clamped_count == 1,
          "count 1 should not be clamped");
  Require(exact_one.warnings.empty(),
          "valid count 1 with unused same-OS anchor should have no warnings");
}

void TestProfileClonePlanUniqueSuggestedNames() {
  const prismd::ProfileRecord source =
      MakeProfile("p-src", "Alpha", "anc-mac-1", false, "gecko");
  const std::vector<prismd::ProfileRecord> existing = {
      source,
      MakeProfile("p-1", "Alpha Clone 1", "anc-mac-1", false),
      MakeProfile("p-2", "Alpha Clone 2", "anc-mac-1", true),   // deleted: reusable
      MakeProfile("p-3", "Alpha Clone 3", "anc-mac-1", false),
  };
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-mac-1", "macos"),
      MakeAnchor("anc-mac-2", "macos"),
      MakeAnchor("anc-mac-3", "macos"),
      MakeAnchor("anc-mac-4", "macos"),
  };

  const prismd::ProfileClonePlan plan =
      prismd::BuildProfileClonePlan(source, existing, anchors, 3);

  Require(plan.slots.size() == 3, "should generate 3 slots");
  Require(plan.slots[0].suggested_name == "Alpha Clone 2",
          "should reuse deleted profile name and skip active Alpha Clone 1");
  Require(plan.slots[1].suggested_name == "Alpha Clone 4",
          "should skip active Alpha Clone 3");
  Require(plan.slots[2].suggested_name == "Alpha Clone 5",
          "third slot should be Alpha Clone 5");
  Require(plan.slots[0].engine_flavor == "gecko" &&
              plan.slots[1].engine_flavor == "gecko" &&
              plan.slots[2].engine_flavor == "gecko",
          "slots should inherit non-empty source engine_flavor");
  Require(plan.warnings.empty(), "no warnings expected when 3 unused anchors exist");

  // Empty source name & empty engine_flavor fall back to "Profile" and "chromium"
  const prismd::ProfileRecord unnamed =
      MakeProfile("p-unnamed", "", "anc-mac-1", false, "");
  const prismd::ProfileClonePlan unnamed_plan =
      prismd::BuildProfileClonePlan(unnamed, {}, anchors, 1);
  Require(unnamed_plan.slots.size() == 1, "unnamed plan should have 1 slot");
  Require(unnamed_plan.slots[0].suggested_name == "Profile Clone 1",
          "empty source name should default base name to Profile");
  Require(unnamed_plan.slots[0].engine_flavor == "chromium",
          "empty engine_flavor should default to chromium");
}

void TestProfileClonePlanDistinctSameOsAnchorSelection() {
  const prismd::ProfileRecord source =
      MakeProfile("p-src", "WinOps", "anc-win-src");
  const std::vector<prismd::ProfileRecord> existing = {
      source,
      MakeProfile("p-used", "ActiveUsed", "anc-win-used", false),
      MakeProfile("p-del", "DeletedUsed", "anc-win-del", true),
  };
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-mac-1", "macos"),
      MakeAnchor("anc-linux-1", "linux"),
      MakeAnchor("anc-win-b", "windows"),
      MakeAnchor("anc-win-a", "windows"),
      MakeAnchor("anc-win-a", "windows"),      // duplicate anchor_id
      MakeAnchor("anc-win-used", "windows"),
      MakeAnchor("anc-win-del", "windows"),    // only used by deleted profile -> unused
      MakeAnchor("anc-win-src", "windows"),
      MakeAnchor("", "windows"),               // empty anchor_id ignored
  };

  // Candidate order: unused sorted [anc-win-a, anc-win-b, anc-win-del],
  // then used sorted [anc-win-used], then source [anc-win-src].
  const prismd::ProfileClonePlan three =
      prismd::BuildProfileClonePlan(source, existing, anchors, 3);
  Require(three.source_os_family == "windows", "source_os_family should be windows");
  Require(three.slots.size() == 3, "three slots expected");
  Require(three.slots[0].recommended_anchor_id == "anc-win-a",
          "slot 0 should pick lexicographically first unused same-OS anchor");
  Require(three.slots[1].recommended_anchor_id == "anc-win-b",
          "slot 1 should pick second unused same-OS anchor");
  Require(three.slots[2].recommended_anchor_id == "anc-win-del",
          "slot 2 should treat anchor from deleted profile as unused");
  Require(three.warnings.empty(),
          "3 unused distinct same-OS anchors should produce no warnings");

  // 5 slots: uses all 3 unused, then active used, then source anchor (reuse warning)
  const prismd::ProfileClonePlan five =
      prismd::BuildProfileClonePlan(source, existing, anchors, 5);
  Require(five.slots.size() == 5, "five slots expected");
  Require(five.slots[3].recommended_anchor_id == "anc-win-used",
          "slot 3 should fall back to already-used same-OS anchor");
  Require(five.slots[4].recommended_anchor_id == "anc-win-src",
          "slot 4 should use source anchor last among same-OS candidates");
  Require(five.warnings.size() == 1 &&
              five.warnings[0] ==
                  "Insufficient unused same-OS anchors; reusing anchors already assigned to active profiles.",
          "reusing active-assigned anchors without cycling should emit reuse warning");

  // 6 slots: wraps around candidate list and emits cycling warning
  const prismd::ProfileClonePlan six =
      prismd::BuildProfileClonePlan(source, existing, anchors, 6);
  Require(six.slots.size() == 6, "six slots expected");
  Require(six.slots[5].recommended_anchor_id == "anc-win-a",
          "slot 5 should cycle back to first candidate anchor");
  Require(six.warnings.size() == 1 &&
              six.warnings[0] ==
                  "Insufficient distinct same-OS anchors in catalog; cycling available same-OS anchors.",
          "exceeding distinct same-OS anchors should emit cycling warning");
}

void TestProfileClonePlanUnknownSourceAnchorWarning() {
  const prismd::ProfileRecord source =
      MakeProfile("p-unknown", "Mystery", "anc-not-in-catalog");
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-1", "windows"),
      MakeAnchor("anc-mac-1", "macos"),
  };

  const prismd::ProfileClonePlan plan =
      prismd::BuildProfileClonePlan(source, {source}, anchors, 2);

  Require(plan.source_anchor_id == "anc-not-in-catalog",
          "source_anchor_id should be preserved");
  Require(plan.source_os_family.empty(),
          "unknown source anchor should leave source_os_family empty");
  Require(plan.slots.size() == 2, "should still produce 2 clone slots");
  Require(plan.slots[0].recommended_anchor_id == "anc-not-in-catalog" &&
              plan.slots[1].recommended_anchor_id == "anc-not-in-catalog",
          "unknown source anchor should fall back to source anchor_id");
  Require(ContainsWarning(plan.warnings,
                          "Source profile anchor not found in catalog."),
          "unknown source anchor should emit not-found warning");
  Require(ContainsWarning(
              plan.warnings,
              "No same-OS anchors available in catalog; falling back to source profile anchor."),
          "unknown source anchor should emit fallback warning");
}

void TestProfileClonePlanToJson() {
  const prismd::ProfileRecord source =
      MakeProfile("p-1", "Main", "anc-win-1", false, "chromium");
  const std::vector<prismd::AnchorSummary> anchors = {
      MakeAnchor("anc-win-1", "windows"),
      MakeAnchor("anc-win-2", "windows"),
  };

  const prismd::ProfileClonePlan plan =
      prismd::BuildProfileClonePlan(source, {source}, anchors, 2);
  const std::string json = prismd::ProfileClonePlanToJson(plan);

  Require(
      json ==
          R"({"source_profile_id":"p-1","source_name":"Main","source_anchor_id":"anc-win-1","source_os_family":"windows","requested_count":2,"clamped_count":2,"slots":[{"index":0,"suggested_name":"Main Clone 1","recommended_anchor_id":"anc-win-2","engine_flavor":"chromium"},{"index":1,"suggested_name":"Main Clone 2","recommended_anchor_id":"anc-win-1","engine_flavor":"chromium"}],"warnings":["Insufficient unused same-OS anchors; reusing anchors already assigned to active profiles."]})",
      "ProfileClonePlanToJson should match canonical JSON output");

  // Verify JSON escaping for quotes, backslashes, and control characters
  prismd::ProfileClonePlan custom;
  custom.source_profile_id = "id\"\\1";
  custom.source_name = "name\b\f\n\r\t";
  custom.source_name.push_back('\x07');
  custom.source_anchor_id = "anc\"x";
  custom.source_os_family = "win\\os";
  custom.requested_count = 1;
  custom.clamped_count = 1;
  custom.slots.push_back(prismd::CloneSlotPlan{
      0,
      "slot\"\\name\n",
      "anc\\1",
      "chrom\"ium",
  });
  custom.warnings.push_back("warn\"\\\t\x03");

  const std::string escaped = prismd::ProfileClonePlanToJson(custom);
  Require(
      escaped ==
          R"({"source_profile_id":"id\"\\1","source_name":"name\b\f\n\r\t\u0007","source_anchor_id":"anc\"x","source_os_family":"win\\os","requested_count":1,"clamped_count":1,"slots":[{"index":0,"suggested_name":"slot\"\\name\n","recommended_anchor_id":"anc\\1","engine_flavor":"chrom\"ium"}],"warnings":["warn\"\\\t\u0003"]})",
      "ProfileClonePlanToJson must escape quotes, backslashes, and control chars");
}

void TestRelayHealthEmptyRelays() {
  const std::vector<prismd::ProxyRelayInfo> relays;
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "Alpha", "anc-win-1"),
  };

  const prismd::RelayHealthReport report =
      prismd::EvaluateRelayHealth(relays, profiles);

  Require(report.status == "healthy", "empty relays status should be healthy");
  Require(report.total_relays == 0, "empty relays total_relays should be 0");
  Require(report.healthy_relays == 0, "empty relays healthy_relays should be 0");
  Require(report.orphaned_relays == 0, "empty relays orphaned_relays should be 0");
  Require(report.authenticated_relays == 0,
          "empty relays authenticated_relays should be 0");
  Require(report.unauthenticated_relays == 0,
          "empty relays unauthenticated_relays should be 0");
  Require(report.port_conflicts == 0, "empty relays port_conflicts should be 0");
  Require(report.by_scheme.empty(), "empty relays by_scheme should be empty");
  Require(report.issues.empty(), "empty relays issues should be empty");

  const std::string json = prismd::RelayHealthToJson(report);
  Require(
      json ==
          R"({"status":"healthy","total_relays":0,"healthy_relays":0,"orphaned_relays":0,"authenticated_relays":0,"unauthenticated_relays":0,"port_conflicts":0,"by_scheme":{},"issues":[]})",
      "empty RelayHealthToJson should match canonical output");
}

void TestRelayHealthHealthyAuthAndUnauthAndSchemes() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "One", "anc-1"),
      MakeProfile("p-2", "Two", "anc-2"),
      MakeProfile("p-3", "Three", "anc-3"),
      MakeProfile("p-4", "Four", "anc-4"),
      MakeProfile("p-5", "Five", "anc-5"),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-1", 18081, "HTTP", true),
      MakeRelay("p-2", 18082, "http", false),
      MakeRelay("p-3", 18083, "Socks5", true),
      MakeRelay("p-4", 18084, "HTTPS", false),
      MakeRelay("p-5", 18085, "", true),
  };

  const prismd::RelayHealthReport report =
      prismd::EvaluateRelayHealth(relays, profiles);

  Require(report.status == "healthy", "all valid relays should be healthy");
  Require(report.total_relays == 5, "total_relays should be 5");
  Require(report.healthy_relays == 5, "healthy_relays should be 5");
  Require(report.orphaned_relays == 0, "orphaned_relays should be 0");
  Require(report.port_conflicts == 0, "port_conflicts should be 0");
  Require(report.authenticated_relays == 3, "authenticated_relays should be 3");
  Require(report.unauthenticated_relays == 2,
          "unauthenticated_relays should be 2");
  Require(report.issues.empty(), "healthy relays should produce no issues");

  Require(report.by_scheme.size() == 4, "by_scheme should have 4 buckets");
  Require(report.by_scheme.at("http") == 2,
          "HTTP and http should normalize to http count 2");
  Require(report.by_scheme.at("https") == 1, "HTTPS should normalize to https");
  Require(report.by_scheme.at("socks5") == 1,
          "Socks5 should normalize to socks5");
  Require(report.by_scheme.at("unknown") == 1,
          "empty upstream_scheme should map to unknown");
}

void TestRelayHealthOrphanedRelays() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-active", "Active", "anc-1", false),
      MakeProfile("p-deleted", "Deleted", "anc-2", true),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-active", 18101, "http", true),
      MakeRelay("p-missing", 18102, "socks5", false),
      MakeRelay("p-deleted", 18103, "http", true),
      MakeRelay("", 18104, "socks5", false),
  };

  const prismd::RelayHealthReport report =
      prismd::EvaluateRelayHealth(relays, profiles);

  Require(report.status == "degraded",
          "orphaned relays should set status to degraded");
  Require(report.total_relays == 4, "total_relays should be 4");
  Require(report.healthy_relays == 1, "only p-active relay should be healthy");
  Require(report.orphaned_relays == 3,
          "missing, deleted, and empty profile_id relays should be orphaned");
  Require(report.authenticated_relays == 2, "authenticated_relays should be 2");
  Require(report.unauthenticated_relays == 2,
          "unauthenticated_relays should be 2");
  Require(report.port_conflicts == 0, "port_conflicts should be 0");
  Require(report.issues.size() == 3, "should emit 3 ORPHANED_RELAY issues");

  // Issues are sorted by (profile_id, code, detail): "", "p-deleted", "p-missing"
  Require(report.issues[0].profile_id == "" &&
              report.issues[0].code == "ORPHANED_RELAY" &&
              report.issues[0].detail ==
                  "Relay references missing or deleted profile.",
          "issue 0 should be empty profile_id ORPHANED_RELAY");
  Require(report.issues[1].profile_id == "p-deleted" &&
              report.issues[1].code == "ORPHANED_RELAY",
          "issue 1 should be p-deleted ORPHANED_RELAY");
  Require(report.issues[2].profile_id == "p-missing" &&
              report.issues[2].code == "ORPHANED_RELAY",
          "issue 2 should be p-missing ORPHANED_RELAY");
}

void TestRelayHealthPortConflictsAndZeroPort() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-a", "A", "anc-1", false),
      MakeProfile("p-b", "B", "anc-2", false),
      MakeProfile("p-c", "C", "anc-3", false),
      MakeProfile("p-d", "D", "anc-4", false),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-b", 19000, "http", true),
      MakeRelay("p-a", 19000, "socks5", false),
      MakeRelay("p-c", 0, "http", true),   // local_port == 0 is not a port conflict
      MakeRelay("p-d", 0, "http", false),  // local_port == 0 is not a port conflict
  };

  const prismd::RelayHealthReport report =
      prismd::EvaluateRelayHealth(relays, profiles);

  Require(report.status == "degraded",
          "port conflict should set status to degraded");
  Require(report.total_relays == 4, "total_relays should be 4");
  Require(report.healthy_relays == 2,
          "relays with local_port 0 and valid profiles should be healthy");
  Require(report.orphaned_relays == 0, "orphaned_relays should be 0");
  Require(report.port_conflicts == 2, "two relays sharing port 19000 -> 2 conflicts");
  Require(report.by_scheme.at("http") == 3 &&
              report.by_scheme.at("socks5") == 1,
          "by_scheme should count 3 http and 1 socks5");
  Require(report.issues.size() == 2, "should emit 2 PORT_CONFLICT issues");
  Require(report.issues[0].profile_id == "p-a" &&
              report.issues[0].code == "PORT_CONFLICT" &&
              report.issues[0].detail == "Local port 19000 is shared by 2 relays.",
          "issue 0 should be p-a PORT_CONFLICT");
  Require(report.issues[1].profile_id == "p-b" &&
              report.issues[1].code == "PORT_CONFLICT" &&
              report.issues[1].detail == "Local port 19000 is shared by 2 relays.",
          "issue 1 should be p-b PORT_CONFLICT");

  // Combined orphaned + port conflict on the same relay emits both issues
  const std::vector<prismd::ProxyRelayInfo> combined_relays = {
      MakeRelay("p-a", 19555, "http", true),
      MakeRelay("p-orphan", 19555, "socks5", false),
  };
  const prismd::RelayHealthReport combined =
      prismd::EvaluateRelayHealth(combined_relays, profiles);
  Require(combined.status == "degraded", "combined report should be degraded");
  Require(combined.healthy_relays == 0, "no healthy relays in combined conflict");
  Require(combined.orphaned_relays == 1, "1 orphaned relay expected");
  Require(combined.port_conflicts == 2, "2 port conflicts expected");
  Require(combined.issues.size() == 3,
          "combined conflict should emit 1 ORPHANED_RELAY and 2 PORT_CONFLICT issues");
  Require(combined.issues[0].profile_id == "p-a" &&
              combined.issues[0].code == "PORT_CONFLICT",
          "issue 0 should be p-a PORT_CONFLICT");
  Require(combined.issues[1].profile_id == "p-orphan" &&
              combined.issues[1].code == "ORPHANED_RELAY",
          "issue 1 should be p-orphan ORPHANED_RELAY");
  Require(combined.issues[2].profile_id == "p-orphan" &&
              combined.issues[2].code == "PORT_CONFLICT",
          "issue 2 should be p-orphan PORT_CONFLICT");
}

void TestRelayHealthToJson() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("p-1", "One", "anc-1", false),
  };
  const std::vector<prismd::ProxyRelayInfo> relays = {
      MakeRelay("p-1", 18080, "HTTP", true),
      MakeRelay("p-ghost", 18080, "socks5", false),
  };

  const prismd::RelayHealthReport report =
      prismd::EvaluateRelayHealth(relays, profiles);
  const std::string json = prismd::RelayHealthToJson(report);

  Require(
      json ==
          R"({"status":"degraded","total_relays":2,"healthy_relays":0,"orphaned_relays":1,"authenticated_relays":1,"unauthenticated_relays":1,"port_conflicts":2,"by_scheme":{"http":1,"socks5":1},"issues":[{"profile_id":"p-1","code":"PORT_CONFLICT","detail":"Local port 18080 is shared by 2 relays."},{"profile_id":"p-ghost","code":"ORPHANED_RELAY","detail":"Relay references missing or deleted profile."},{"profile_id":"p-ghost","code":"PORT_CONFLICT","detail":"Local port 18080 is shared by 2 relays."}]})",
      "RelayHealthToJson should match canonical JSON output");

  // Verify JSON escaping of quotes, backslashes, and control characters
  prismd::RelayHealthReport custom;
  custom.status = "deg\"\\raded";
  custom.total_relays = 1;
  custom.healthy_relays = 0;
  custom.orphaned_relays = 1;
  custom.authenticated_relays = 0;
  custom.unauthenticated_relays = 1;
  custom.port_conflicts = 0;
  custom.by_scheme["sch\"\\eme\n"] = 1;

  std::string detail = "bad\b\f\n\r\t";
  detail.push_back('\x05');
  custom.issues.push_back(prismd::RelayHealthIssue{
      "p\"\\id",
      "CODE\"\\1",
      detail,
  });

  const std::string escaped = prismd::RelayHealthToJson(custom);
  Require(
      escaped ==
          R"({"status":"deg\"\\raded","total_relays":1,"healthy_relays":0,"orphaned_relays":1,"authenticated_relays":0,"unauthenticated_relays":1,"port_conflicts":0,"by_scheme":{"sch\"\\eme\n":1},"issues":[{"profile_id":"p\"\\id","code":"CODE\"\\1","detail":"bad\b\f\n\r\t\u0005"}]})",
      "RelayHealthToJson must escape quotes, backslashes, and control chars");
}

}  // namespace

int main() {
  TestProfileClonePlanCountClamping();
  TestProfileClonePlanUniqueSuggestedNames();
  TestProfileClonePlanDistinctSameOsAnchorSelection();
  TestProfileClonePlanUnknownSourceAnchorWarning();
  TestProfileClonePlanToJson();

  TestRelayHealthEmptyRelays();
  TestRelayHealthHealthyAuthAndUnauthAndSchemes();
  TestRelayHealthOrphanedRelays();
  TestRelayHealthPortConflictsAndZeroPort();
  TestRelayHealthToJson();

  std::cout << R"({"suite":"prismd_clone_plan_and_relay_health","status":"PASS"})"
            << "\n";
  return 0;
}
