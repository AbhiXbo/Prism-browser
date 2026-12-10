// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Test Suite for Element Render Timing Guard
// and HTTP/3 Priority, TLS 0-RTT & FPI Scope Audit Inspectors

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "element_render_timing_guard.h"
#include "http3_priority_fpi_audit.h"
#include "profile_store.h"

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

bool HasNoRawControlBytes(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U) {
      return false;
    }
  }
  return true;
}

prismd::ProfileRecord MakeProfile(std::string id,
                                  std::string name,
                                  std::string anchor_id,
                                  bool deleted = false,
                                  std::string engine_flavor = "chromium",
                                  std::string created_at = "2026-12-09T00:00:00Z") {
  prismd::ProfileRecord record;
  record.id = std::move(id);
  record.name = std::move(name);
  record.anchor_id = std::move(anchor_id);
  record.engine_flavor = std::move(engine_flavor);
  record.created_at = std::move(created_at);
  record.deleted = deleted;
  return record;
}

// ============================================================================
// Part 1: element_render_timing_guard
// ============================================================================

void TestElementRenderTimingGuardEmptyProfiles() {
  const std::vector<prismd::ProfileRecord> empty_profiles;
  const prismd::ElementRenderTimingGuardReport report =
      prismd::BuildElementRenderTimingGuard(empty_profiles);

  REQUIRE(report.element_render_time_coarsened);
  REQUIRE(report.element_render_time_quantum_ms ==
          prismd::kElementRenderTimeQuantumMsDefault);
  REQUIRE(report.element_render_time_quantum_ms == 100.0);
  REQUIRE(report.paint_timing_subframe_coarsened);
  REQUIRE(report.raf_cadence_bucketed);
  REQUIRE(report.event_timing_duration_quantized);
  REQUIRE(report.total_profiles == 0);
  REQUIRE(report.guarded_profiles == 0);
  REQUIRE(report.guard_pct == 100.0);
  REQUIRE(report.profiles.empty());

  const std::string json = report.ToJson();
  REQUIRE(json == prismd::ElementRenderTimingGuardToJson(report));
  REQUIRE(HasNoRawControlBytes(json));
  REQUIRE(
      json ==
      R"({"element_render_time_coarsened":true,"element_render_time_quantum_ms":100.00,"paint_timing_subframe_coarsened":true,"raf_cadence_bucketed":true,"event_timing_duration_quantized":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00,"profiles":[]})");
}

void TestElementRenderTimingGuardFullyAnchoredProfiles() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("prof-win", "Work Win11", "win11-rtx4070-en-us", false, "chromium"),
      MakeProfile("prof-mac", "Research macOS", "macos14-m3pro-en-us", false, "gecko"),
      MakeProfile("prof-lin", "Ops Linux", "ubuntu-mesa-en-us", false, "chromium"),
      MakeProfile("prof-and", "Mobile Android", "android15-pixel9", false, "chromium"),
      MakeProfile("prof-ios", "Mobile iOS", "iphone16-safari", false, "webkit"),
      MakeProfile("prof-unk", "Custom Anchor", "custom-hw-01", false, "chromium"),
  };

  const prismd::ElementRenderTimingGuardReport report =
      prismd::BuildElementRenderTimingGuard(profiles);
  REQUIRE(report.element_render_time_coarsened);
  REQUIRE(report.element_render_time_quantum_ms == 100.0);
  REQUIRE(report.paint_timing_subframe_coarsened);
  REQUIRE(report.raf_cadence_bucketed);
  REQUIRE(report.event_timing_duration_quantized);
  REQUIRE(report.total_profiles == 6);
  REQUIRE(report.guarded_profiles == 6);
  REQUIRE(report.guard_pct == 100.0);
  REQUIRE(report.profiles.size() == 6);

  const std::vector<std::string> expected_os = {
      "windows", "macos", "linux", "android", "ios", "unknown"};
  for (std::size_t i = 0; i < profiles.size(); ++i) {
    const auto& entry = report.profiles[i];
    REQUIRE(entry.profile_id == profiles[i].id);
    REQUIRE(entry.name == profiles[i].name);
    REQUIRE(entry.os_family == expected_os[i]);
    REQUIRE(entry.anchored);
    REQUIRE(entry.element_render_time_coarsened);
    REQUIRE(entry.element_render_time_quantum_ms == 100.0);
    REQUIRE(entry.paint_timing_subframe_coarsened);
    REQUIRE(entry.raf_cadence_bucketed);
    REQUIRE(entry.event_timing_duration_quantized);
    REQUIRE(entry.guarded);
  }

  const std::string json = report.ToJson();
  REQUIRE(json == prismd::ElementRenderTimingGuardToJson(report));
  REQUIRE(HasNoRawControlBytes(json));
  REQUIRE(json.find(R"("total_profiles":6,"guarded_profiles":6,"guard_pct":100.00,"profiles":[)") !=
          std::string::npos);
  REQUIRE(json.find(R"("profile_id":"prof-win","name":"Work Win11","os_family":"windows","anchored":true)") !=
          std::string::npos);
  REQUIRE(json.find(R"("profile_id":"prof-unk","name":"Custom Anchor","os_family":"unknown","anchored":true)") !=
          std::string::npos);
}

