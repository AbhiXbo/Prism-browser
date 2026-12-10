// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 WebGPU/ICE Jitter Guard and
// QUIC Stream FPI Audit Inspectors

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
#include "quic_stream_fpi_audit.h"
#include "webgpu_ice_jitter_guard.h"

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
  TempDirGuard tmp(MakeTempDir("prismd_webgpu_ice_quic_stream_empty"));
  prismd::ProfileStore store(tmp.path);

  const prismd::WebGpuIceJitterGuardReport guard_report =
      prismd::BuildWebGpuIceJitterGuard(store);
  REQUIRE(guard_report.webgpu_bind_groups_vertex_buffers_clamped);
  REQUIRE(guard_report.webgpu_bind_groups_vertex_buffers_tier ==
          prismd::kWebGpuBindGroupsVertexBuffersTierLow);
  REQUIRE(guard_report.webrtc_ice_rtt_jitter_coarsened);
  REQUIRE(guard_report.webrtc_ice_jitter_quantum_ms ==
          prismd::kWebRtcIceJitterQuantumMs);
  REQUIRE(guard_report.canvas_image_smoothing_quality_normalized);
  REQUIRE(guard_report.bundled_font_stretch_optical_anchored);
  REQUIRE(guard_report.total_profiles == 0);
  REQUIRE(guard_report.guarded_profiles == 0);
  REQUIRE(guard_report.guard_pct == 100.0);

  const std::string guard_json = guard_report.ToJson();
  REQUIRE(guard_json == prismd::WebGpuIceJitterGuardToJson(guard_report));
  REQUIRE(HasNoRawControlBytes(guard_json));
  REQUIRE(
      guard_json ==
      R"({"webgpu_bind_groups_vertex_buffers_clamped":true,"webgpu_bind_groups_vertex_buffers_tier":24,"webrtc_ice_rtt_jitter_coarsened":true,"webrtc_ice_jitter_quantum_ms":2.00,"canvas_image_smoothing_quality_normalized":true,"bundled_font_stretch_optical_anchored":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})");

  const prismd::QuicStreamFpiAuditReport audit_report =
      prismd::BuildQuicStreamFpiAudit(store);
  REQUIRE(audit_report.quic_bidi_local_stream_data_anchored);
  REQUIRE(audit_report.tls_supported_versions_grease_coherent);
  REQUIRE(audit_report.fpi_shared_worker_broadcast_partitioned);
  REQUIRE(audit_report.fpi_cache_storage_opaque_padded);
  REQUIRE(audit_report.total_profiles == 0);
  REQUIRE(audit_report.audited_profiles == 0);
  REQUIRE(audit_report.audit_pct == 100.0);

  const std::string audit_json = audit_report.ToJson();
  REQUIRE(audit_json == prismd::QuicStreamFpiAuditToJson(audit_report));
  REQUIRE(HasNoRawControlBytes(audit_json));
  REQUIRE(
      audit_json ==
      R"({"quic_bidi_local_stream_data_anchored":true,"tls_supported_versions_grease_coherent":true,"fpi_shared_worker_broadcast_partitioned":true,"fpi_cache_storage_opaque_padded":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})");
}

