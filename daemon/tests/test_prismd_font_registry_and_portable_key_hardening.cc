// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Bundled Cross-OS Font Registry and
// Portable Key Readiness & Cross-Device Sync Status Inspector

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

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

bool HasRawControlChar(const std::string& json) {
  for (const char ch : json) {
    if (static_cast<unsigned char>(ch) < 0x20U) {
      return true;
    }
  }
  return false;
}

struct ScopedTempDir {
  std::filesystem::path path;

  explicit ScopedTempDir(const std::string& suffix) {
    const auto now =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("prismd_font_reg_portable_key_harden_" + suffix + "_" +
            std::to_string(now));
    std::filesystem::create_directories(path);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

void TestEmptyStoresAndInputs() {
  ScopedTempDir temp_dir("empty");

  // 1) Empty string, missing path, and regular-file root for font registry.
  const std::filesystem::path missing_root = temp_dir.path / "missing_fonts";
  const std::filesystem::path file_root = temp_dir.path / "fonts_file";
  {
    std::ofstream ofs(file_root);
    ofs << "not a directory";
  }

  const prismd::BundledFontRegistryStatus empty_str_status =
      prismd::BuildBundledFontRegistryStatus("");
  const prismd::BundledFontRegistryStatus missing_status =
      prismd::BuildBundledFontRegistryStatus(missing_root.string());
  const prismd::BundledFontRegistryStatus file_root_status =
      prismd::BuildBundledFontRegistryStatus(file_root.string());

  for (const prismd::BundledFontRegistryStatus* st :
       {&empty_str_status, &missing_status, &file_root_status}) {
    Require(!st->font_root_present,
            "empty/missing/file font root should have font_root_present=false");
    Require(st->os_families_supported == 4,
            "os_families_supported should be 4");
    Require(st->packs_present_on_disk == 0,
            "packs_present_on_disk should be 0 when root is absent");
    Require(st->total_expected_fonts == 296,
            "total_expected_fonts should equal 296");
    Require(st->cross_os_isolation_enforced,
            "cross_os_isolation_enforced should be true");
    Require(st->registered_packs.size() == 4,
            "registered_packs should have 4 entries");
    for (const auto& pack : st->registered_packs) {
      Require(!pack.present_on_disk,
              "absent root pack should have present_on_disk=false");
      Require(pack.status == "fallback_host_filtered",
              "absent root pack status should be fallback_host_filtered");
      Require(pack.expected_core_fonts > 0,
              "canonical pack expected_core_fonts should be > 0");
    }
    const std::string json = prismd::BundledFontRegistryStatusToJson(*st);
    Require(!HasRawControlChar(json),
            "empty/missing font registry JSON must have no raw control chars");
    Require(json.find("\"font_root_present\":false") != std::string::npos,
            "empty/missing font registry JSON must report font_root_present");
    Require(json.find("\"packs_present_on_disk\":0") != std::string::npos,
            "empty/missing font registry JSON must report 0 packs present");
  }

  // 2) Existing but empty font root directory.
  const std::filesystem::path empty_dir = temp_dir.path / "empty_fonts_dir";
  std::filesystem::create_directories(empty_dir);
  const prismd::BundledFontRegistryStatus empty_dir_status =
      prismd::BuildBundledFontRegistryStatus(empty_dir.string());
  Require(empty_dir_status.font_root_present,
          "existing empty font root should have font_root_present=true");
  Require(empty_dir_status.packs_present_on_disk == 0,
          "existing empty font root should have 0 packs present");
  Require(empty_dir_status.os_families_supported == 4,
          "existing empty font root should support 4 OS families");
  const std::string empty_dir_json =
      prismd::BundledFontRegistryStatusToJson(empty_dir_status);
  Require(!HasRawControlChar(empty_dir_json),
          "empty dir font registry JSON must have no raw control chars");
  Require(empty_dir_json.find("\"font_root_present\":true") !=
              std::string::npos,
          "existing empty dir JSON should report font_root_present=true");

  // 3) Default-constructed BundledFontRegistryStatus serialization.
  const prismd::BundledFontRegistryStatus default_font_status{};
  const std::string default_font_json =
      prismd::BundledFontRegistryStatusToJson(default_font_status);
  Require(!HasRawControlChar(default_font_json),
          "default BundledFontRegistryStatus JSON must have no control chars");
  Require(default_font_json.find("\"registered_packs\":[]") != std::string::npos,
          "default BundledFontRegistryStatus JSON should have empty pack list");

  // 4) Empty ProfileStore and SnapshotStore for portable key status.
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");
  const prismd::PortableKeyStatus pk_status =
      prismd::BuildPortableKeyStatus(store, snapshots);

  Require(pk_status.portable_key_version == "prism-pk-v1",
          "empty store portable_key_version should be prism-pk-v1");
  Require(pk_status.key_derivation == "HKDF-SHA256+PBKDF2",
          "empty store key_derivation should be HKDF-SHA256+PBKDF2");
  Require(pk_status.cipher == "AES-256-GCM",
          "empty store cipher should be AES-256-GCM");
  Require(pk_status.machine_binding_disabled,
          "empty store machine_binding_disabled should be true");
  Require(pk_status.cross_device_sync_compatible,
          "empty store cross_device_sync_compatible should be true");
  Require(pk_status.total_profiles == 0,
          "empty store total_profiles should be 0");
  Require(pk_status.portable_ready_profiles == 0,
          "empty store portable_ready_profiles should be 0");
  Require(std::isfinite(pk_status.portable_readiness_pct) &&
              pk_status.portable_readiness_pct >= 0.0 &&
              pk_status.portable_readiness_pct <= 100.0 &&
              std::fabs(pk_status.portable_readiness_pct - 100.0) < 1e-9,
          "empty store portable_readiness_pct should be bounded 100.0");

  const std::string pk_json = prismd::PortableKeyStatusToJson(pk_status);
  Require(!HasRawControlChar(pk_json),
          "empty PortableKeyStatus JSON must have no raw control chars");
  Require(pk_json.find("\"total_profiles\":0") != std::string::npos,
          "empty PortableKeyStatus JSON should report total_profiles 0");
  Require(pk_json.find("\"portable_readiness_pct\":100.00") != std::string::npos,
          "empty PortableKeyStatus JSON should report 100.00 readiness");
}

void TestPopulatedRegistriesAndKeys() {
  ScopedTempDir temp_dir("populated");

  // 1) Partial font root with non-directory collision and unknown extra dirs.
  const std::filesystem::path font_root = temp_dir.path / "fonts";
  std::filesystem::create_directories(font_root / "windows");
  std::filesystem::create_directories(font_root / "android");
  std::filesystem::create_directories(font_root / "freebsd_extra");
  std::filesystem::create_directories(font_root / "ios_extra");
  {
    std::ofstream ofs(font_root / "macos");
    ofs << "regular file, not a pack directory";
  }

  const prismd::BundledFontRegistryStatus partial_fonts =
      prismd::BuildBundledFontRegistryStatus(font_root.string());
  Require(partial_fonts.font_root_present,
          "populated font root should have font_root_present=true");
  Require(partial_fonts.os_families_supported == 4,
          "unknown extra directories must not inflate os_families_supported");
  Require(partial_fonts.packs_present_on_disk == 2,
          "only windows and android directories should count as present");
  Require(partial_fonts.total_expected_fonts == 296,
          "total_expected_fonts should remain 296");
  Require(partial_fonts.registered_packs.size() == 4,
          "registered_packs should remain 4 canonical entries");
  Require(partial_fonts.registered_packs[0].os_family == "windows" &&
              partial_fonts.registered_packs[0].present_on_disk &&
              partial_fonts.registered_packs[0].status == "ready",
          "windows directory should be ready");
  Require(partial_fonts.registered_packs[1].os_family == "macos" &&
              !partial_fonts.registered_packs[1].present_on_disk &&
              partial_fonts.registered_packs[1].status ==
                  "fallback_host_filtered",
          "macos regular file must remain fallback_host_filtered");
  Require(partial_fonts.registered_packs[2].os_family == "linux" &&
              !partial_fonts.registered_packs[2].present_on_disk &&
              partial_fonts.registered_packs[2].status ==
                  "fallback_host_filtered",
          "missing linux dir must remain fallback_host_filtered");
  Require(partial_fonts.registered_packs[3].os_family == "android" &&
              partial_fonts.registered_packs[3].present_on_disk &&
              partial_fonts.registered_packs[3].status == "ready",
          "android directory should be ready");

  // 2) Upgrade to all 4 canonical OS font pack directories present.
  std::filesystem::remove(font_root / "macos");
  std::filesystem::create_directories(font_root / "macos");
  std::filesystem::create_directories(font_root / "linux");

  const prismd::BundledFontRegistryStatus full_fonts =
      prismd::BuildBundledFontRegistryStatus(font_root.string());
  Require(full_fonts.font_root_present,
          "full font root should have font_root_present=true");
  Require(full_fonts.packs_present_on_disk == 4,
          "all 4 canonical pack directories should count as present");
  for (const auto& pack : full_fonts.registered_packs) {
    Require(pack.present_on_disk && pack.status == "ready",
            "all canonical packs should be ready when all 4 dirs exist");
  }
  const std::string full_fonts_json =
      prismd::BundledFontRegistryStatusToJson(full_fonts);
  Require(!HasRawControlChar(full_fonts_json),
          "full font registry JSON must have no raw control chars");
  Require(full_fonts_json.find("\"packs_present_on_disk\":4") !=
              std::string::npos,
          "full font registry JSON should report 4 packs present");

  // 3) Populated ProfileStore + SnapshotStore with deleted profile isolation.
  prismd::ProfileStore store(temp_dir.path / "profiles");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots");

  std::vector<prismd::ProfileRecord> active;
  for (int i = 0; i < 5; ++i) {
    const prismd::ProfileRecord rec = store.CreateProfile(
        "KeyHardening_" + std::to_string(i), "real-windows11-rtx4070-us",
        (i % 2 == 0) ? "chromium" : "gecko");
    Require(!rec.id.empty(), "created profile id should be non-empty");
    active.push_back(rec);
  }

  // Deleted profile with snapshots must not affect totals or readiness.
  const prismd::ProfileRecord deleted_prof = store.CreateProfile(
      "DeletedWithSnaps", "real-macos15-m3pro-us", "chromium");
  Require(snapshots.CreateSnapshot(deleted_prof, "del-1").has_value(),
          "snapshot 1 for deleted profile should succeed");
  Require(snapshots.CreateSnapshot(deleted_prof, "del-2").has_value(),
          "snapshot 2 for deleted profile should succeed");
  Require(store.DeleteProfile(deleted_prof.id),
          "DeleteProfile should succeed for deleted_prof");

  // Step 0: 0/5 ready.
  {
    const prismd::PortableKeyStatus st =
        prismd::BuildPortableKeyStatus(store, snapshots);
    Require(st.total_profiles == 5, "step 0 total_profiles should be 5");
    Require(st.portable_ready_profiles == 0,
            "step 0 portable_ready_profiles should be 0");
    Require(std::isfinite(st.portable_readiness_pct) &&
                std::fabs(st.portable_readiness_pct - 0.0) < 1e-9,
            "step 0 portable_readiness_pct should be 0.0");
  }

  // Incrementally snapshot each active profile, including multiple snapshots
  // per profile to ensure readiness counts distinct profiles rather than snaps.
  for (std::size_t i = 0; i < active.size(); ++i) {
    const std::size_t snaps_to_add = (i == 0) ? 3U : ((i == 2) ? 2U : 1U);
    for (std::size_t s = 0; s < snaps_to_add; ++s) {
      Require(snapshots
                  .CreateSnapshot(active[i], "pk-snap-" + std::to_string(i) +
                                                 "-" + std::to_string(s))
                  .has_value(),
              "CreateSnapshot should succeed for active profile");
    }

    const prismd::PortableKeyStatus st =
        prismd::BuildPortableKeyStatus(store, snapshots);
    const std::size_t expected_ready = i + 1;
    const double expected_pct = 100.0 * static_cast<double>(expected_ready) /
                                static_cast<double>(active.size());

    Require(st.total_profiles == active.size(),
            "incremental total_profiles should stay 5");
    Require(st.portable_ready_profiles == expected_ready,
            "incremental portable_ready_profiles should match ready count");
    Require(st.portable_ready_profiles <= st.total_profiles,
            "portable_ready_profiles must never exceed total_profiles");
    Require(std::isfinite(st.portable_readiness_pct) &&
                st.portable_readiness_pct >= 0.0 &&
                st.portable_readiness_pct <= 100.0 &&
                std::fabs(st.portable_readiness_pct - expected_pct) < 1e-9,
            "incremental portable_readiness_pct should be bounded and exact");
    Require(st.machine_binding_disabled && st.cross_device_sync_compatible,
            "portable key flags should remain true");

    const std::string json = prismd::PortableKeyStatusToJson(st);
    Require(!HasRawControlChar(json),
            "populated PortableKeyStatus JSON must have no raw control chars");
  }

  // 4) Fractional percentage formatting (1/3 -> 33.33).
  prismd::ProfileStore frac_store(temp_dir.path / "frac_profiles");
  prismd::SnapshotStore frac_snaps(temp_dir.path / "frac_snapshots");
  const prismd::ProfileRecord f1 = frac_store.CreateProfile(
      "Frac1", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord f2 = frac_store.CreateProfile(
      "Frac2", "real-ubuntu24-rtx4060-de", "gecko");
  const prismd::ProfileRecord f3 = frac_store.CreateProfile(
      "Frac3", "real-android15-pixel9-us", "chromium");
  Require(!f1.id.empty() && !f2.id.empty() && !f3.id.empty(),
          "fractional profile ids should be non-empty");
  Require(frac_snaps.CreateSnapshot(f1, "only-one").has_value(),
          "fractional snapshot creation should succeed");

  const prismd::PortableKeyStatus frac_status =
      prismd::BuildPortableKeyStatus(frac_store, frac_snaps);
  Require(frac_status.total_profiles == 3 &&
              frac_status.portable_ready_profiles == 1,
          "fractional store should report 1 of 3 ready");
  const std::string frac_json = prismd::PortableKeyStatusToJson(frac_status);
  Require(!HasRawControlChar(frac_json),
          "fractional PortableKeyStatus JSON must have no raw control chars");
  Require(frac_json.find("\"portable_readiness_pct\":33.33") !=
              std::string::npos,
          "1/3 readiness should format as 33.33");
}

void TestJsonEscapingAndNonFinite() {
  // 1) BundledFontRegistryStatusToJson escaping.
  prismd::BundledFontRegistryStatus custom_fonts{};
  custom_fonts.font_root_present = true;
  custom_fonts.os_families_supported = 2;
  custom_fonts.packs_present_on_disk = 1;
  custom_fonts.total_expected_fonts = 99;
  custom_fonts.cross_os_isolation_enforced = false;

  prismd::OsFontPackEntry pack_a{};
  pack_a.os_family = "os-\"quoted\"\\slash\b\f\n\r\t";
  pack_a.os_family.push_back('\x01');
  pack_a.os_family.push_back('\x07');
  pack_a.os_family.push_back('\x1f');
  pack_a.pack_name = "pack\\\"combo";
  pack_a.expected_core_fonts = 50;
  pack_a.present_on_disk = true;
  pack_a.status = "ready\n\"strict\"\\mode";

  prismd::OsFontPackEntry pack_b{};
  pack_b.os_family = "nul";
  pack_b.os_family.push_back('\0');
  pack_b.os_family.append("tail");
  pack_b.pack_name = "back\\\\slash";
  pack_b.expected_core_fonts = 49;
  pack_b.present_on_disk = false;
  pack_b.status = "fallback\t\"filtered\"";

  custom_fonts.registered_packs.push_back(pack_a);
  custom_fonts.registered_packs.push_back(pack_b);

  const std::string font_json =
      prismd::BundledFontRegistryStatusToJson(custom_fonts);
  Require(!HasRawControlChar(font_json),
          "BundledFontRegistryStatusToJson must not emit raw control chars");
  Require(font_json.find("\\\"quoted\\\"") != std::string::npos,
          "BundledFontRegistryStatusToJson must escape double quotes");
  Require(font_json.find("\\\\slash") != std::string::npos,
          "BundledFontRegistryStatusToJson must escape backslashes");
  Require(font_json.find("pack\\\\\\\"combo") != std::string::npos,
          "BundledFontRegistryStatusToJson must escape backslash + quote");
  Require(font_json.find("\"cross_os_isolation_enforced\":false") !=
              std::string::npos,
          "BundledFontRegistryStatusToJson must serialize false booleans");

  // 2) PortableKeyStatusToJson escaping and non-finite clamping.
  prismd::PortableKeyStatus custom_pk{};
  custom_pk.portable_key_version = "pk-\"quoted\"\\ver\b\f\n\r\t";
  custom_pk.portable_key_version.push_back('\x01');
  custom_pk.portable_key_version.push_back('\x05');
  custom_pk.portable_key_version.push_back('\x1f');
  custom_pk.key_derivation = "HKDF";
  custom_pk.key_derivation.push_back('\0');
  custom_pk.key_derivation.append("\\\"KDF");
  custom_pk.cipher = "AES\\\"256\\GCM";
  custom_pk.machine_binding_disabled = false;
  custom_pk.cross_device_sync_compatible = false;
  custom_pk.total_profiles = 7;
  custom_pk.portable_ready_profiles = 2;

  const double non_finite_values[] = {
      std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity(),
      -std::numeric_limits<double>::infinity(),
  };

  for (const double bad_pct : non_finite_values) {
    custom_pk.portable_readiness_pct = bad_pct;
    const std::string pk_json = prismd::PortableKeyStatusToJson(custom_pk);
    Require(!HasRawControlChar(pk_json),
            "PortableKeyStatusToJson must not emit raw control chars");
    Require(pk_json.find("\\\"quoted\\\"") != std::string::npos,
            "PortableKeyStatusToJson must escape double quotes");
    Require(pk_json.find("\\\\ver") != std::string::npos,
            "PortableKeyStatusToJson must escape backslashes");
    Require(pk_json.find("\\\\\\\"KDF") != std::string::npos,
            "PortableKeyStatusToJson must escape backslash + quote");
    Require(pk_json.find("nan") == std::string::npos &&
                pk_json.find("NaN") == std::string::npos &&
                pk_json.find("inf") == std::string::npos &&
                pk_json.find("Inf") == std::string::npos,
            "PortableKeyStatusToJson must never emit NaN or Inf");
    Require(pk_json.find("\"portable_readiness_pct\":0.00") !=
                std::string::npos,
            "non-finite portable_readiness_pct must clamp to 0.00");
  }
}

void TestDeterminism() {
  ScopedTempDir temp_dir("determinism");

  // Font registry determinism across repeated invocations.
  const std::filesystem::path font_root = temp_dir.path / "fonts_det";
  std::filesystem::create_directories(font_root / "windows");
  std::filesystem::create_directories(font_root / "linux");

  const prismd::BundledFontRegistryStatus base_fonts =
      prismd::BuildBundledFontRegistryStatus(font_root.string());
  const std::string base_fonts_json =
      prismd::BundledFontRegistryStatusToJson(base_fonts);

  const prismd::BundledFontRegistryStatus base_missing_fonts =
      prismd::BuildBundledFontRegistryStatus(
          (temp_dir.path / "nonexistent_det").string());
  const std::string base_missing_fonts_json =
      prismd::BundledFontRegistryStatusToJson(base_missing_fonts);

  for (int iter = 0; iter < 5; ++iter) {
    const prismd::BundledFontRegistryStatus fonts =
        prismd::BuildBundledFontRegistryStatus(font_root.string());
    Require(fonts.font_root_present == base_fonts.font_root_present &&
                fonts.os_families_supported ==
                    base_fonts.os_families_supported &&
                fonts.packs_present_on_disk ==
                    base_fonts.packs_present_on_disk &&
                fonts.total_expected_fonts == base_fonts.total_expected_fonts &&
                fonts.cross_os_isolation_enforced ==
                    base_fonts.cross_os_isolation_enforced &&
                fonts.registered_packs.size() ==
                    base_fonts.registered_packs.size(),
            "BuildBundledFontRegistryStatus must be deterministic");
    for (std::size_t i = 0; i < fonts.registered_packs.size(); ++i) {
      const auto& cur = fonts.registered_packs[i];
      const auto& ref = base_fonts.registered_packs[i];
      Require(cur.os_family == ref.os_family &&
                  cur.pack_name == ref.pack_name &&
                  cur.expected_core_fonts == ref.expected_core_fonts &&
                  cur.present_on_disk == ref.present_on_disk &&
                  cur.status == ref.status,
              "registered_packs order and fields must be deterministic");
    }
    Require(prismd::BundledFontRegistryStatusToJson(fonts) == base_fonts_json,
            "BundledFontRegistryStatusToJson must be deterministic");

    const prismd::BundledFontRegistryStatus missing =
        prismd::BuildBundledFontRegistryStatus(
            (temp_dir.path / "nonexistent_det").string());
    Require(prismd::BundledFontRegistryStatusToJson(missing) ==
                base_missing_fonts_json,
            "missing-root BundledFontRegistryStatusToJson must be deterministic");
  }

  // Portable key status determinism across repeated invocations.
  prismd::ProfileStore store(temp_dir.path / "profiles_det");
  prismd::SnapshotStore snapshots(temp_dir.path / "snapshots_det");
  const prismd::ProfileRecord p1 = store.CreateProfile(
      "DetAlpha", "real-windows11-rtx4070-us", "chromium");
  const prismd::ProfileRecord p2 = store.CreateProfile(
      "DetBeta", "real-macos15-m3pro-us", "gecko");
  const prismd::ProfileRecord p3 = store.CreateProfile(
      "DetGamma", "real-ubuntu24-rtx4060-de", "chromium");
  Require(!p1.id.empty() && !p2.id.empty() && !p3.id.empty(),
          "determinism profile ids should be non-empty");
  Require(snapshots.CreateSnapshot(p1, "det-1").has_value(),
          "determinism snapshot 1 should succeed");
  Require(snapshots.CreateSnapshot(p1, "det-2").has_value(),
          "determinism snapshot 2 should succeed");
  Require(snapshots.CreateSnapshot(p3, "det-3").has_value(),
          "determinism snapshot 3 should succeed");

  const prismd::PortableKeyStatus base_pk =
      prismd::BuildPortableKeyStatus(store, snapshots);
  const std::string base_pk_json = prismd::PortableKeyStatusToJson(base_pk);

  for (int iter = 0; iter < 5; ++iter) {
    const prismd::PortableKeyStatus pk =
        prismd::BuildPortableKeyStatus(store, snapshots);
    Require(pk.portable_key_version == base_pk.portable_key_version &&
                pk.key_derivation == base_pk.key_derivation &&
                pk.cipher == base_pk.cipher &&
                pk.machine_binding_disabled ==
                    base_pk.machine_binding_disabled &&
                pk.cross_device_sync_compatible ==
                    base_pk.cross_device_sync_compatible &&
                pk.total_profiles == base_pk.total_profiles &&
                pk.portable_ready_profiles == base_pk.portable_ready_profiles &&
                std::fabs(pk.portable_readiness_pct -
                          base_pk.portable_readiness_pct) < 1e-12,
            "BuildPortableKeyStatus must be deterministic");
    Require(prismd::PortableKeyStatusToJson(pk) == base_pk_json,
            "PortableKeyStatusToJson must be deterministic");
  }
}

}  // namespace

int main() {
  TestEmptyStoresAndInputs();
  TestPopulatedRegistriesAndKeys();
  TestJsonEscapingAndNonFinite();
  TestDeterminism();

  std::cout
      << R"({"suite":"prismd_font_registry_and_portable_key_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