void TestElementRenderTimingGuardDeletedUnanchoredAndIncompleteProfiles() {
  // All deleted profiles should behave identically to an empty active set.
  {
    const std::vector<prismd::ProfileRecord> all_deleted = {
        MakeProfile("prof-d1", "Deleted Anchored", "win11-anchor-1", true),
        MakeProfile("prof-d2", "Deleted Unanchored", "", true),
        MakeProfile("", "Deleted Empty Id", "linux-anchor-2", true),
    };
    const auto report = prismd::BuildElementRenderTimingGuard(all_deleted);
    REQUIRE(report.total_profiles == 0);
    REQUIRE(report.guarded_profiles == 0);
    REQUIRE(report.guard_pct == 100.0);
    REQUIRE(report.profiles.empty());
  }

  // Active incomplete profiles: empty anchor_id, empty id, or both empty.
  {
    const std::vector<prismd::ProfileRecord> all_incomplete = {
        MakeProfile("prof-no-anchor", "No Anchor", "", false),
        MakeProfile("", "No Id", "macos-anchor-present", false),
        MakeProfile("", "Neither", "", false),
    };
    const auto report = prismd::BuildElementRenderTimingGuard(all_incomplete);
    REQUIRE(report.total_profiles == 3);
    REQUIRE(report.guarded_profiles == 0);
    REQUIRE(report.guard_pct == 0.0);
    REQUIRE(report.profiles.size() == 3);

    REQUIRE(report.profiles[0].os_family == "unknown");
    REQUIRE(report.profiles[1].os_family == "macos");
    REQUIRE(report.profiles[2].os_family == "unknown");
    for (const auto& entry : report.profiles) {
      REQUIRE(!entry.anchored);
      REQUIRE(!entry.element_render_time_coarsened);
      REQUIRE(entry.element_render_time_quantum_ms == 100.0);
      REQUIRE(!entry.paint_timing_subframe_coarsened);
      REQUIRE(!entry.raf_cadence_bucketed);
      REQUIRE(!entry.event_timing_duration_quantized);
      REQUIRE(!entry.guarded);
    }

    const std::string json = report.ToJson();
    REQUIRE(json.find(R"("total_profiles":3,"guarded_profiles":0,"guard_pct":0.00,"profiles":[)") !=
            std::string::npos);
  }

  // Mixed active anchored, active unanchored, active missing-id, and deleted.
  {
    const std::vector<prismd::ProfileRecord> mixed = {
        MakeProfile("prof-a1", "Anchored 1", "win11-a1", false),
        MakeProfile("prof-a2", "Anchored 2", "fedora-a2", false),
        MakeProfile("prof-u1", "Unanchored", "", false),
        MakeProfile("", "Missing ID", "osx-a3", false),
        MakeProfile("prof-del1", "Deleted Anchored", "win11-del", true),
        MakeProfile("prof-del2", "Deleted Unanchored", "", true),
    };
    const auto report = prismd::BuildElementRenderTimingGuard(mixed);
    REQUIRE(report.total_profiles == 4);
    REQUIRE(report.guarded_profiles == 2);
    REQUIRE(std::fabs(report.guard_pct - 50.0) < 1e-9);
    REQUIRE(report.profiles.size() == 4);
    REQUIRE(report.profiles[0].guarded);
    REQUIRE(report.profiles[1].guarded);
    REQUIRE(!report.profiles[2].guarded);
    REQUIRE(!report.profiles[3].guarded);

    const std::string json = report.ToJson();
    REQUIRE(json.find("prof-del1") == std::string::npos);
    REQUIRE(json.find("prof-del2") == std::string::npos);
    REQUIRE(json.find(R"("total_profiles":4,"guarded_profiles":2,"guard_pct":50.00,"profiles":[)") !=
            std::string::npos);
  }
}

