// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Per-Profile Canvas/WebGPU Coherence Inspector
// and Zero-Knowledge Vault Compliance Auditor

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "canvas_webgpu_coherence.h"
#include "profile_snapshot.h"
#include "profile_store.h"
#include "vault_zero_knowledge_audit.h"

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
           ("prismd_canvas_zk_test_" + suffix + "_" + std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestCanvasWebGpuCoherenceEmptyStore() {
  ScopedTempDir temp_dir("canvas_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::CanvasWebGpuCoherence report =
      prismd::BuildCanvasWebGpuCoherence(store);

  Require(report.color_space_anchored,
          "empty store color_space_anchored should be true");
  Require(report.png_filter_deterministic,
          "empty store png_filter_deterministic should be true");
  Require(report.webgpu_timestamp_coarsened,
          "empty store webgpu_timestamp_coarsened should be true");
  Require(report.webgpu_timestamp_bucket_us == 100,
          "empty store webgpu_timestamp_bucket_us should be 100");
  Require(report.preferred_canvas_format_anchored,
          "empty store preferred_canvas_format_anchored should be true");
  Require(report.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(report.coherent_profiles == 0,
          "empty store coherent_profiles should be 0");
  Require(std::fabs(report.coherence_coverage_pct - 100.0) < 1e-9,
          "empty store coherence_coverage_pct should be 100.0");

  const std::string expected_json =
      R"({"color_space_anchored":true,"png_filter_deterministic":true,"webgpu_timestamp_coarsened":true,"webgpu_timestamp_bucket_us":100,"preferred_canvas_format_anchored":true,"total_profiles":0,"coherent_profiles":0,"coherence_coverage_pct":100.00})";
  Require(prismd::CanvasWebGpuCoherenceToJson(report) == expected_json,
          "empty CanvasWebGpuCoherenceToJson should match canonical JSON");
}

void TestCanvasWebGpuCoherencePopulatedAndDeletion() {
  ScopedTempDir temp_dir("canvas_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "CanvasAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "CanvasBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "CanvasGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const prismd::CanvasWebGpuCoherence populated =
      prismd::BuildCanvasWebGpuCoherence(store);
  Require(populated.color_space_anchored,
          "populated store color_space_anchored should be true");
  Require(populated.png_filter_deterministic,
          "populated store png_filter_deterministic should be true");
  Require(populated.webgpu_timestamp_coarsened,
          "populated store webgpu_timestamp_coarsened should be true");
  Require(populated.webgpu_timestamp_bucket_us == 100,
          "populated store webgpu_timestamp_bucket_us should be 100");
  Require(populated.preferred_canvas_format_anchored,
          "populated store preferred_canvas_format_anchored should be true");
  Require(populated.total_profiles == 3,
          "populated store total_profiles should be 3");
  Require(populated.coherent_profiles == 3,
          "populated store coherent_profiles should be 3");
  Require(std::fabs(populated.coherence_coverage_pct - 100.0) < 1e-9,
          "populated store coherence_coverage_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"color_space_anchored":true,"png_filter_deterministic":true,"webgpu_timestamp_coarsened":true,"webgpu_timestamp_bucket_us":100,"preferred_canvas_format_anchored":true,"total_profiles":3,"coherent_profiles":3,"coherence_coverage_pct":100.00})";
  Require(prismd::CanvasWebGpuCoherenceToJson(populated) ==
              expected_populated_json,
          "populated CanvasWebGpuCoherenceToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::CanvasWebGpuCoherence after_delete =
      prismd::BuildCanvasWebGpuCoherence(store);
  Require(after_delete.total_profiles == 2,
          "after delete total_profiles should be 2");
  Require(after_delete.coherent_profiles == 2,
          "after delete coherent_profiles should be 2");
  Require(after_delete.webgpu_timestamp_bucket_us == 100,
          "after delete webgpu_timestamp_bucket_us should remain 100");
  Require(std::fabs(after_delete.coherence_coverage_pct - 100.0) < 1e-9,
          "after delete coherence_coverage_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"color_space_anchored":true,"png_filter_deterministic":true,"webgpu_timestamp_coarsened":true,"webgpu_timestamp_bucket_us":100,"preferred_canvas_format_anchored":true,"total_profiles":2,"coherent_profiles":2,"coherence_coverage_pct":100.00})";
  Require(prismd::CanvasWebGpuCoherenceToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete CanvasWebGpuCoherenceToJson should match canonical JSON");
}

void TestCanvasWebGpuCoherenceToJsonCustomAndNonFinite() {
  prismd::CanvasWebGpuCoherence mixed{};
  mixed.color_space_anchored = false;
  mixed.png_filter_deterministic = true;
  mixed.webgpu_timestamp_coarsened = false;
  mixed.webgpu_timestamp_bucket_us = 250;
  mixed.preferred_canvas_format_anchored = false;
  mixed.total_profiles = 8;
  mixed.coherent_profiles = 6;
  mixed.coherence_coverage_pct = 75.0;

  const std::string expected_mixed =
      R"({"color_space_anchored":false,"png_filter_deterministic":true,"webgpu_timestamp_coarsened":false,"webgpu_timestamp_bucket_us":250,"preferred_canvas_format_anchored":false,"total_profiles":8,"coherent_profiles":6,"coherence_coverage_pct":75.00})";
  Require(prismd::CanvasWebGpuCoherenceToJson(mixed) == expected_mixed,
          "mixed CanvasWebGpuCoherenceToJson should serialize all keys accurately");

  prismd::CanvasWebGpuCoherence all_false{};
  all_false.color_space_anchored = false;
  all_false.png_filter_deterministic = false;
  all_false.webgpu_timestamp_coarsened = false;
  all_false.webgpu_timestamp_bucket_us = 0;
  all_false.preferred_canvas_format_anchored = false;
  all_false.total_profiles = 4;
  all_false.coherent_profiles = 1;
  all_false.coherence_coverage_pct = 25.5;

  const std::string expected_all_false =
      R"({"color_space_anchored":false,"png_filter_deterministic":false,"webgpu_timestamp_coarsened":false,"webgpu_timestamp_bucket_us":0,"preferred_canvas_format_anchored":false,"total_profiles":4,"coherent_profiles":1,"coherence_coverage_pct":25.50})";
  Require(prismd::CanvasWebGpuCoherenceToJson(all_false) == expected_all_false,
          "all-false CanvasWebGpuCoherenceToJson should serialize false flags");

  const std::string expected_clamped =
      R"({"color_space_anchored":false,"png_filter_deterministic":false,"webgpu_timestamp_coarsened":false,"webgpu_timestamp_bucket_us":0,"preferred_canvas_format_anchored":false,"total_profiles":4,"coherent_profiles":1,"coherence_coverage_pct":0.00})";

  all_false.coherence_coverage_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::CanvasWebGpuCoherenceToJson(all_false) == expected_clamped,
          "CanvasWebGpuCoherenceToJson must clamp NaN coverage_pct to 0.00");

  all_false.coherence_coverage_pct = std::numeric_limits<double>::infinity();
  Require(prismd::CanvasWebGpuCoherenceToJson(all_false) == expected_clamped,
          "CanvasWebGpuCoherenceToJson must clamp +inf coverage_pct to 0.00");

  all_false.coherence_coverage_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::CanvasWebGpuCoherenceToJson(all_false) == expected_clamped,
          "CanvasWebGpuCoherenceToJson must clamp -inf coverage_pct to 0.00");
}

void TestVaultZeroKnowledgeAuditEmptyStore() {
  ScopedTempDir temp_dir("zk_vault_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::VaultZeroKnowledgeAudit audit =
      prismd::BuildVaultZeroKnowledgeAudit(store, snapshots);

  Require(audit.cipher == "AES-256-GCM",
          "empty audit cipher should be AES-256-GCM");
  Require(audit.kdf == "HKDF-SHA256+PBKDF2",
          "empty audit kdf should be HKDF-SHA256+PBKDF2");
  Require(audit.zero_plaintext_at_rest,
          "empty audit zero_plaintext_at_rest should be true");
  Require(audit.local_key_custody_only,
          "empty audit local_key_custody_only should be true");
  Require(audit.aead_tag_verified,
          "empty audit aead_tag_verified should be true");
  Require(audit.audited_profiles == 0,
          "empty audit audited_profiles should be 0");
  Require(audit.audited_snapshots == 0,
          "empty audit audited_snapshots should be 0");
  Require(std::fabs(audit.compliance_score_pct - 100.0) < 1e-9,
          "empty audit compliance_score_pct should be 100.0");

  const std::string expected_json =
      R"({"cipher":"AES-256-GCM","kdf":"HKDF-SHA256+PBKDF2","zero_plaintext_at_rest":true,"local_key_custody_only":true,"aead_tag_verified":true,"audited_profiles":0,"audited_snapshots":0,"compliance_score_pct":100.00})";
  Require(prismd::VaultZeroKnowledgeAuditToJson(audit) == expected_json,
          "empty VaultZeroKnowledgeAuditToJson should match canonical JSON");
}

void TestVaultZeroKnowledgeAuditPopulatedAndDeletion() {
  ScopedTempDir temp_dir("zk_vault_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "VaultAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "VaultBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "VaultGamma", "real-ubuntu24-rtx4060-de", "gecko");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "created profile ids should be non-empty");

  const std::optional<prismd::SnapshotRecord> s1a =
      snapshots.CreateSnapshot(p1, "baseline");
  const std::optional<prismd::SnapshotRecord> s1b =
      snapshots.CreateSnapshot(p1, "post-login");
  const std::optional<prismd::SnapshotRecord> s2a =
      snapshots.CreateSnapshot(p2, "checkpoint");
  Require(s1a.has_value() && s1b.has_value() && s2a.has_value(),
          "CreateSnapshot should succeed for populated vault profiles");

  const prismd::VaultZeroKnowledgeAudit populated =
      prismd::BuildVaultZeroKnowledgeAudit(store, snapshots);
  Require(populated.cipher == "AES-256-GCM",
          "populated audit cipher should be AES-256-GCM");
  Require(populated.kdf == "HKDF-SHA256+PBKDF2",
          "populated audit kdf should be HKDF-SHA256+PBKDF2");
  Require(populated.zero_plaintext_at_rest,
          "populated audit zero_plaintext_at_rest should be true");
  Require(populated.local_key_custody_only,
          "populated audit local_key_custody_only should be true");
  Require(populated.aead_tag_verified,
          "populated audit aead_tag_verified should be true");
  Require(populated.audited_profiles == 3,
          "populated audit audited_profiles should be 3");
  Require(populated.audited_snapshots == 3,
          "populated audit audited_snapshots should be 3");
  Require(std::fabs(populated.compliance_score_pct - 100.0) < 1e-9,
          "populated audit compliance_score_pct should be 100.0");

  const std::string expected_populated_json =
      R"({"cipher":"AES-256-GCM","kdf":"HKDF-SHA256+PBKDF2","zero_plaintext_at_rest":true,"local_key_custody_only":true,"aead_tag_verified":true,"audited_profiles":3,"audited_snapshots":3,"compliance_score_pct":100.00})";
  Require(prismd::VaultZeroKnowledgeAuditToJson(populated) ==
              expected_populated_json,
          "populated VaultZeroKnowledgeAuditToJson should match canonical JSON");

  Require(store.DeleteProfile(p2.id), "DeleteProfile should succeed for p2");
  const prismd::VaultZeroKnowledgeAudit after_delete =
      prismd::BuildVaultZeroKnowledgeAudit(store, snapshots);
  Require(after_delete.audited_profiles == 2,
          "after delete audited_profiles should be 2");
  Require(after_delete.audited_snapshots == 2,
          "after delete audited_snapshots should be 2");
  Require(std::fabs(after_delete.compliance_score_pct - 100.0) < 1e-9,
          "after delete compliance_score_pct should remain 100.0");

  const std::string expected_after_delete_json =
      R"({"cipher":"AES-256-GCM","kdf":"HKDF-SHA256+PBKDF2","zero_plaintext_at_rest":true,"local_key_custody_only":true,"aead_tag_verified":true,"audited_profiles":2,"audited_snapshots":2,"compliance_score_pct":100.00})";
  Require(prismd::VaultZeroKnowledgeAuditToJson(after_delete) ==
              expected_after_delete_json,
          "after-delete VaultZeroKnowledgeAuditToJson should match canonical JSON");
}

void TestVaultZeroKnowledgeAuditToJsonCustomEscapingAndNonFinite() {
  prismd::VaultZeroKnowledgeAudit custom{};
  custom.cipher = "AES-\"256\"\\GCM";
  custom.kdf = "HKDF\tSHA256\nPBKDF2\x01";
  custom.zero_plaintext_at_rest = false;
  custom.local_key_custody_only = true;
  custom.aead_tag_verified = false;
  custom.audited_profiles = 7;
  custom.audited_snapshots = 19;
  custom.compliance_score_pct = 33.33;

  const std::string expected_custom =
      R"({"cipher":"AES-\"256\"\\GCM","kdf":"HKDF\tSHA256\nPBKDF2\u0001","zero_plaintext_at_rest":false,"local_key_custody_only":true,"aead_tag_verified":false,"audited_profiles":7,"audited_snapshots":19,"compliance_score_pct":33.33})";
  Require(prismd::VaultZeroKnowledgeAuditToJson(custom) == expected_custom,
          "custom VaultZeroKnowledgeAuditToJson should escape strings and serialize flags");

  prismd::VaultZeroKnowledgeAudit clamped{};
  clamped.cipher = "AES-256-GCM";
  clamped.kdf = "HKDF-SHA256+PBKDF2";
  clamped.zero_plaintext_at_rest = false;
  clamped.local_key_custody_only = false;
  clamped.aead_tag_verified = false;
  clamped.audited_profiles = 2;
  clamped.audited_snapshots = 4;

  const std::string expected_clamped =
      R"({"cipher":"AES-256-GCM","kdf":"HKDF-SHA256+PBKDF2","zero_plaintext_at_rest":false,"local_key_custody_only":false,"aead_tag_verified":false,"audited_profiles":2,"audited_snapshots":4,"compliance_score_pct":0.00})";

  clamped.compliance_score_pct = std::numeric_limits<double>::quiet_NaN();
  Require(prismd::VaultZeroKnowledgeAuditToJson(clamped) == expected_clamped,
          "VaultZeroKnowledgeAuditToJson must clamp NaN compliance_score_pct to 0.00");

  clamped.compliance_score_pct = std::numeric_limits<double>::infinity();
  Require(prismd::VaultZeroKnowledgeAuditToJson(clamped) == expected_clamped,
          "VaultZeroKnowledgeAuditToJson must clamp +inf compliance_score_pct to 0.00");

  clamped.compliance_score_pct = -std::numeric_limits<double>::infinity();
  Require(prismd::VaultZeroKnowledgeAuditToJson(clamped) == expected_clamped,
          "VaultZeroKnowledgeAuditToJson must clamp -inf compliance_score_pct to 0.00");
}

}  // namespace

int main() {
  TestCanvasWebGpuCoherenceEmptyStore();
  TestCanvasWebGpuCoherencePopulatedAndDeletion();
  TestCanvasWebGpuCoherenceToJsonCustomAndNonFinite();

  TestVaultZeroKnowledgeAuditEmptyStore();
  TestVaultZeroKnowledgeAuditPopulatedAndDeletion();
  TestVaultZeroKnowledgeAuditToJsonCustomEscapingAndNonFinite();

  std::cout
      << R"({"suite":"prismd_canvas_webgpu_and_zk_vault","status":"PASS"})"
      << "\n";
  return 0;
}
