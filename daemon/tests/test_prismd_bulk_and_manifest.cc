// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (Bulk Proxy Parser & Engine Manifest)

#include "engine_manifest.h"
#include "profile_store.h"
#include "proxy_bulk_parser.h"

#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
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

void TestParseBulkProxyList() {
  const std::string raw_list =
      "# comment\n"
      "   \n"
      "socks5://u:p@1.2.3.4:1080\n"
      "5.6.7.8:8080:u2:p2\n"
      "malformed-line-without-port\n"
      "ftp://1.2.3.4:21\n"
      "9.9.9.9:70000\n"
      "   # indented comment\n"
      "http://missingpass@10.0.0.1:3128\n";

  const prismd::BulkProxyParseResult result =
      prismd::ParseBulkProxyList(raw_list);

  PRISM_REQUIRE(result.entries.size() == 2);
  PRISM_REQUIRE(result.skipped_lines == 4);

  PRISM_REQUIRE(result.entries[0].scheme == "socks5");
  PRISM_REQUIRE(result.entries[0].host == "1.2.3.4");
  PRISM_REQUIRE(result.entries[0].port == 1080);
  PRISM_REQUIRE(result.entries[0].username == "u");
  PRISM_REQUIRE(result.entries[0].password == "p");

  PRISM_REQUIRE(result.entries[1].scheme == "http");
  PRISM_REQUIRE(result.entries[1].host == "5.6.7.8");
  PRISM_REQUIRE(result.entries[1].port == 8080);
  PRISM_REQUIRE(result.entries[1].username == "u2");
  PRISM_REQUIRE(result.entries[1].password == "p2");

  // Empty and comment-only input yields zero entries and zero skipped lines.
  const prismd::BulkProxyParseResult empty_res =
      prismd::ParseBulkProxyList("# only comments\n\n   \n");
  PRISM_REQUIRE(empty_res.entries.empty());
  PRISM_REQUIRE(empty_res.skipped_lines == 0);
}

void TestVerifyAllRegisteredEngines() {
  ScopedTempDir tmp("prismd_engine_manifest_test");
  const std::filesystem::path data_dir = tmp.path() / "store";
  const std::filesystem::path engine_bin = tmp.path() / "chromium_fake_bin";

  {
    std::ofstream out(engine_bin, std::ios::binary | std::ios::trunc);
    PRISM_REQUIRE(out.good());
    out << "ELF-fake-prism-engine-binary-payload-v1\n";
    out.flush();
    PRISM_REQUIRE(out.good());
  }

  prismd::ProfileStore store(data_dir);

  // Before registering any engine, summary should be all zeroes.
  {
    const prismd::EngineVerifySummary empty_summary =
        prismd::VerifyAllRegisteredEngines(store);
    PRISM_REQUIRE(empty_summary.total == 0);
    PRISM_REQUIRE(empty_summary.valid == 0);
    PRISM_REQUIRE(empty_summary.tampered == 0);
    PRISM_REQUIRE(empty_summary.tampered_ids.empty());
  }

  PRISM_REQUIRE(
      store.RegisterEngine("chromium", "134.0.0", engine_bin.string()));

  // Untampered registered binary verifies cleanly.
  {
    const prismd::EngineVerifySummary ok_summary =
        prismd::VerifyAllRegisteredEngines(store);
    PRISM_REQUIRE(ok_summary.total == 1);
    PRISM_REQUIRE(ok_summary.valid == 1);
    PRISM_REQUIRE(ok_summary.tampered == 0);
    PRISM_REQUIRE(ok_summary.tampered_ids.empty());
  }

  // Tamper with the binary on disk and verify integrity check catches it.
  {
    std::ofstream out(engine_bin, std::ios::binary | std::ios::app);
    PRISM_REQUIRE(out.good());
    out << "TAMPERED-BYTES";
    out.flush();
    PRISM_REQUIRE(out.good());
  }

  {
    const prismd::EngineVerifySummary tampered_summary =
        prismd::VerifyAllRegisteredEngines(store);
    PRISM_REQUIRE(tampered_summary.total == 1);
    PRISM_REQUIRE(tampered_summary.valid == 0);
    PRISM_REQUIRE(tampered_summary.tampered == 1);
    PRISM_REQUIRE(tampered_summary.tampered_ids.size() == 1);
    PRISM_REQUIRE(tampered_summary.tampered_ids[0] == "chromium:134.0.0");
  }
}

}  // namespace

int main() {
  TestParseBulkProxyList();
  TestVerifyAllRegisteredEngines();
  std::cout << "{\"suite\":\"prismd_bulk_and_manifest\",\"status\":\"PASS\"}\n";
  return 0;
}