void TestElementRenderTimingGuardBoundaryAndNonFiniteClamping() {
  // Clamp element_render_time_quantum_ms to [0.1, 100.0], with non-finite falling back to 100.0.
  struct QuantumCase {
    double input;
    const char* expected_value;
  };
  const std::vector<QuantumCase> quantum_cases = {
      {std::numeric_limits<double>::quiet_NaN(), "100.00"},
      {std::numeric_limits<double>::signaling_NaN(), "100.00"},
      {std::numeric_limits<double>::infinity(), "100.00"},
      {-std::numeric_limits<double>::infinity(), "100.00"},
      {-100.0, "0.10"},
      {-0.01, "0.10"},
      {-0.0, "0.10"},
      {0.0, "0.10"},
      {0.05, "0.10"},
      {0.099, "0.10"},
      {0.1, "0.10"},
      {0.104, "0.10"},
      {0.106, "0.11"},
      {16.664, "16.66"},
      {16.666, "16.67"},
      {50.0, "50.00"},
      {100.0, "100.00"},
      {100.01, "100.00"},
      {256.75, "100.00"},
      {1e9, "100.00"},
  };

  for (const QuantumCase& tc : quantum_cases) {
    prismd::ElementRenderTimingGuardReport report{};
    report.element_render_time_quantum_ms = tc.input;

    prismd::ElementRenderTimingProfileAudit entry{};
    entry.profile_id = "prof-clamp";
    entry.name = "Clamp Test";
    entry.os_family = "linux";
    entry.anchored = true;
    entry.element_render_time_quantum_ms = tc.input;
    entry.guarded = true;
    report.profiles.push_back(entry);

    const std::string json = report.ToJson();
    REQUIRE(json == prismd::ElementRenderTimingGuardToJson(report));
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find("nan") == std::string::npos);
    REQUIRE(json.find("NaN") == std::string::npos);
    REQUIRE(json.find("inf") == std::string::npos);
    REQUIRE(json.find("Inf") == std::string::npos);
    REQUIRE(json.find("-0.00") == std::string::npos);

    const std::string needle =
        std::string(R"("element_render_time_quantum_ms":)") + tc.expected_value + ",";
    const std::size_t first_pos = json.find(needle);
    REQUIRE(first_pos != std::string::npos);
    // Verify per-profile entry also clamps identically.
    const std::size_t second_pos = json.find(needle, first_pos + needle.size());
    REQUIRE(second_pos != std::string::npos);
  }

  // Clamp and sanitize guard_pct including NaN, +/-Inf, negative, -0.0, and >100.
  struct PctCase {
    double input;
    const char* expected_pct;
  };
  const std::vector<PctCase> pct_cases = {
      {std::numeric_limits<double>::quiet_NaN(), "0.00"},
      {std::numeric_limits<double>::signaling_NaN(), "0.00"},
      {std::numeric_limits<double>::infinity(), "0.00"},
      {-std::numeric_limits<double>::infinity(), "0.00"},
      {-123.45, "0.00"},
      {-0.01, "0.00"},
      {-0.0, "0.00"},
      {0.0, "0.00"},
      {0.004, "0.00"},
      {0.006, "0.01"},
      {33.334, "33.33"},
      {33.336, "33.34"},
      {100.0, "100.00"},
      {100.01, "100.00"},
      {999.99, "100.00"},
  };

  for (const PctCase& tc : pct_cases) {
    prismd::ElementRenderTimingGuardReport report{};
    report.guard_pct = tc.input;
    const std::string json = report.ToJson();
    REQUIRE(json == prismd::ElementRenderTimingGuardToJson(report));
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find("nan") == std::string::npos);
    REQUIRE(json.find("NaN") == std::string::npos);
    REQUIRE(json.find("inf") == std::string::npos);
    REQUIRE(json.find("Inf") == std::string::npos);
    REQUIRE(json.find("-0.00") == std::string::npos);
    REQUIRE(json.find(std::string(R"("guard_pct":)") + tc.expected_pct + R"(,"profiles":[])") !=
            std::string::npos);
  }
}

