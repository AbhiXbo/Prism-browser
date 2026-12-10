// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 ScrollTimeline Privacy Guard and
// QUIC UDP Payload Audit Inspectors

#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "profile_store.h"
#include "quic_udp_payload_audit.h"
#include "scroll_timeline_privacy_guard.h"

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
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
  static uint64_t counter = 0;
  ++counter;
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      (prefix + "_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
       std::to_string(static_cast<long long>(now)) + "_" +
       std::to_string(counter));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

bool HasNoRawControlBytes(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return false;
    }
  }
  return true;
}

void TestEmptyStoreGuardsAndAudit() {
  TempDirGuard tmp(MakeTempDir("prismd_scroll_quic_empty"));
  prismd::ProfileStore store(tmp.path);

  const prismd::ScrollTimelinePrivacyGuardReport scroll_report =
      prismd::BuildScrollTimelinePrivacyGuard(store);
  REQUIRE(scroll_report.scroll_timeline_progress_coarsened);
  REQUIRE(scroll_report.view_transition_ready_quantized);
  REQUIRE(scroll_report.path2d_winding_rule_deterministic);
  REQUIRE(scroll_report.webgl2_transform_feedback_capped);
  REQUIRE(scroll_report.total_profiles == 0);
  REQUIRE(scroll_report.guarded_profiles == 0);
  REQUIRE(scroll_report.guard_pct == 100.0);

  const std::string scroll_json = scroll_report.ToJson();
  REQUIRE(scroll_json == prismd::ScrollTimelinePrivacyGuardToJson(scroll_report));
  REQUIRE(HasNoRawControlBytes(scroll_json));
  REQUIRE(
      scroll_json ==
      R"({"scroll_timeline_progress_coarsened":true,"view_transition_ready_quantized":true,"path2d_winding_rule_deterministic":true,"webgl2_transform_feedback_capped":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})");

  const prismd::QuicUdpPayloadAuditReport quic_report =
      prismd::BuildQuicUdpPayloadAudit(store);
  REQUIRE(quic_report.quic_max_udp_payload_anchored);
  REQUIRE(quic_report.tls_alps_codepoint_ordered);
  REQUIRE(quic_report.webrtc_sctp_max_message_anchored);
  REQUIRE(quic_report.wasm_memory64_pages_clamped);
  REQUIRE(quic_report.total_profiles == 0);
  REQUIRE(quic_report.audited_profiles == 0);
  REQUIRE(quic_report.audit_pct == 100.0);

  const std::string quic_json = quic_report.ToJson();
  REQUIRE(quic_json == prismd::QuicUdpPayloadAuditToJson(quic_report));
  REQUIRE(HasNoRawControlBytes(quic_json));
  REQUIRE(
      quic_json ==
      R"({"quic_max_udp_payload_anchored":true,"tls_alps_codepoint_ordered":true,"webrtc_sctp_max_message_anchored":true,"wasm_memory64_pages_clamped":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})");
}

