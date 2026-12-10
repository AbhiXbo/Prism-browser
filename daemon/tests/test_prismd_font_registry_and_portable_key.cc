// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Unit Tests for Native C++20 Bundled Cross-OS Font Registry and
// Portable Key Readiness & Cross-Device Sync Status Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>

#include "bundled_font_registry.h"
#include "portable_key_status.h"
#include "profile_snapshot.h"
#include "profile_store.h"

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
           ("prismd_font_registry_portable_key_test_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestBundledFontRegistryMissingAndEmptyRoot() {
  ScopedTempDir temp_dir("fonts_missing");

  const prismd::BundledFontRegistryStatus empty_root_status =
      prismd::BuildBundledFontRegistryStatus("");
  const prismd::BundledFontRegistryStatus missing_root_status =
      prismd::BuildBundledFontRegistryStatus(
          (temp_dir.path / "nonexistent_fonts_root").string());

  const std::string expected_json =
      R"({"font_root_present":false,"os_families_supported":4,"packs_present_on_disk":0,"total_expected_fonts":296,"cross_os_isolation_enforced":true,"registered_packs":[)"
      R"({"os_family":"windows","pack_name":"windows11-core-fonts","expected_core_fonts":81,"present_on_disk":false,"status":"fallback_host_filtered"},)"
      R"({"os_family":"macos","pack_name":"macos15-sequoia-core-fonts","expected_core_fonts":114,"present_on_disk":false,"status":"fallback_host_filtered"},)"
      R"({"os_family":"linux","pack_name":"ubuntu-linux-core-fonts","expected_core_fonts":54,"present_on_disk":false,"status":"fallback_host_filtered"},)"
      R"({"os_family":"android","pack_name":"android15-core-fonts","expected_core_fonts":47,"present_on_disk":false,"status":"fallback_host_filtered"}]})";

  for (const prismd::BundledFontRegistryStatus* st :
       {&empty_root_status, &missing_root_status}) {
    Require(!st->font_root_present,
            "missing/empty font root should have font_root_present == false");
    Require(st->os_families_supported == 4,
            "os_families_supported should be 4");
    Require(st->packs_present_on_disk == 0,
            "packs_present_on_disk should be 0 when font root is absent");
    Require(st->total_expected_fonts > 0,
            "total_expected_fonts should be > 0");
    Require(st->total_expected_fonts == 296,
            "total_expected_fonts should sum canonical core font counts (296)");
    Require(st->cross_os_isolation_enforced,
            "cross_os_isolation_enforced should be true");
    Require(st->registered_packs.size() == 4,
            "registered_packs should contain 4 OS packs");

    for (const auto& pack : st->registered_packs) {
      Require(!pack.os_family.empty(), "pack os_family should be non-empty");
      Require(!pack.pack_name.empty(), "pack pack_name should be non-empty");
      Require(pack.expected_core_fonts > 0,
              "pack expected_core_fonts should be > 0");
      Require(!pack.present_on_disk,
              "pack present_on_disk should be false when root is absent");
      Require(pack.status == "fallback_host_filtered",
              "absent pack status should be fallback_host_filtered");
    }

    const std::string json = prismd::BundledFontRegistryStatusToJson(*st);
    Require(json == expected_json,
            "missing/empty BundledFontRegistryStatusToJson should match canonical JSON");
  }
}