void TestElementRenderTimingGuardPercentageCalculations() {
  struct RatioCase {
    std::size_t guarded;
    std::size_t unguarded;
    double expected_pct;
    const char* expected_json_pct;
  };
  const std::vector<RatioCase> cases = {
      {0, 2, 0.0, "0.00"},
      {1, 3, 25.0, "25.00"},
      {1, 2, 33.33, "33.33"},
      {2, 1, 66.67, "66.67"},
      {1, 5, 16.67, "16.67"},
      {5, 1, 83.33, "83.33"},
      {3, 1, 75.0, "75.00"},
      {4, 0, 100.0, "100.00"},
  };

  for (const RatioCase& tc : cases) {
    std::vector<prismd::ProfileRecord> profiles;
    for (std::size_t i = 0; i < tc.guarded; ++i) {
      profiles.push_back(MakeProfile("g-" + std::to_string(i), "Guarded", "linux-anchor", false));
    }
    for (std::size_t i = 0; i < tc.unguarded; ++i) {
      profiles.push_back(MakeProfile("u-" + std::to_string(i), "Unguarded", "", false));
    }
    // Deleted profiles should never perturb percentages.
    profiles.push_back(MakeProfile("del-g", "Del Guarded", "win11-anchor", true));
    profiles.push_back(MakeProfile("del-u", "Del Unguarded", "", true));

    const auto report = prismd::BuildElementRenderTimingGuard(profiles);
    REQUIRE(report.total_profiles == tc.guarded + tc.unguarded);
    REQUIRE(report.guarded_profiles == tc.guarded);
    REQUIRE(report.profiles.size() == tc.guarded + tc.unguarded);
    REQUIRE(std::fabs(report.guard_pct - tc.expected_pct) < 1e-9);

    const std::string json = report.ToJson();
    REQUIRE(json.find(std::string(R"("guard_pct":)") + tc.expected_json_pct + R"(,"profiles":[)") !=
            std::string::npos);
  }
}

void TestElementRenderTimingGuardJsonStructureAndStringEscaping() {
  // Verify exact JSON key order and false/true serialization for all flags.
  {
    prismd::ElementRenderTimingGuardReport report{};
    report.element_render_time_coarsened = false;
    report.element_render_time_quantum_ms = 16.5;
    report.paint_timing_subframe_coarsened = false;
    report.raf_cadence_bucketed = true;
    report.event_timing_duration_quantized = false;
    report.total_profiles = 1;
    report.guarded_profiles = 0;
    report.guard_pct = 0.0;

    prismd::ElementRenderTimingProfileAudit entry{};
    entry.profile_id = "p-1";
    entry.name = "Alpha";
    entry.os_family = "windows";
    entry.anchored = true;
    entry.element_render_time_coarsened = false;
    entry.element_render_time_quantum_ms = 8.25;
    entry.paint_timing_subframe_coarsened = true;
    entry.raf_cadence_bucketed = false;
    entry.event_timing_duration_quantized = true;
    entry.guarded = false;
    report.profiles.push_back(entry);

    const std::string json = report.ToJson();
    REQUIRE(json == prismd::ElementRenderTimingGuardToJson(report));
    REQUIRE(
        json ==
        R"({"element_render_time_coarsened":false,"element_render_time_quantum_ms":16.50,"paint_timing_subframe_coarsened":false,"raf_cadence_bucketed":true,"event_timing_duration_quantized":false,"total_profiles":1,"guarded_profiles":0,"guard_pct":0.00,"profiles":[{"profile_id":"p-1","name":"Alpha","os_family":"windows","anchored":true,"element_render_time_coarsened":false,"element_render_time_quantum_ms":8.25,"paint_timing_subframe_coarsened":true,"raf_cadence_bucketed":false,"event_timing_duration_quantized":true,"guarded":false}]})");
  }

  // Verify JSON string escaping for quotes, backslashes, and all control bytes.
  const std::string special_id = std::string("id-\"q\"\\b\b\f\n\r\t\x01\x1f") +
                                 std::string(1, '\0') + "tail";
  const std::string special_name = "Name \"Quoted\" \\Slash\\ \b\f\n\r\t\x02\x1e";
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile(special_id, special_name, "linux-\"anchor\"\\\x07", false),
      MakeProfile("plain-2", "Second \"Profile\"", "", false),
  };

  const auto r1 = prismd::BuildElementRenderTimingGuard(profiles);
  const auto r2 = prismd::BuildElementRenderTimingGuard(profiles);
  const std::string j1 = r1.ToJson();
  const std::string j2 = r2.ToJson();

  REQUIRE(j1 == j2);
  REQUIRE(HasNoRawControlBytes(j1));
  REQUIRE(j1.front() == '{' && j1.back() == '}');
  REQUIRE(j1.find(R"("profile_id":"id-\"q\"\\b\b\f\n\r\t\u0001\u001f\u0000tail")") !=
          std::string::npos);
  REQUIRE(j1.find(R"("name":"Name \"Quoted\" \\Slash\\ \b\f\n\r\t\u0002\u001e")") !=
          std::string::npos);
  REQUIRE(j1.find(R"("os_family":"linux")") != std::string::npos);
}