void TestActiveDeletedAndUnanchoredProfiles() {
  TempDirGuard tmp(MakeTempDir("prismd_webgpu_ice_quic_stream_profiles"));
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
    const auto g = prismd::BuildWebGpuIceJitterGuard(store);
    const auto a = prismd::BuildQuicStreamFpiAudit(store);
    REQUIRE(g.total_profiles == 3 && g.guarded_profiles == 3);
    REQUIRE(g.guard_pct == 100.0);
    REQUIRE(a.total_profiles == 3 && a.audited_profiles == 3);
    REQUIRE(a.audit_pct == 100.0);
    REQUIRE(g.ToJson().find("\"guard_pct\":100.00}") != std::string::npos);
    REQUIRE(a.ToJson().find("\"audit_pct\":100.00}") != std::string::npos);
  }

  // Delete one profile -> excluded from totals, still 100.00% across 2 active
  REQUIRE(store.DeleteProfile(p2.id));
  {
    const auto g = prismd::BuildWebGpuIceJitterGuard(store);
    const auto a = prismd::BuildQuicStreamFpiAudit(store);
    REQUIRE(g.total_profiles == 2 && g.guarded_profiles == 2);
    REQUIRE(g.guard_pct == 100.0);
    REQUIRE(a.total_profiles == 2 && a.audited_profiles == 2);
    REQUIRE(a.audit_pct == 100.0);
  }

  // Append an active unanchored profile and a deleted unanchored profile to
  // profiles.wal.tsv to exercise partial coverage (2 of 3 = 66.67%) on reload.
  {
    std::ofstream wal(tmp.path / "profiles.wal.tsv",
                      std::ios::out | std::ios::binary | std::ios::app);
    REQUIRE(wal.is_open());
    wal << "prof-unanchored01\tUnanchored Active\t\tchromium\t2026-12-09T00:00:00Z\t0\n";
    wal << "prof-unanchored02\tUnanchored Deleted\t\tgecko\t2026-12-09T00:00:01Z\t1\n";
    wal.flush();
    REQUIRE(wal.good());
  }

  prismd::ProfileStore reloaded(tmp.path);
  {
    const auto g = prismd::BuildWebGpuIceJitterGuard(reloaded);
    const auto a = prismd::BuildQuicStreamFpiAudit(reloaded);
    REQUIRE(g.total_profiles == 3 && g.guarded_profiles == 2);
    REQUIRE(std::fabs(g.guard_pct - 66.67) < 1e-9);
    REQUIRE(a.total_profiles == 3 && a.audited_profiles == 2);
    REQUIRE(std::fabs(a.audit_pct - 66.67) < 1e-9);

    const std::string gj = g.ToJson();
    const std::string aj = a.ToJson();
    REQUIRE(HasNoRawControlBytes(gj));
    REQUIRE(HasNoRawControlBytes(aj));
    REQUIRE(gj.find("\"total_profiles\":3,\"guarded_profiles\":2,\"guard_pct\":66.67}") !=
            std::string::npos);
    REQUIRE(aj.find("\"total_profiles\":3,\"audited_profiles\":2,\"audit_pct\":66.67}") !=
            std::string::npos);

    // Second reload confirms determinism
    prismd::ProfileStore reloaded2(tmp.path);
    REQUIRE(prismd::BuildWebGpuIceJitterGuard(reloaded2).ToJson() == gj);
    REQUIRE(prismd::BuildQuicStreamFpiAudit(reloaded2).ToJson() == aj);
  }

  // Delete remaining anchored profiles -> 0 of 1 active = 0.00%
  REQUIRE(reloaded.DeleteProfile(p1.id));
  REQUIRE(reloaded.DeleteProfile(p3.id));
  {
    const auto g = prismd::BuildWebGpuIceJitterGuard(reloaded);
    const auto a = prismd::BuildQuicStreamFpiAudit(reloaded);
    REQUIRE(g.total_profiles == 1 && g.guarded_profiles == 0);
    REQUIRE(g.guard_pct == 0.0);
    REQUIRE(a.total_profiles == 1 && a.audited_profiles == 0);
    REQUIRE(a.audit_pct == 0.0);
    REQUIRE(g.ToJson().find("\"guard_pct\":0.00}") != std::string::npos);
    REQUIRE(a.ToJson().find("\"audit_pct\":0.00}") != std::string::npos);
  }
}

