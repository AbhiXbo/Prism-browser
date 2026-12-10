// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Standalone C++20 Unit Test Suite for WebGPU Sampler Anisotropy Guard
// and TLS KeyUpdate & FPI Audit Inspectors

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "profile_store.h"
#include "tls_key_update_fpi_audit.h"
#include "webgpu_sampler_anisotropy_guard.h"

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
    if (uch < 0x20U || uch == 0x7FU) {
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

void TestWebGpuSamplerGuardEmptyProfiles() {
  const std::vector<prismd::ProfileRecord> empty_profiles;
  const prismd::WebGpuSamplerAnisotropyGuardReport report =
      prismd::BuildWebGpuSamplerAnisotropyGuard(empty_profiles);

  REQUIRE(report.webgpu_sampler_anisotropy_clamped);
  REQUIRE(report.webgpu_max_anisotropy_cap == prismd::kWebGpuMaxAnisotropyCapDefault);
  REQUIRE(report.webgpu_max_anisotropy_cap == 4U);
  REQUIRE(report.webgl2_shader_precision_normalized);
  REQUIRE(report.canvas_text_rendering_anchored);
  REQUIRE(report.bundled_font_optical_sizing_anchored);
  REQUIRE(report.total_profiles == 0);
  REQUIRE(report.guarded_profiles == 0);
  REQUIRE(report.guard_pct == 100.0);

  const std::string json = report.ToJson();
  REQUIRE(json == prismd::WebGpuSamplerAnisotropyGuardToJson(report));
  REQUIRE(HasNoRawControlBytes(json));
  REQUIRE(
      json ==
      R"({"webgpu_sampler_anisotropy_clamped":true,"webgpu_max_anisotropy_cap":4,"webgl2_shader_precision_normalized":true,"canvas_text_rendering_anchored":true,"bundled_font_optical_sizing_anchored":true,"total_profiles":0,"guarded_profiles":0,"guard_pct":100.00})");
}

void TestWebGpuSamplerGuardFullyAnchoredProfiles() {
  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile("prof-01", "Work Win11", "win11-rtx4070-en-us", false, "chromium"),
      MakeProfile("prof-02", "Research macOS", "macos14-m3pro-en-us", false, "gecko"),
      MakeProfile("prof-03", "Ops Linux", "linux-mesa-en-us", false, "chromium"),
  };

  const prismd::WebGpuSamplerAnisotropyGuardReport report =
      prismd::BuildWebGpuSamplerAnisotropyGuard(profiles);
  REQUIRE(report.webgpu_sampler_anisotropy_clamped);
  REQUIRE(report.webgpu_max_anisotropy_cap == prismd::kWebGpuMaxAnisotropyCapDefault);
  REQUIRE(report.webgl2_shader_precision_normalized);
  REQUIRE(report.canvas_text_rendering_anchored);
  REQUIRE(report.bundled_font_optical_sizing_anchored);
  REQUIRE(report.total_profiles == 3);
  REQUIRE(report.guarded_profiles == 3);
  REQUIRE(report.guard_pct == 100.0);

  const std::string json = report.ToJson();
  REQUIRE(json == prismd::WebGpuSamplerAnisotropyGuardToJson(report));
  REQUIRE(HasNoRawControlBytes(json));
  REQUIRE(
      json ==
      R"({"webgpu_sampler_anisotropy_clamped":true,"webgpu_max_anisotropy_cap":4,"webgl2_shader_precision_normalized":true,"canvas_text_rendering_anchored":true,"bundled_font_optical_sizing_anchored":true,"total_profiles":3,"guarded_profiles":3,"guard_pct":100.00})");
}