// ============================================================================
// Part 2: http3_priority_fpi_audit
// ============================================================================

void TestHttp3PriorityFpiAuditEmptyProfiles() {
  const std::vector<prismd::ProfileRecord> empty_profiles;
  const prismd::Http3PriorityFpiAuditReport report =
      prismd::BuildHttp3PriorityFpiAudit(empty_profiles);

  REQUIRE(report.http3_priority_update_normalized);
  REQUIRE(report.tls_early_data_zero_rtt_disabled);
  REQUIRE(report.fpi_service_worker_scope_isolated);
  REQUIRE(report.fpi_broadcast_channel_partitioned);
  REQUIRE(report.total_profiles == 0);
  REQUIRE(report.audited_profiles == 0);
  REQUIRE(report.audit_pct == 100.0);
  REQUIRE(report.profiles.empty());

  const std::string json = report.ToJson();
  REQUIRE(json == prismd::Http3PriorityFpiAuditToJson(report));
  REQUIRE(HasNoRawControlBytes(json));
  REQUIRE(
      json ==
      R"({"http3_priority_update_normalized":true,"tls_early_data_zero_rtt_disabled":true,"fpi_service_worker_scope_isolated":true,"fpi_broadcast_channel_partitioned":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00,"profiles":[]})");
}

void TestHttp3PriorityFpiAuditAuditedVsUnauditedProfiles() {
  // All active audited profiles across OS families -> 100.00%
  {
    const std::vector<prismd::ProfileRecord> profiles = {
        MakeProfile("h3-win", "Win Profile", "win11-rtx4070", false, "chromium"),
        MakeProfile("h3-mac", "Mac Profile", "macos14-m3pro", false, "gecko"),
        MakeProfile("h3-lin", "Linux Profile", "ubuntu24-mesa", false, "chromium"),
        MakeProfile("h3-and", "Android Profile", "android15-pixel", false, "chromium"),
        MakeProfile("h3-ios", "iOS Profile", "ipados-m2", false, "webkit"),
        MakeProfile("h3-unk", "Unknown OS", "custom-box-99", false, "chromium"),
    };
    const auto report = prismd::BuildHttp3PriorityFpiAudit(profiles);
    REQUIRE(report.total_profiles == 6);
    REQUIRE(report.audited_profiles == 6);
    REQUIRE(report.audit_pct == 100.0);
    REQUIRE(report.profiles.size() == 6);

    const std::vector<std::string> expected_os = {
        "windows", "macos", "linux", "android", "ios", "unknown"};
    for (std::size_t i = 0; i < profiles.size(); ++i) {
      const auto& entry = report.profiles[i];
      REQUIRE(entry.profile_id == profiles[i].id);
      REQUIRE(entry.name == profiles[i].name);
      REQUIRE(entry.os_family == expected_os[i]);
      REQUIRE(entry.anchored);
      REQUIRE(!entry.deleted);
      REQUIRE(entry.http3_priority_update_normalized);
      REQUIRE(entry.tls_early_data_zero_rtt_disabled);
      REQUIRE(entry.fpi_service_worker_scope_isolated);
      REQUIRE(entry.fpi_broadcast_channel_partitioned);
      REQUIRE(entry.audited);
    }
  }

  // Active unaudited profiles: missing anchor_id, missing id (anchored but unaudited), both empty.
  {
    const std::vector<prismd::ProfileRecord> unaudited = {
        MakeProfile("h3-no-anchor", "No Anchor", "", false),
        MakeProfile("", "No Id With Anchor", "darwin-m3", false),
        MakeProfile("", "Both Empty", "", false),
    };
    const auto report = prismd::BuildHttp3PriorityFpiAudit(unaudited);
    REQUIRE(report.total_profiles == 3);
    REQUIRE(report.audited_profiles == 0);
    REQUIRE(report.audit_pct == 0.0);
    REQUIRE(report.profiles.size() == 3);

    REQUIRE(!report.profiles[0].anchored);
    REQUIRE(report.profiles[0].os_family == "unknown");

    REQUIRE(report.profiles[1].anchored);
    REQUIRE(report.profiles[1].os_family == "macos");

    REQUIRE(!report.profiles[2].anchored);
    REQUIRE(report.profiles[2].os_family == "unknown");

    for (const auto& entry : report.profiles) {
      REQUIRE(!entry.deleted);
      REQUIRE(!entry.http3_priority_update_normalized);
      REQUIRE(!entry.tls_early_data_zero_rtt_disabled);
      REQUIRE(!entry.fpi_service_worker_scope_isolated);
      REQUIRE(!entry.fpi_broadcast_channel_partitioned);
      REQUIRE(!entry.audited);
    }

    const std::string json = report.ToJson();
    REQUIRE(json.find(R"("total_profiles":3,"audited_profiles":0,"audit_pct":0.00,"profiles":[)") !=
            std::string::npos);
  }
}