void TestAdversarialPercentagesAndFlagsSerialization() {
  struct PctCase {
    double input;
    const char* expected_suffix;
  };
  const std::vector<PctCase> cases = {
      {std::numeric_limits<double>::quiet_NaN(), "0.00}"},
      {std::numeric_limits<double>::infinity(), "0.00}"},
      {-std::numeric_limits<double>::infinity(), "0.00}"},
      {-99.99, "0.00}"},
      {-0.01, "0.00}"},
      {0.0, "0.00}"},
      {33.334, "33.33}"},
      {33.336, "33.34}"},
      {100.0, "100.00}"},
      {250.75, "100.00}"},
  };

  // Verify negative zero normalization on WebGpuIceJitterGuardReport
  {
    prismd::WebGpuIceJitterGuardReport neg_zero{};
    neg_zero.guard_pct = -0.0;
    const std::string nz = neg_zero.ToJson();
    REQUIRE(nz.find("-0.00") == std::string::npos);
    REQUIRE(nz.find("\"guard_pct\":0.00}") != std::string::npos);
  }

  for (const PctCase& tc : cases) {
    prismd::WebGpuIceJitterGuardReport g{};
    g.webgpu_bind_groups_vertex_buffers_clamped = false;
    g.webgpu_bind_groups_vertex_buffers_tier =
        prismd::kWebGpuBindGroupsVertexBuffersTierHigh;
    g.webrtc_ice_rtt_jitter_coarsened = true;
    g.webrtc_ice_jitter_quantum_ms = 2.5;
    g.canvas_image_smoothing_quality_normalized = false;
    g.bundled_font_stretch_optical_anchored = true;
    g.total_profiles = 10;
    g.guarded_profiles = 4;
    g.guard_pct = tc.input;

    const std::string gj = prismd::WebGpuIceJitterGuardToJson(g);
    REQUIRE(gj == g.ToJson());
    REQUIRE(HasNoRawControlBytes(gj));
    REQUIRE(gj.find("nan") == std::string::npos);
    REQUIRE(gj.find("NaN") == std::string::npos);
    REQUIRE(gj.find("inf") == std::string::npos);
    REQUIRE(gj.find("Inf") == std::string::npos);
    REQUIRE(gj.find("-0.00") == std::string::npos);
    REQUIRE(gj.find(R"("webgpu_bind_groups_vertex_buffers_clamped":false)") !=
            std::string::npos);
    REQUIRE(gj.find(R"("webgpu_bind_groups_vertex_buffers_tier":32)") !=
            std::string::npos);
    REQUIRE(gj.find(R"("webrtc_ice_rtt_jitter_coarsened":true)") !=
            std::string::npos);
    REQUIRE(gj.find(R"("webrtc_ice_jitter_quantum_ms":2.50)") !=
            std::string::npos);
    REQUIRE(gj.find(R"("canvas_image_smoothing_quality_normalized":false)") !=
            std::string::npos);
    REQUIRE(gj.find(R"("bundled_font_stretch_optical_anchored":true)") !=
            std::string::npos);
    REQUIRE(gj.find(std::string("\"guard_pct\":") + tc.expected_suffix) !=
            std::string::npos);

    prismd::QuicStreamFpiAuditReport a{};
    a.quic_bidi_local_stream_data_anchored = false;
    a.tls_supported_versions_grease_coherent = true;
    a.fpi_shared_worker_broadcast_partitioned = false;
    a.fpi_cache_storage_opaque_padded = true;
    a.total_profiles = 10;
    a.audited_profiles = 4;
    a.audit_pct = tc.input;

    const std::string aj = prismd::QuicStreamFpiAuditToJson(a);
    REQUIRE(aj == a.ToJson());
    REQUIRE(HasNoRawControlBytes(aj));
    REQUIRE(aj.find("nan") == std::string::npos);
    REQUIRE(aj.find("NaN") == std::string::npos);
    REQUIRE(aj.find("inf") == std::string::npos);
    REQUIRE(aj.find("Inf") == std::string::npos);
    REQUIRE(aj.find("-0.00") == std::string::npos);
    REQUIRE(aj.find(R"("quic_bidi_local_stream_data_anchored":false)") !=
            std::string::npos);
    REQUIRE(aj.find(R"("tls_supported_versions_grease_coherent":true)") !=
            std::string::npos);
    REQUIRE(aj.find(R"("fpi_shared_worker_broadcast_partitioned":false)") !=
            std::string::npos);
    REQUIRE(aj.find(R"("fpi_cache_storage_opaque_padded":true)") !=
            std::string::npos);
    REQUIRE(aj.find(std::string("\"audit_pct\":") + tc.expected_suffix) !=
            std::string::npos);
  }
}