void TestBundledFontRegistryPopulatedRoot() {
  ScopedTempDir temp_dir("fonts_populated");
  const std::filesystem::path font_root = temp_dir.path / "fonts";
  std::filesystem::create_directories(font_root / "windows");
  std::filesystem::create_directories(font_root / "macos");

  // Create a regular file named "linux" to ensure only directories count.
  {
    std::ofstream linux_file(font_root / "linux");
    linux_file << "not a directory";
  }

  const prismd::BundledFontRegistryStatus status =
      prismd::BuildBundledFontRegistryStatus(font_root.string());

  Require(status.font_root_present,
          "existing font root should have font_root_present == true");
  Require(status.os_families_supported == 4,
          "os_families_supported should be 4");
  Require(status.packs_present_on_disk == 2,
          "packs_present_on_disk should count only present pack directories (2)");
  Require(status.total_expected_fonts > 0 &&
              status.total_expected_fonts == 296,
          "total_expected_fonts should be 296");
  Require(status.cross_os_isolation_enforced,
          "cross_os_isolation_enforced should be true");
  Require(status.registered_packs.size() == 4,
          "registered_packs should have 4 entries");

  Require(status.registered_packs[0].os_family == "windows" &&
              status.registered_packs[0].present_on_disk &&
              status.registered_packs[0].status == "ready",
          "windows pack directory should be marked ready");
  Require(status.registered_packs[1].os_family == "macos" &&
              status.registered_packs[1].present_on_disk &&
              status.registered_packs[1].status == "ready",
          "macos pack directory should be marked ready");
  Require(status.registered_packs[2].os_family == "linux" &&
              !status.registered_packs[2].present_on_disk &&
              status.registered_packs[2].status == "fallback_host_filtered",
          "linux non-directory entry should remain fallback_host_filtered");
  Require(status.registered_packs[3].os_family == "android" &&
              !status.registered_packs[3].present_on_disk &&
              status.registered_packs[3].status == "fallback_host_filtered",
          "missing android pack should remain fallback_host_filtered");

  const std::string expected_json =
      R"({"font_root_present":true,"os_families_supported":4,"packs_present_on_disk":2,"total_expected_fonts":296,"cross_os_isolation_enforced":true,"registered_packs":[)"
      R"({"os_family":"windows","pack_name":"windows11-core-fonts","expected_core_fonts":81,"present_on_disk":true,"status":"ready"},)"
      R"({"os_family":"macos","pack_name":"macos15-sequoia-core-fonts","expected_core_fonts":114,"present_on_disk":true,"status":"ready"},)"
      R"({"os_family":"linux","pack_name":"ubuntu-linux-core-fonts","expected_core_fonts":54,"present_on_disk":false,"status":"fallback_host_filtered"},)"
      R"({"os_family":"android","pack_name":"android15-core-fonts","expected_core_fonts":47,"present_on_disk":false,"status":"fallback_host_filtered"}]})";
  Require(prismd::BundledFontRegistryStatusToJson(status) == expected_json,
          "populated BundledFontRegistryStatusToJson should match canonical JSON");
}

void TestBundledFontRegistryToJsonEscaping() {
  prismd::BundledFontRegistryStatus custom{};
  custom.font_root_present = true;
  custom.os_families_supported = 1;
  custom.packs_present_on_disk = 1;
  custom.total_expected_fonts = 12;
  custom.cross_os_isolation_enforced = true;

  prismd::OsFontPackEntry entry{};
  entry.os_family = "os\"\\\b\f\n\r\t";
  entry.os_family.push_back('\x07');
  entry.pack_name = "pack\"name";
  entry.expected_core_fonts = 12;
  entry.present_on_disk = true;
  entry.status = "ready\nstrict";
  custom.registered_packs.push_back(entry);

  const std::string expected_json =
      R"({"font_root_present":true,"os_families_supported":1,"packs_present_on_disk":1,"total_expected_fonts":12,"cross_os_isolation_enforced":true,"registered_packs":[{"os_family":"os\"\\\b\f\n\r\t\u0007","pack_name":"pack\"name","expected_core_fonts":12,"present_on_disk":true,"status":"ready\nstrict"}]})";
  Require(prismd::BundledFontRegistryStatusToJson(custom) == expected_json,
          "BundledFontRegistryStatusToJson must escape quotes and control chars");
}