void TestActiveDeletedAndUnanchoredProfiles() {
  TempDirGuard tmp(MakeTempDir("prismd_scroll_quic_profiles"));
  prismd::ProfileStore store(tmp.path);

  const prismd::ProfileRecord p1 =
      store.CreateProfile("Work Win11", "win11-rtx4070-en-us", "chromium");
  const prismd::ProfileRecord p2 =
      store.CreateProfile("Research macOS", "macos14-m3pro-en-us", "gecko");
  const prismd::ProfileRecord p3 =
      store.CreateProfile("Ops Linux", "linux-mesa-en-us", "chromium");
  REQUIRE(!p1.id.empty() && !p2.id.empty() && !p3.id.empty());

  // All 3 active anchored profiles -> 100.00%
  {
    const auto s = prismd::BuildScrollTimelinePrivacyGuard(store);
    const auto q = prismd::BuildQuicUdpPayloadAudit(store);
    REQUIRE(s.total_profiles == 3 && s.guarded_profiles == 3);
    REQUIRE(s.guard_pct == 100.0);
    REQUIRE(q.total_profiles == 3 && q.audited_profiles == 3);
    REQUIRE(q.audit_pct == 100.0);
    REQUIRE(s.ToJson().find("\"guard_pct\":100.00") != std::string::npos);
    REQUIRE(q.ToJson().find("\"audit_pct\":100.00") != std::string::npos);
  }

  // Delete one profile -> excluded from totals, still 100.00% across 2 active
  REQUIRE(store.DeleteProfile(p2.id));
  {
    const auto s = prismd::BuildScrollTimelinePrivacyGuard(store);
    const auto q = prismd::BuildQuicUdpPayloadAudit(store);
    REQUIRE(s.total_profiles == 2 && s.guarded_profiles == 2);
    REQUIRE(s.guard_pct == 100.0);
    REQUIRE(q.total_profiles == 2 && q.audited_profiles == 2);
    REQUIRE(q.audit_pct == 100.0);
  }

  // Append an unanchored active profile (empty anchor_id column) directly in
  // profiles.wal.tsv to exercise partial coverage (2 of 3 = 66.67%) on reload.
  {
    std::ofstream wal(tmp.path / "profiles.wal.tsv",
                      std::ios::out | std::ios::binary | std::ios::app);
    REQUIRE(wal.is_open());
    wal << "prof-unanchored01\tUnanchored Profile\t\tchromium\t2026-12-09T00:00:00Z\t0\n";
    wal.flush();
    REQUIRE(wal.good());
  }

  prismd::ProfileStore reloaded(tmp.path);
  {
    const auto s = prismd::BuildScrollTimelinePrivacyGuard(reloaded);
    const auto q = prismd::BuildQuicUdpPayloadAudit(reloaded);
    REQUIRE(s.total_profiles == 3 && s.guarded_profiles == 2);
    REQUIRE(std::fabs(s.guard_pct - 66.67) < 1e-9);
    REQUIRE(q.total_profiles == 3 && q.audited_profiles == 2);
    REQUIRE(std::fabs(q.audit_pct - 66.67) < 1e-9);

    const std::string sj = s.ToJson();
    const std::string qj = q.ToJson();
    REQUIRE(HasNoRawControlBytes(sj));
    REQUIRE(HasNoRawControlBytes(qj));
    REQUIRE(sj.find("\"total_profiles\":3,\"guarded_profiles\":2,\"guard_pct\":66.67}") !=
            std::string::npos);
    REQUIRE(qj.find("\"total_profiles\":3,\"audited_profiles\":2,\"audit_pct\":66.67}") !=
            std::string::npos);

    // Second reload confirms determinism
    prismd::ProfileStore reloaded2(tmp.path);
    REQUIRE(prismd::BuildScrollTimelinePrivacyGuard(reloaded2).ToJson() == sj);
    REQUIRE(prismd::BuildQuicUdpPayloadAudit(reloaded2).ToJson() == qj);
  }

  // Delete the remaining anchored profiles -> 0 of 1 = 0.00%
  REQUIRE(reloaded.DeleteProfile(p1.id));
  REQUIRE(reloaded.DeleteProfile(p3.id));
  {
    const auto s = prismd::BuildScrollTimelinePrivacyGuard(reloaded);
    const auto q = prismd::BuildQuicUdpPayloadAudit(reloaded);
    REQUIRE(s.total_profiles == 1 && s.guarded_profiles == 0);
    REQUIRE(s.guard_pct == 0.0);
    REQUIRE(q.total_profiles == 1 && q.audited_profiles == 0);
    REQUIRE(q.audit_pct == 0.0);
    REQUIRE(s.ToJson().find("\"guard_pct\":0.00}") != std::string::npos);
    REQUIRE(q.ToJson().find("\"audit_pct\":0.00}") != std::string::npos);
  }
}