void TestHttp3PriorityFpiAuditDeletedProfilesHandling() {
  // All deleted profiles -> excluded completely; empty active set yields 100.00%.
  {
    const std::vector<prismd::ProfileRecord> all_deleted = {
        MakeProfile("h3-d1", "Del Audited", "win11-anchor", true),
        MakeProfile("h3-d2", "Del Unaudited", "", true),
        MakeProfile("", "Del Missing ID", "linux-anchor", true),
    };
    const auto report = prismd::BuildHttp3PriorityFpiAudit(all_deleted);
    REQUIRE(report.total_profiles == 0);
    REQUIRE(report.audited_profiles == 0);
    REQUIRE(report.audit_pct == 100.0);
    REQUIRE(report.profiles.empty());
  }

  // Mixed active audited, active unaudited, and deleted profiles -> deleted excluded.
  {
    const std::vector<prismd::ProfileRecord> mixed = {
        MakeProfile("h3-1", "Audited 1", "win10-a1", false),
        MakeProfile("h3-2", "Audited 2", "debian-a2", false),
        MakeProfile("h3-3", "Unaudited No Anchor", "", false),
        MakeProfile("h3-d1", "Deleted Audited", "macos-del", true),
        MakeProfile("h3-d2", "Deleted Unaudited", "", true),
    };
    const auto report = prismd::BuildHttp3PriorityFpiAudit(mixed);
    REQUIRE(report.total_profiles == 3);
    REQUIRE(report.audited_profiles == 2);
    REQUIRE(std::fabs(report.audit_pct - 66.67) < 1e-9);
    REQUIRE(report.profiles.size() == 3);
    REQUIRE(report.profiles[0].audited && !report.profiles[0].deleted);
    REQUIRE(report.profiles[1].audited && !report.profiles[1].deleted);
    REQUIRE(!report.profiles[2].audited && !report.profiles[2].deleted);

    const std::string json = report.ToJson();
    REQUIRE(json.find("h3-d1") == std::string::npos);
    REQUIRE(json.find("h3-d2") == std::string::npos);
    REQUIRE(json.find(R"("total_profiles":3,"audited_profiles":2,"audit_pct":66.67,"profiles":[)") !=
            std::string::npos);
  }

  // Verify explicit deleted=true field serializes properly in ToJson().
  {
    prismd::Http3PriorityFpiAuditReport report{};
    prismd::Http3PriorityFpiProfileAudit entry{};
    entry.profile_id = "h3-manual-del";
    entry.name = "Manual Deleted";
    entry.os_family = "linux";
    entry.anchored = true;
    entry.deleted = true;
    entry.audited = false;
    report.profiles.push_back(entry);

    const std::string json = report.ToJson();
    REQUIRE(json.find(R"("profile_id":"h3-manual-del","name":"Manual Deleted","os_family":"linux","anchored":true,"deleted":true)") !=
            std::string::npos);
  }
}