void TestAdversarialTierAndQuantumClamping() {
  struct TierCase {
    std::uint32_t input;
    const char* expected_fragment;
  };
  const std::vector<TierCase> tier_cases = {
      {0U, R"("webgpu_bind_groups_vertex_buffers_tier":24,)"},
      {1U, R"("webgpu_bind_groups_vertex_buffers_tier":24,)"},
      {23U, R"("webgpu_bind_groups_vertex_buffers_tier":24,)"},
      {24U, R"("webgpu_bind_groups_vertex_buffers_tier":24,)"},
      {25U, R"("webgpu_bind_groups_vertex_buffers_tier":24,)"},
      {31U, R"("webgpu_bind_groups_vertex_buffers_tier":24,)"},
      {32U, R"("webgpu_bind_groups_vertex_buffers_tier":32,)"},
      {33U, R"("webgpu_bind_groups_vertex_buffers_tier":32,)"},
      {64U, R"("webgpu_bind_groups_vertex_buffers_tier":32,)"},
      {std::numeric_limits<std::uint32_t>::max(),
       R"("webgpu_bind_groups_vertex_buffers_tier":32,)"},
  };

  for (const TierCase& tc : tier_cases) {
    prismd::WebGpuIceJitterGuardReport r{};
    r.webgpu_bind_groups_vertex_buffers_tier = tc.input;
    const std::string json = r.ToJson();
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find(tc.expected_fragment) != std::string::npos);
    REQUIRE(json == prismd::WebGpuIceJitterGuardToJson(r));
  }

  struct QuantumCase {
    double input;
    const char* expected_fragment;
  };
  const std::vector<QuantumCase> quantum_cases = {
      {std::numeric_limits<double>::quiet_NaN(),
       R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {std::numeric_limits<double>::infinity(),
       R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {-std::numeric_limits<double>::infinity(),
       R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {-10.5, R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {-0.0, R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {0.0, R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {0.004, R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {0.006, R"("webrtc_ice_jitter_quantum_ms":0.01,)"},
      {1.234, R"("webrtc_ice_jitter_quantum_ms":1.23,)"},
      {1.236, R"("webrtc_ice_jitter_quantum_ms":1.24,)"},
      {2.0, R"("webrtc_ice_jitter_quantum_ms":2.00,)"},
      {15.75, R"("webrtc_ice_jitter_quantum_ms":15.75,)"},
  };

  for (const QuantumCase& qc : quantum_cases) {
    prismd::WebGpuIceJitterGuardReport r{};
    r.webrtc_ice_jitter_quantum_ms = qc.input;
    const std::string json = r.ToJson();
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find("nan") == std::string::npos);
    REQUIRE(json.find("inf") == std::string::npos);
    REQUIRE(json.find("-0.00") == std::string::npos);
    REQUIRE(json.find(qc.expected_fragment) != std::string::npos);
    REQUIRE(json == prismd::WebGpuIceJitterGuardToJson(r));
  }
}

void TestDeterminismAndControlCharProfileNames() {
  TempDirGuard tmp(MakeTempDir("prismd_webgpu_ice_quic_stream_det"));
  prismd::ProfileStore store(tmp.path);
  store.CreateProfile("Alpha \"Quoted\"\\Ctrl\x01\x7f", "anchor-a", "chromium");
  store.CreateProfile("Beta", "", "gecko");  // receives default anchor
  store.CreateProfile("Gamma", "anchor-c", "chromium");

  const std::string g1 = prismd::BuildWebGpuIceJitterGuard(store).ToJson();
  const std::string g2 = prismd::BuildWebGpuIceJitterGuard(store).ToJson();
  const std::string a1 = prismd::BuildQuicStreamFpiAudit(store).ToJson();
  const std::string a2 = prismd::BuildQuicStreamFpiAudit(store).ToJson();
  REQUIRE(g1 == g2);
  REQUIRE(a1 == a2);
  REQUIRE(HasNoRawControlBytes(g1));
  REQUIRE(HasNoRawControlBytes(a1));
  REQUIRE(g1.find("\"total_profiles\":3,\"guarded_profiles\":3,\"guard_pct\":100.00}") !=
          std::string::npos);
  REQUIRE(a1.find("\"total_profiles\":3,\"audited_profiles\":3,\"audit_pct\":100.00}") !=
          std::string::npos);
}

}  // namespace

int main() {
  TestEmptyStoreGuardsAndAudit();
  TestActiveDeletedAndUnanchoredProfiles();
  TestAdversarialPercentagesAndFlagsSerialization();
  TestAdversarialTierAndQuantumClamping();
  TestDeterminismAndControlCharProfileNames();
  std::cout
      << R"({"suite":"prismd_webgpu_ice_and_quic_stream_guards","status":"PASS"})"
      << "\n";
  return 0;
}
