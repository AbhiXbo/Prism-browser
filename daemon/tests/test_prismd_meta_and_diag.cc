// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (Profile Metadata Store & Health Diagnostics)

#include "audit_ledger.h"
#include "health_diagnostics.h"
#include "profile_store.h"
#include "profile_tags.h"

#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

class ScopedTempDir {
 public:
  explicit ScopedTempDir(const std::string& prefix) {
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = std::filesystem::temp_directory_path() /
            (prefix + "_" + std::to_string(::getpid()) + "_" +
             std::to_string(now));
    std::filesystem::create_directories(path_);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;

  const std::filesystem::path& path() const noexcept { return path_; }

 private:
  std::filesystem::path path_;
};

void TestProfileMetaStorePersistence() {
  ScopedTempDir tmp("prismd_profile_meta_test");
  const std::filesystem::path meta_dir = tmp.path() / "meta_store";

  const std::string profile_id_1 = "prof-alpha-01";
  const std::string group_1 = "ecommerce";
  const std::string tags_1 = "us-east,warmed,tier-1";
  const std::string notes_1 =
      "Primary checkout profile\nLine 2\twith tab and \\backslash\\r";

  const std::string profile_id_2 = "prof-beta-02";
  const std::string group_2 = "social-ops";
  const std::string tags_2 = "eu-west,mobile";
  const std::string notes_2 = "Secondary account notes";

  {
    prismd::ProfileMetaStore store(meta_dir);

    // Unknown profile returns empty optional.
    PRISM_REQUIRE(!store.GetMeta(profile_id_1).has_value());

    const prismd::ProfileMeta saved_1 =
        store.SetMeta(profile_id_1, group_1, tags_1, notes_1);
    PRISM_REQUIRE(saved_1.profile_id == profile_id_1);
    PRISM_REQUIRE(saved_1.group_name == group_1);
    PRISM_REQUIRE(saved_1.tags_csv == tags_1);
    PRISM_REQUIRE(saved_1.notes == notes_1);

    (void)store.SetMeta(profile_id_2, group_2, tags_2, notes_2);

    const std::optional<prismd::ProfileMeta> immediate =
        store.GetMeta(profile_id_1);
    PRISM_REQUIRE(immediate.has_value());
    PRISM_REQUIRE(immediate->group_name == group_1);
    PRISM_REQUIRE(immediate->tags_csv == tags_1);
    PRISM_REQUIRE(immediate->notes == notes_1);
  }

  // Reload a fresh ProfileMetaStore instance on the same directory.
  {
    prismd::ProfileMetaStore reloaded(meta_dir);

    const std::optional<prismd::ProfileMeta> got_1 =
        reloaded.GetMeta(profile_id_1);
    PRISM_REQUIRE(got_1.has_value());
    PRISM_REQUIRE(got_1->profile_id == profile_id_1);
    PRISM_REQUIRE(got_1->group_name == group_1);
    PRISM_REQUIRE(got_1->tags_csv == tags_1);
    PRISM_REQUIRE(got_1->notes == notes_1);

    const std::optional<prismd::ProfileMeta> got_2 =
        reloaded.GetMeta(profile_id_2);
    PRISM_REQUIRE(got_2.has_value());
    PRISM_REQUIRE(got_2->profile_id == profile_id_2);
    PRISM_REQUIRE(got_2->group_name == group_2);
    PRISM_REQUIRE(got_2->tags_csv == tags_2);
    PRISM_REQUIRE(got_2->notes == notes_2);

    PRISM_REQUIRE(!reloaded.GetMeta("prof-nonexistent").has_value());

    // Overwrite existing profile metadata and verify persistence across reload.
    (void)reloaded.SetMeta(profile_id_2, "archived", "retired", "Updated note");
  }

  {
    prismd::ProfileMetaStore reloaded_again(meta_dir);
    const std::optional<prismd::ProfileMeta> updated =
        reloaded_again.GetMeta(profile_id_2);
    PRISM_REQUIRE(updated.has_value());
    PRISM_REQUIRE(updated->group_name == "archived");
    PRISM_REQUIRE(updated->tags_csv == "retired");
    PRISM_REQUIRE(updated->notes == "Updated note");
  }
}

void TestRunDaemonDiagnostics() {
  ScopedTempDir tmp("prismd_health_diag_test");
  const std::filesystem::path store_dir = tmp.path() / "store";
  const std::filesystem::path ledger_dir = tmp.path() / "ledger";
  const std::filesystem::path engine_bin = tmp.path() / "prism_chromium_bin";

  {
    std::ofstream out(engine_bin, std::ios::binary | std::ios::trunc);
    PRISM_REQUIRE(out.good());
    out << "ELF-prism-clean-engine-binary-v1\n";
    out.flush();
    PRISM_REQUIRE(out.good());
  }

  prismd::ProfileStore store(store_dir);
  PRISM_REQUIRE(
      store.RegisterEngine("chromium", "134.0.0", engine_bin.string(), 35));

  prismd::AuditLedger ledger(ledger_dir);
  (void)ledger.Append("daemon.start", "unit_test_boot");
  (void)ledger.Append("engine.register", "chromium:134.0.0");
  PRISM_REQUIRE(ledger.VerifyChain());

  // Clean store + valid ledger + 35 C++20 modules => overall_ok == true.
  {
    const prismd::DiagnosticsReport report =
        prismd::RunDaemonDiagnostics(store, ledger, 35);
    PRISM_REQUIRE(report.overall_ok);
    PRISM_REQUIRE(report.engine_modules == 35);
    PRISM_REQUIRE(report.verified_engines == 1);
    PRISM_REQUIRE(report.tampered_engines == 0);
    PRISM_REQUIRE(report.audit_chain_valid);
    PRISM_REQUIRE(!report.platform.empty());
  }

  // Wrong module count => overall_ok == false.
  {
    const prismd::DiagnosticsReport bad_modules =
        prismd::RunDaemonDiagnostics(store, ledger, 34);
    PRISM_REQUIRE(!bad_modules.overall_ok);
    PRISM_REQUIRE(bad_modules.engine_modules == 34);
    PRISM_REQUIRE(bad_modules.verified_engines == 1);
    PRISM_REQUIRE(bad_modules.tampered_engines == 0);
    PRISM_REQUIRE(bad_modules.audit_chain_valid);
  }

  // Tamper with the registered engine binary on disk => overall_ok == false.
  {
    std::ofstream out(engine_bin, std::ios::binary | std::ios::app);
    PRISM_REQUIRE(out.good());
    out << "TAMPERED-PAYLOAD";
    out.flush();
    PRISM_REQUIRE(out.good());
  }

  {
    const prismd::DiagnosticsReport tampered =
        prismd::RunDaemonDiagnostics(store, ledger, 35);
    PRISM_REQUIRE(!tampered.overall_ok);
    PRISM_REQUIRE(tampered.engine_modules == 35);
    PRISM_REQUIRE(tampered.verified_engines == 0);
    PRISM_REQUIRE(tampered.tampered_engines == 1);
    PRISM_REQUIRE(tampered.audit_chain_valid);
  }
}

}  // namespace

int main() {
  TestProfileMetaStorePersistence();
  TestRunDaemonDiagnostics();
  std::cout << "{\"suite\":\"prismd_meta_and_diag\",\"status\":\"PASS\"}\n";
  return 0;
}