void TestWebGpuSamplerGuardDeletedUnanchoredAndIncompleteProfiles() {
  // All deleted profiles should behave identically to an empty active set.
  {
    const std::vector<prismd::ProfileRecord> all_deleted = {
        MakeProfile("prof-d1", "Deleted Anchored", "anchor-1", true),
        MakeProfile("prof-d2", "Deleted Unanchored", "", true),
        MakeProfile("", "Deleted Empty Id", "anchor-2", true),
    };
    const auto report = prismd::BuildWebGpuSamplerAnisotropyGuard(all_deleted);
    REQUIRE(report.total_profiles == 0);
    REQUIRE(report.guarded_profiles == 0);
    REQUIRE(report.guard_pct == 100.0);
  }

  // Active incomplete profiles: empty anchor_id, empty id, or both empty.
  {
    const std::vector<prismd::ProfileRecord> all_incomplete = {
        MakeProfile("prof-no-anchor", "No Anchor", "", false),
        MakeProfile("", "No Id", "anchor-present", false),
        MakeProfile("", "Neither", "", false),
    };
    const auto report = prismd::BuildWebGpuSamplerAnisotropyGuard(all_incomplete);
    REQUIRE(report.total_profiles == 3);
    REQUIRE(report.guarded_profiles == 0);
    REQUIRE(report.guard_pct == 0.0);
    REQUIRE(report.ToJson().find(R"("total_profiles":3,"guarded_profiles":0,"guard_pct":0.00})") !=
            std::string::npos);
  }

  // Mixed active anchored, active unanchored, active missing-id, and deleted.
  {
    const std::vector<prismd::ProfileRecord> mixed = {
        MakeProfile("prof-a1", "Anchored 1", "anchor-1", false),
        MakeProfile("prof-a2", "Anchored 2", "anchor-2", false),
        MakeProfile("prof-u1", "Unanchored", "", false),
        MakeProfile("", "Missing ID", "anchor-3", false),
        MakeProfile("prof-del1", "Deleted Anchored", "anchor-4", true),
        MakeProfile("prof-del2", "Deleted Unanchored", "", true),
    };
    const auto report = prismd::BuildWebGpuSamplerAnisotropyGuard(mixed);
    REQUIRE(report.total_profiles == 4);
    REQUIRE(report.guarded_profiles == 2);
    REQUIRE(std::fabs(report.guard_pct - 50.0) < 1e-9);
    REQUIRE(report.ToJson().find(R"("total_profiles":4,"guarded_profiles":2,"guard_pct":50.00})") !=
            std::string::npos);
  }
}

void TestWebGpuSamplerGuardPercentageCalculations() {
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
      profiles.push_back(MakeProfile("g-" + std::to_string(i), "Guarded", "anchor-ok", false));
    }
    for (std::size_t i = 0; i < tc.unguarded; ++i) {
      profiles.push_back(MakeProfile("u-" + std::to_string(i), "Unguarded", "", false));
    }
    // Deleted profiles should never perturb the ratio.
    profiles.push_back(MakeProfile("del-g", "Del Guarded", "anchor-ok", true));
    profiles.push_back(MakeProfile("del-u", "Del Unguarded", "", true));

    const auto report = prismd::BuildWebGpuSamplerAnisotropyGuard(profiles);
    REQUIRE(report.total_profiles == tc.guarded + tc.unguarded);
    REQUIRE(report.guarded_profiles == tc.guarded);
    REQUIRE(std::fabs(report.guard_pct - tc.expected_pct) < 1e-9);

    const std::string json = report.ToJson();
    REQUIRE(json.find(std::string(R"("guard_pct":)") + tc.expected_json_pct + "}") !=
            std::string::npos);
  }
}