void TestBoundaryClampingAndNonFiniteSerialization() {
  struct PctCase {
    double input;
    const char* expected_suffix;
  };
  const std::vector<PctCase> cases = {
      {std::numeric_limits<double>::quiet_NaN(), "0.00}"},
      {std::numeric_limits<double>::infinity(), "0.00}"},
      {-std::numeric_limits<double>::infinity(), "0.00}"},
      {-12.34, "0.00}"},
      {0.0, "0.00}"},
      {33.334, "33.33}"},
      {33.336, "33.34}"},
      {100.0, "100.00}"},
      {250.75, "100.00}"},
  };

  // Verify negative zero normalization on ScrollTimelinePrivacyGuardReport
  {
    prismd::ScrollTimelinePrivacyGuardReport neg_zero{};
    neg_zero.guard_pct = -0.0;
    const std::string nz = neg_zero.ToJson();
    REQUIRE(nz.find("-0.00") == std::string::npos);
    REQUIRE(nz.find("\"guard_pct\":0.00}") != std::string::npos);
  }

  for (const PctCase& tc : cases) {
    prismd::ScrollTimelinePrivacyGuardReport s{};
    s.scroll_timeline_progress_coarsened = false;
    s.view_transition_ready_quantized = true;
    s.path2d_winding_rule_deterministic = false;
    s.webgl2_transform_feedback_capped = true;
    s.total_profiles = 10;
    s.guarded_profiles = 4;
    s.guard_pct = tc.input;

    const std::string sj = prismd::ScrollTimelinePrivacyGuardToJson(s);
    REQUIRE(HasNoRawControlBytes(sj));
    REQUIRE(sj.find("nan") == std::string::npos);
    REQUIRE(sj.find("inf") == std::string::npos);
    REQUIRE(sj.find("-0.00") == std::string::npos);
    REQUIRE(sj.find(R"("scroll_timeline_progress_coarsened":false)") !=
            std::string::npos);
    REQUIRE(sj.find(R"("path2d_winding_rule_deterministic":false)") !=
            std::string::npos);
    REQUIRE(sj.find(std::string("\"guard_pct\":") + tc.expected_suffix) !=
            std::string::npos);

    prismd::QuicUdpPayloadAuditReport q{};
    q.quic_max_udp_payload_anchored = false;
    q.tls_alps_codepoint_ordered = true;
    q.webrtc_sctp_max_message_anchored = false;
    q.wasm_memory64_pages_clamped = true;
    q.total_profiles = 10;
    q.audited_profiles = 4;
    q.audit_pct = tc.input;

    const std::string qj = prismd::QuicUdpPayloadAuditToJson(q);
    REQUIRE(HasNoRawControlBytes(qj));
    REQUIRE(qj.find("nan") == std::string::npos);
    REQUIRE(qj.find("inf") == std::string::npos);
    REQUIRE(qj.find("-0.00") == std::string::npos);
    REQUIRE(qj.find(R"("quic_max_udp_payload_anchored":false)") !=
            std::string::npos);
    REQUIRE(qj.find(R"("webrtc_sctp_max_message_anchored":false)") !=
            std::string::npos);
    REQUIRE(qj.find(std::string("\"audit_pct\":") + tc.expected_suffix) !=
            std::string::npos);
  }
}

void TestDeterminismAndControlCharProfileNames() {
  TempDirGuard tmp(MakeTempDir("prismd_scroll_quic_det"));
  prismd::ProfileStore store(tmp.path);
  store.CreateProfile("Alpha \"Quoted\"\\Ctrl\x01\x7f", "anchor-a", "chromium");
  store.CreateProfile("Beta", "", "gecko");  // receives default anchor
  store.CreateProfile("Gamma", "anchor-c", "chromium");

  const std::string s1 = prismd::BuildScrollTimelinePrivacyGuard(store).ToJson();
  const std::string s2 = prismd::BuildScrollTimelinePrivacyGuard(store).ToJson();
  const std::string q1 = prismd::BuildQuicUdpPayloadAudit(store).ToJson();
  const std::string q2 = prismd::BuildQuicUdpPayloadAudit(store).ToJson();
  REQUIRE(s1 == s2);
  REQUIRE(q1 == q2);
  REQUIRE(HasNoRawControlBytes(s1));
  REQUIRE(HasNoRawControlBytes(q1));
  REQUIRE(s1.find("\"total_profiles\":3,\"guarded_profiles\":3,\"guard_pct\":100.00}") !=
          std::string::npos);
  REQUIRE(q1.find("\"total_profiles\":3,\"audited_profiles\":3,\"audit_pct\":100.00}") !=
          std::string::npos);
}

}  // namespace

int main() {
  TestEmptyStoreGuardsAndAudit();
  TestActiveDeletedAndUnanchoredProfiles();
  TestBoundaryClampingAndNonFiniteSerialization();
  TestDeterminismAndControlCharProfileNames();
  std::cout << R"({"suite":"prismd_scroll_timeline_and_quic_udp_guards","status":"PASS"})"
            << "\n";
  return 0;
}