void TestHttp3PriorityFpiAuditPercentageCalculations() {
  struct RatioCase {
    std::size_t audited;
    std::size_t unaudited;
    double expected_pct;
    const char* expected_json_pct;
  };
  const std::vector<RatioCase> ratio_cases = {
      {0, 1, 0.0, "0.00"},
      {1, 3, 25.0, "25.00"},
      {1, 2, 33.33, "33.33"},
      {2, 1, 66.67, "66.67"},
      {1, 5, 16.67, "16.67"},
      {5, 1, 83.33, "83.33"},
      {3, 1, 75.0, "75.00"},
      {3, 0, 100.0, "100.00"},
  };

  for (const RatioCase& tc : ratio_cases) {
    std::vector<prismd::ProfileRecord> profiles;
    for (std::size_t i = 0; i < tc.audited; ++i) {
      profiles.push_back(MakeProfile("a-" + std::to_string(i), "Audited", "linux-ok", false));
    }
    for (std::size_t i = 0; i < tc.unaudited; ++i) {
      profiles.push_back(MakeProfile("u-" + std::to_string(i), "Unaudited", "", false));
    }
    profiles.push_back(MakeProfile("d-1", "Deleted", "win11-ok", true));

    const auto report = prismd::BuildHttp3PriorityFpiAudit(profiles);
    REQUIRE(report.total_profiles == tc.audited + tc.unaudited);
    REQUIRE(report.audited_profiles == tc.audited);
    REQUIRE(report.profiles.size() == tc.audited + tc.unaudited);
    REQUIRE(std::fabs(report.audit_pct - tc.expected_pct) < 1e-9);
    REQUIRE(report.ToJson().find(std::string(R"("audit_pct":)") + tc.expected_json_pct +
                                 R"(,"profiles":[)") != std::string::npos);
  }
}

void TestHttp3PriorityFpiAuditNonFiniteAndBoundaryPctClamping() {
  struct PctCase {
    double input;
    const char* expected_pct;
  };
  const std::vector<PctCase> pct_cases = {
      {std::numeric_limits<double>::quiet_NaN(), "0.00"},
      {std::numeric_limits<double>::signaling_NaN(), "0.00"},
      {std::numeric_limits<double>::infinity(), "0.00"},
      {-std::numeric_limits<double>::infinity(), "0.00"},
      {-99.99, "0.00"},
      {-0.01, "0.00"},
      {0.0, "0.00"},
      {33.334, "33.33"},
      {33.336, "33.34"},
      {100.0, "100.00"},
      {250.75, "100.00"},
  };

  for (const PctCase& tc : pct_cases) {
    prismd::Http3PriorityFpiAuditReport report{};
    report.audit_pct = tc.input;
    const std::string json = report.ToJson();
    REQUIRE(json == prismd::Http3PriorityFpiAuditToJson(report));
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find("nan") == std::string::npos);
    REQUIRE(json.find("NaN") == std::string::npos);
    REQUIRE(json.find("inf") == std::string::npos);
    REQUIRE(json.find("Inf") == std::string::npos);
    REQUIRE(json.find(std::string(R"("audit_pct":)") + tc.expected_pct + R"(,"profiles":[])") !=
            std::string::npos);
  }
}