void TestWebGpuSamplerGuardBoundaryAndNonFiniteClamping() {
  // Clamp webgpu_max_anisotropy_cap to [kWebGpuMaxAnisotropyCapMin (1), kWebGpuMaxAnisotropyCapMax (4)].
  struct CapCase {
    std::uint32_t input;
    const char* expected_fragment;
  };
  const std::vector<CapCase> cap_cases = {
      {0U, R"("webgpu_max_anisotropy_cap":1,)"},
      {1U, R"("webgpu_max_anisotropy_cap":1,)"},
      {2U, R"("webgpu_max_anisotropy_cap":2,)"},
      {3U, R"("webgpu_max_anisotropy_cap":3,)"},
      {4U, R"("webgpu_max_anisotropy_cap":4,)"},
      {5U, R"("webgpu_max_anisotropy_cap":4,)"},
      {16U, R"("webgpu_max_anisotropy_cap":4,)"},
      {std::numeric_limits<std::uint32_t>::max(), R"("webgpu_max_anisotropy_cap":4,)"},
  };

  for (const CapCase& tc : cap_cases) {
    prismd::WebGpuSamplerAnisotropyGuardReport report{};
    report.webgpu_max_anisotropy_cap = tc.input;
    const std::string json = report.ToJson();
    REQUIRE(json == prismd::WebGpuSamplerAnisotropyGuardToJson(report));
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find(tc.expected_fragment) != std::string::npos);
  }

  // Clamp and sanitize guard_pct including NaN, +/-Inf, negative, -0.0, and >100.
  struct PctCase {
    double input;
    const char* expected_suffix;
  };
  const std::vector<PctCase> pct_cases = {
      {std::numeric_limits<double>::quiet_NaN(), "0.00}"},
      {std::numeric_limits<double>::signaling_NaN(), "0.00}"},
      {std::numeric_limits<double>::infinity(), "0.00}"},
      {-std::numeric_limits<double>::infinity(), "0.00}"},
      {-123.45, "0.00}"},
      {-0.01, "0.00}"},
      {-0.0, "0.00}"},
      {0.0, "0.00}"},
      {0.004, "0.00}"},
      {0.006, "0.01}"},
      {33.334, "33.33}"},
      {33.336, "33.34}"},
      {100.0, "100.00}"},
      {100.01, "100.00}"},
      {999.99, "100.00}"},
  };

  for (const PctCase& tc : pct_cases) {
    prismd::WebGpuSamplerAnisotropyGuardReport report{};
    report.guard_pct = tc.input;
    const std::string json = report.ToJson();
    REQUIRE(json == prismd::WebGpuSamplerAnisotropyGuardToJson(report));
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find("nan") == std::string::npos);
    REQUIRE(json.find("NaN") == std::string::npos);
    REQUIRE(json.find("inf") == std::string::npos);
    REQUIRE(json.find("Inf") == std::string::npos);
    REQUIRE(json.find("-0.00") == std::string::npos);
    REQUIRE(json.find(std::string(R"("guard_pct":)") + tc.expected_suffix) !=
            std::string::npos);
  }
}