void TestPortableKeyStatusEmptyStore() {
  ScopedTempDir temp_dir("portable_key_empty");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::PortableKeyStatus status =
      prismd::BuildPortableKeyStatus(store, snapshots);

  Require(status.portable_key_version == "prism-pk-v1",
          "empty store portable_key_version should be prism-pk-v1");
  Require(status.key_derivation == "HKDF-SHA256+PBKDF2",
          "empty store key_derivation should be HKDF-SHA256+PBKDF2");
  Require(status.cipher == "AES-256-GCM",
          "empty store cipher should be AES-256-GCM");
  Require(status.machine_binding_disabled,
          "empty store machine_binding_disabled should be true");
  Require(status.cross_device_sync_compatible,
          "empty store cross_device_sync_compatible should be true");
  Require(status.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(status.portable_ready_profiles == 0,
          "empty store portable_ready_profiles should be 0");
  Require(std::fabs(status.portable_readiness_pct - 100.0) < 1e-9,
          "empty store portable_readiness_pct should be 100.0");

  const std::string expected_json =
      R"({"portable_key_version":"prism-pk-v1","key_derivation":"HKDF-SHA256+PBKDF2","cipher":"AES-256-GCM","machine_binding_disabled":true,"cross_device_sync_compatible":true,"total_profiles":0,"portable_ready_profiles":0,"portable_readiness_pct":100.00})";
  Require(prismd::PortableKeyStatusToJson(status) == expected_json,
          "empty PortableKeyStatusToJson should match canonical JSON");
}

void TestPortableKeyStatusPopulatedStore() {
  ScopedTempDir temp_dir("portable_key_populated");
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  const prismd::ProfileRecord p1 = store.CreateProfile(
      "PortableAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "PortableBeta", "real-macos15-m3pro-us", "chromium");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "PortableGamma", "real-ubuntu24-rtx4060-de", "gecko");
  const prismd::ProfileRecord p4 = store.CreateProfile(
      "PortableDelta", "real-android15-pixel9-us", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty() && !p4.id.empty(),
          "created profile ids should be non-empty");

  // 0/4 profiles have snapshots -> 0.00% readiness.
  const prismd::PortableKeyStatus none_ready =
      prismd::BuildPortableKeyStatus(store, snapshots);
  Require(none_ready.portable_key_version == "prism-pk-v1",
          "populated store portable_key_version should be prism-pk-v1");
  Require(none_ready.cipher == "AES-256-GCM",
          "populated store cipher should be AES-256-GCM");
  Require(none_ready.machine_binding_disabled,
          "populated store machine_binding_disabled should be true");
  Require(none_ready.cross_device_sync_compatible,
          "populated store cross_device_sync_compatible should be true");
  Require(none_ready.total_profiles == 4,
          "populated store total_profiles should be 4");
  Require(none_ready.portable_ready_profiles == 0,
          "populated store portable_ready_profiles should be 0 before snapshots");
  Require(std::fabs(none_ready.portable_readiness_pct - 0.0) < 1e-9,
          "populated store portable_readiness_pct should be 0.0 before snapshots");

  const std::string expected_zero_json =
      R"({"portable_key_version":"prism-pk-v1","key_derivation":"HKDF-SHA256+PBKDF2","cipher":"AES-256-GCM","machine_binding_disabled":true,"cross_device_sync_compatible":true,"total_profiles":4,"portable_ready_profiles":0,"portable_readiness_pct":0.00})";
  Require(prismd::PortableKeyStatusToJson(none_ready) == expected_zero_json,
          "zero-ready PortableKeyStatusToJson should match canonical JSON");

  // Create two snapshots for p1 (still counts as 1 ready profile) and one for p2 -> 2/4 = 50.00%.
  const std::optional<prismd::SnapshotRecord> s1a =
      snapshots.CreateSnapshot(p1, "initial");
  const std::optional<prismd::SnapshotRecord> s1b =
      snapshots.CreateSnapshot(p1, "post-login");
  const std::optional<prismd::SnapshotRecord> s2 =
      snapshots.CreateSnapshot(p2, "baseline");
  Require(s1a.has_value() && s1b.has_value() && s2.has_value(),
          "CreateSnapshot should succeed for populated profiles");

  const prismd::PortableKeyStatus half_ready =
      prismd::BuildPortableKeyStatus(store, snapshots);
  Require(half_ready.portable_key_version == "prism-pk-v1",
          "half-ready portable_key_version should be prism-pk-v1");
  Require(half_ready.cipher == "AES-256-GCM",
          "half-ready cipher should be AES-256-GCM");
  Require(half_ready.machine_binding_disabled,
          "half-ready machine_binding_disabled should be true");
  Require(half_ready.cross_device_sync_compatible,
          "half-ready cross_device_sync_compatible should be true");
  Require(half_ready.total_profiles == 4,
          "half-ready total_profiles should be 4");
  Require(half_ready.portable_ready_profiles == 2,
          "half-ready portable_ready_profiles should be 2");
  Require(std::fabs(half_ready.portable_readiness_pct - 50.0) < 1e-9,
          "half-ready portable_readiness_pct should be 50.0");

  const std::string expected_half_json =
      R"({"portable_key_version":"prism-pk-v1","key_derivation":"HKDF-SHA256+PBKDF2","cipher":"AES-256-GCM","machine_binding_disabled":true,"cross_device_sync_compatible":true,"total_profiles":4,"portable_ready_profiles":2,"portable_readiness_pct":50.00})";
  Require(prismd::PortableKeyStatusToJson(half_ready) == expected_half_json,
          "half-ready PortableKeyStatusToJson should match canonical JSON");

  // Snapshot remaining profiles p3 and p4 -> 4/4 = 100.00%.
  Require(snapshots.CreateSnapshot(p3, "sync").has_value(),
          "CreateSnapshot should succeed for p3");
  Require(snapshots.CreateSnapshot(p4, "sync").has_value(),
          "CreateSnapshot should succeed for p4");

  const prismd::PortableKeyStatus full_ready =
      prismd::BuildPortableKeyStatus(store, snapshots);
  Require(full_ready.total_profiles == 4,
          "full-ready total_profiles should be 4");
  Require(full_ready.portable_ready_profiles == 4,
          "full-ready portable_ready_profiles should be 4");
  Require(std::fabs(full_ready.portable_readiness_pct - 100.0) < 1e-9,
          "full-ready portable_readiness_pct should be 100.0");

  const std::string expected_full_json =
      R"({"portable_key_version":"prism-pk-v1","key_derivation":"HKDF-SHA256+PBKDF2","cipher":"AES-256-GCM","machine_binding_disabled":true,"cross_device_sync_compatible":true,"total_profiles":4,"portable_ready_profiles":4,"portable_readiness_pct":100.00})";
  Require(prismd::PortableKeyStatusToJson(full_ready) == expected_full_json,
          "full-ready PortableKeyStatusToJson should match canonical JSON");
}

void TestPortableKeyStatusToJsonEscapingAndNonFinite() {
  prismd::PortableKeyStatus custom{};
  custom.portable_key_version = "pk\"\\\b\f\n\r\t";
  custom.portable_key_version.push_back('\x05');
  custom.key_derivation = "HKDF\"Custom";
  custom.cipher = "AES\\256";
  custom.machine_binding_disabled = false;
  custom.cross_device_sync_compatible = false;
  custom.total_profiles = 3;
  custom.portable_ready_profiles = 1;
  custom.portable_readiness_pct = std::numeric_limits<double>::quiet_NaN();

  const std::string expected_json =
      R"({"portable_key_version":"pk\"\\\b\f\n\r\t\u0005","key_derivation":"HKDF\"Custom","cipher":"AES\\256","machine_binding_disabled":false,"cross_device_sync_compatible":false,"total_profiles":3,"portable_ready_profiles":1,"portable_readiness_pct":0.00})";
  Require(prismd::PortableKeyStatusToJson(custom) == expected_json,
          "PortableKeyStatusToJson must escape control chars and clamp NaN to 0.00");

  custom.portable_readiness_pct = std::numeric_limits<double>::infinity();
  Require(prismd::PortableKeyStatusToJson(custom) == expected_json,
          "PortableKeyStatusToJson must clamp infinity to 0.00");
}

}  // namespace

int main() {
  TestBundledFontRegistryMissingAndEmptyRoot();
  TestBundledFontRegistryPopulatedRoot();
  TestBundledFontRegistryToJsonEscaping();

  TestPortableKeyStatusEmptyStore();
  TestPortableKeyStatusPopulatedStore();
  TestPortableKeyStatusToJsonEscapingAndNonFinite();

  std::cout
      << R"({"suite":"prismd_font_registry_and_portable_key","status":"PASS"})"
      << "\n";
  return 0;
}