void TestHttp3PriorityFpiAuditJsonStructureAndEscaping() {
  // Verify exact JSON key order and false/true serialization for all flags.
  {
    prismd::Http3PriorityFpiAuditReport report{};
    report.http3_priority_update_normalized = false;
    report.tls_early_data_zero_rtt_disabled = true;
    report.fpi_service_worker_scope_isolated = false;
    report.fpi_broadcast_channel_partitioned = true;
    report.total_profiles = 1;
    report.audited_profiles = 1;
    report.audit_pct = 100.0;

    prismd::Http3PriorityFpiProfileAudit entry{};
    entry.profile_id = "h3-1";
    entry.name = "Beta";
    entry.os_family = "macos";
    entry.anchored = true;
    entry.deleted = false;
    entry.http3_priority_update_normalized = true;
    entry.tls_early_data_zero_rtt_disabled = false;
    entry.fpi_service_worker_scope_isolated = true;
    entry.fpi_broadcast_channel_partitioned = false;
    entry.audited = true;
    report.profiles.push_back(entry);

    const std::string json = report.ToJson();
    REQUIRE(json == prismd::Http3PriorityFpiAuditToJson(report));
    REQUIRE(
        json ==
        R"({"http3_priority_update_normalized":false,"tls_early_data_zero_rtt_disabled":true,"fpi_service_worker_scope_isolated":false,"fpi_broadcast_channel_partitioned":true,"total_profiles":1,"audited_profiles":1,"audit_pct":100.00,"profiles":[{"profile_id":"h3-1","name":"Beta","os_family":"macos","anchored":true,"deleted":false,"http3_priority_update_normalized":true,"tls_early_data_zero_rtt_disabled":false,"fpi_service_worker_scope_isolated":true,"fpi_broadcast_channel_partitioned":false,"audited":true}]})");
  }

  // Verify JSON escaping for quotes, backslashes, and control characters in profile fields.
  const std::string id_special = std::string("h3-\"q\"\\b\b\f\n\r\t\x01\x1f") +
                                 std::string(1, '\0') + "end";
  const std::string name_special = "HTTP3 \"Audit\" \\FPI\\ \b\f\n\r\t\x03\x1d";
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile(id_special, name_special, "win11-\"anchor\"\\\x04", false, "chromium"),
      MakeProfile("h3-unanchored", "Quotes \"Here\" \\", "", false, "gecko"),
      MakeProfile("h3-deleted", "Deleted \"Ctrl\"\x01", "linux-del", true, "chromium"),
  };

  const auto r1 = prismd::BuildHttp3PriorityFpiAudit(profiles);
  const auto r2 = prismd::BuildHttp3PriorityFpiAudit(profiles);
  const std::string j1 = r1.ToJson();
  const std::string j2 = r2.ToJson();

  REQUIRE(r1.total_profiles == 2);
  REQUIRE(r1.audited_profiles == 1);
  REQUIRE(std::fabs(r1.audit_pct - 50.0) < 1e-9);
  REQUIRE(j1 == j2);
  REQUIRE(HasNoRawControlBytes(j1));
  REQUIRE(j1.front() == '{' && j1.back() == '}');
  REQUIRE(j1.find(R"("profile_id":"h3-\"q\"\\b\b\f\n\r\t\u0001\u001f\u0000end")") !=
          std::string::npos);
  REQUIRE(j1.find(R"("name":"HTTP3 \"Audit\" \\FPI\\ \b\f\n\r\t\u0003\u001d")") !=
          std::string::npos);
  REQUIRE(j1.find(R"("os_family":"windows")") != std::string::npos);
  REQUIRE(j1.find("h3-deleted") == std::string::npos);
}

}  // namespace

int main() {
  constexpr int kTotalTestCases = 12;
  TestElementRenderTimingGuardEmptyProfiles();
  TestElementRenderTimingGuardFullyAnchoredProfiles();
  TestElementRenderTimingGuardDeletedUnanchoredAndIncompleteProfiles();
  TestElementRenderTimingGuardBoundaryAndNonFiniteClamping();
  TestElementRenderTimingGuardPercentageCalculations();
  TestElementRenderTimingGuardJsonStructureAndStringEscaping();
  TestHttp3PriorityFpiAuditEmptyProfiles();
  TestHttp3PriorityFpiAuditAuditedVsUnauditedProfiles();
  TestHttp3PriorityFpiAuditDeletedProfilesHandling();
  TestHttp3PriorityFpiAuditPercentageCalculations();
  TestHttp3PriorityFpiAuditNonFiniteAndBoundaryPctClamping();
  TestHttp3PriorityFpiAuditJsonStructureAndEscaping();

  std::cout
      << R"({"suite":"prismd_element_render_timing_and_http3_priority","test_cases":)"
      << kTotalTestCases << R"(,"status":"PASS"})"
      << "\n";
  return 0;
}