void TestWebGpuSamplerGuardJsonStructureFlagsAndSpecialChars() {
  // Verify every boolean flag serializes both false and true cleanly in exact key order.
  {
    prismd::WebGpuSamplerAnisotropyGuardReport report{};
    report.webgpu_sampler_anisotropy_clamped = false;
    report.webgpu_max_anisotropy_cap = 2U;
    report.webgl2_shader_precision_normalized = false;
    report.canvas_text_rendering_anchored = false;
    report.bundled_font_optical_sizing_anchored = false;
    report.total_profiles = 12;
    report.guarded_profiles = 9;
    report.guard_pct = 75.0;

    const std::string json = report.ToJson();
    REQUIRE(json == prismd::WebGpuSamplerAnisotropyGuardToJson(report));
    REQUIRE(
        json ==
        R"({"webgpu_sampler_anisotropy_clamped":false,"webgpu_max_anisotropy_cap":2,"webgl2_shader_precision_normalized":false,"canvas_text_rendering_anchored":false,"bundled_font_optical_sizing_anchored":false,"total_profiles":12,"guarded_profiles":9,"guard_pct":75.00})");
  }

  // Profiles containing quotes, backslashes, and ASCII control characters in IDs, names, anchors.
  const std::string id_with_controls = std::string("id-\"quote\"\\slash\b\f\n\r\t\x01\x1f") +
                                       std::string(1, '\0') + "tail";
  const std::string name_with_controls = "Name \"Quoted\" \\Backslash\\ \n\r\t\x02\x7f";
  const std::string anchor_with_controls = "anchor-\"esc\"\\\x07\x1b";

  const std::vector<prismd::ProfileRecord> tricky_profiles = {
      MakeProfile(id_with_controls, name_with_controls, anchor_with_controls, false),
      MakeProfile("id-plain", "Plain \"Name\" \\", "", false),
  };

  const auto r1 = prismd::BuildWebGpuSamplerAnisotropyGuard(tricky_profiles);
  const auto r2 = prismd::BuildWebGpuSamplerAnisotropyGuard(tricky_profiles);
  const std::string j1 = r1.ToJson();
  const std::string j2 = r2.ToJson();

  REQUIRE(r1.total_profiles == 2);
  REQUIRE(r1.guarded_profiles == 1);
  REQUIRE(std::fabs(r1.guard_pct - 50.0) < 1e-9);
  REQUIRE(j1 == j2);
  REQUIRE(HasNoRawControlBytes(j1));
  REQUIRE(j1.front() == '{' && j1.back() == '}');
  REQUIRE(j1.find(R"("total_profiles":2,"guarded_profiles":1,"guard_pct":50.00})") !=
          std::string::npos);
}

void TestTlsKeyUpdateFpiAuditEmptyProfiles() {
  const std::vector<prismd::ProfileRecord> empty_profiles;
  const prismd::TlsKeyUpdateFpiAuditReport report =
      prismd::BuildTlsKeyUpdateFpiAudit(empty_profiles);

  REQUIRE(report.tls_key_update_cadence_clamped);
  REQUIRE(report.quic_spin_bit_zeroed);
  REQUIRE(report.fpi_service_worker_scoped);
  REQUIRE(report.fpi_indexeddb_bucket_padded);
  REQUIRE(report.total_profiles == 0);
  REQUIRE(report.audited_profiles == 0);
  REQUIRE(report.audit_pct == 100.0);

  const std::string json = report.ToJson();
  REQUIRE(json == prismd::TlsKeyUpdateFpiAuditToJson(report));
  REQUIRE(HasNoRawControlBytes(json));
  REQUIRE(
      json ==
      R"({"tls_key_update_cadence_clamped":true,"quic_spin_bit_zeroed":true,"fpi_service_worker_scoped":true,"fpi_indexeddb_bucket_padded":true,"total_profiles":0,"audited_profiles":0,"audit_pct":100.00})");
}

void TestTlsKeyUpdateFpiAuditAuditedUnauditedAndDeletedProfiles() {
  // All active audited profiles -> 100.00%
  {
    const std::vector<prismd::ProfileRecord> profiles = {
        MakeProfile("prof-1", "Alpha", "anchor-a", false, "chromium"),
        MakeProfile("prof-2", "Beta", "anchor-b", false, "gecko"),
    };
    const auto report = prismd::BuildTlsKeyUpdateFpiAudit(profiles);
    REQUIRE(report.total_profiles == 2);
    REQUIRE(report.audited_profiles == 2);
    REQUIRE(report.audit_pct == 100.0);
    REQUIRE(report.ToJson().find(R"("total_profiles":2,"audited_profiles":2,"audit_pct":100.00})") !=
            std::string::npos);
  }

  // All deleted profiles -> excluded completely, empty active set yields 100.00%
  {
    const std::vector<prismd::ProfileRecord> all_deleted = {
        MakeProfile("prof-d1", "Del Audited", "anchor-a", true),
        MakeProfile("prof-d2", "Del Unaudited", "", true),
        MakeProfile("", "Del Missing ID", "anchor-b", true),
    };
    const auto report = prismd::BuildTlsKeyUpdateFpiAudit(all_deleted);
    REQUIRE(report.total_profiles == 0);
    REQUIRE(report.audited_profiles == 0);
    REQUIRE(report.audit_pct == 100.0);
  }

  // All active unaudited profiles (missing anchor_id, missing id, or both) -> 0.00%
  {
    const std::vector<prismd::ProfileRecord> unaudited = {
        MakeProfile("prof-u1", "No Anchor", "", false),
        MakeProfile("", "No Id", "anchor-x", false),
        MakeProfile("", "Both Empty", "", false),
    };
    const auto report = prismd::BuildTlsKeyUpdateFpiAudit(unaudited);
    REQUIRE(report.total_profiles == 3);
    REQUIRE(report.audited_profiles == 0);
    REQUIRE(report.audit_pct == 0.0);
    REQUIRE(report.ToJson().find(R"("total_profiles":3,"audited_profiles":0,"audit_pct":0.00})") !=
            std::string::npos);
  }

  // Mixed audited, unaudited, and deleted profiles -> deleted excluded
  {
    const std::vector<prismd::ProfileRecord> mixed = {
        MakeProfile("prof-1", "Audited 1", "anchor-1", false),
        MakeProfile("prof-2", "Audited 2", "anchor-2", false),
        MakeProfile("prof-3", "Unaudited No Anchor", "", false),
        MakeProfile("prof-d1", "Deleted Audited", "anchor-del", true),
        MakeProfile("prof-d2", "Deleted Unaudited", "", true),
    };
    const auto report = prismd::BuildTlsKeyUpdateFpiAudit(mixed);
    REQUIRE(report.total_profiles == 3);
    REQUIRE(report.audited_profiles == 2);
    REQUIRE(std::fabs(report.audit_pct - 66.67) < 1e-9);
    REQUIRE(report.ToJson().find(R"("total_profiles":3,"audited_profiles":2,"audit_pct":66.67})") !=
            std::string::npos);
  }
}

void TestTlsKeyUpdateFpiAuditPercentageAndNonFiniteClamping() {
  // Ratio verification across representative fractions.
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
      profiles.push_back(MakeProfile("a-" + std::to_string(i), "Audited", "anchor-ok", false));
    }
    for (std::size_t i = 0; i < tc.unaudited; ++i) {
      profiles.push_back(MakeProfile("u-" + std::to_string(i), "Unaudited", "", false));
    }
    profiles.push_back(MakeProfile("d-1", "Deleted", "anchor-ok", true));

    const auto report = prismd::BuildTlsKeyUpdateFpiAudit(profiles);
    REQUIRE(report.total_profiles == tc.audited + tc.unaudited);
    REQUIRE(report.audited_profiles == tc.audited);
    REQUIRE(std::fabs(report.audit_pct - tc.expected_pct) < 1e-9);
    REQUIRE(report.ToJson().find(std::string(R"("audit_pct":)") + tc.expected_json_pct + "}") !=
            std::string::npos);
  }

  // Adversarial audit_pct values in ToJson().
  struct PctCase {
    double input;
    const char* expected_suffix;
  };
  const std::vector<PctCase> pct_cases = {
      {std::numeric_limits<double>::quiet_NaN(), "0.00}"},
      {std::numeric_limits<double>::signaling_NaN(), "0.00}"},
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

  for (const PctCase& tc : pct_cases) {
    prismd::TlsKeyUpdateFpiAuditReport report{};
    report.audit_pct = tc.input;
    const std::string json = report.ToJson();
    REQUIRE(json == prismd::TlsKeyUpdateFpiAuditToJson(report));
    REQUIRE(HasNoRawControlBytes(json));
    REQUIRE(json.find("nan") == std::string::npos);
    REQUIRE(json.find("NaN") == std::string::npos);
    REQUIRE(json.find("inf") == std::string::npos);
    REQUIRE(json.find("Inf") == std::string::npos);
    REQUIRE(json.find(std::string(R"("audit_pct":)") + tc.expected_suffix) !=
            std::string::npos);
  }
}

void TestTlsKeyUpdateFpiAuditJsonStructureFlagsAndSpecialChars() {
  // Verify exact key order and false/true serialization for all four flags.
  {
    prismd::TlsKeyUpdateFpiAuditReport report{};
    report.tls_key_update_cadence_clamped = false;
    report.quic_spin_bit_zeroed = true;
    report.fpi_service_worker_scoped = false;
    report.fpi_indexeddb_bucket_padded = true;
    report.total_profiles = 8;
    report.audited_profiles = 6;
    report.audit_pct = 75.0;

    const std::string json = report.ToJson();
    REQUIRE(json == prismd::TlsKeyUpdateFpiAuditToJson(report));
    REQUIRE(
        json ==
        R"({"tls_key_update_cadence_clamped":false,"quic_spin_bit_zeroed":true,"fpi_service_worker_scoped":false,"fpi_indexeddb_bucket_padded":true,"total_profiles":8,"audited_profiles":6,"audit_pct":75.00})");
  }

  // Verify special characters (quotes, backslashes, control chars) in profile fields
  // produce clean, deterministic JSON output without raw control bytes.
  const std::string id_special = std::string("tls-\"q\"\\b\b\f\n\r\t\x01\x1f") +
                                 std::string(1, '\0') + "end";
  const std::string name_special = "TLS \"Audit\" \\Profile\\ \n\t\x03\x7f";
  const std::string anchor_special = "fpi-\"anchor\"\\\x04\x1e";

  const std::vector<prismd::ProfileRecord> profiles = {
      MakeProfile(id_special, name_special, anchor_special, false, "chromium"),
      MakeProfile("tls-unanchored", "Quotes \"Here\" \\", "", false, "gecko"),
      MakeProfile("tls-deleted", "Deleted \"Ctrl\"\x01", "anchor-del", true, "chromium"),
  };

  const auto r1 = prismd::BuildTlsKeyUpdateFpiAudit(profiles);
  const auto r2 = prismd::BuildTlsKeyUpdateFpiAudit(profiles);
  const std::string j1 = r1.ToJson();
  const std::string j2 = r2.ToJson();

  REQUIRE(r1.total_profiles == 2);
  REQUIRE(r1.audited_profiles == 1);
  REQUIRE(std::fabs(r1.audit_pct - 50.0) < 1e-9);
  REQUIRE(j1 == j2);
  REQUIRE(HasNoRawControlBytes(j1));
  REQUIRE(j1.front() == '{' && j1.back() == '}');
  REQUIRE(j1.find(R"("total_profiles":2,"audited_profiles":1,"audit_pct":50.00})") !=
          std::string::npos);
}

}  // namespace

int main() {
  constexpr int kTotalTestCases = 10;
  TestWebGpuSamplerGuardEmptyProfiles();
  TestWebGpuSamplerGuardFullyAnchoredProfiles();
  TestWebGpuSamplerGuardDeletedUnanchoredAndIncompleteProfiles();
  TestWebGpuSamplerGuardPercentageCalculations();
  TestWebGpuSamplerGuardBoundaryAndNonFiniteClamping();
  TestWebGpuSamplerGuardJsonStructureFlagsAndSpecialChars();
  TestTlsKeyUpdateFpiAuditEmptyProfiles();
  TestTlsKeyUpdateFpiAuditAuditedUnauditedAndDeletedProfiles();
  TestTlsKeyUpdateFpiAuditPercentageAndNonFiniteClamping();
  TestTlsKeyUpdateFpiAuditJsonStructureFlagsAndSpecialChars();

  std::cout
      << R"({"suite":"prismd_webgpu_sampler_and_tls_key_update_guards","test_cases":)"
      << kTotalTestCases << R"(,"status":"PASS"})"
      << "\n";
  return 0;
}
