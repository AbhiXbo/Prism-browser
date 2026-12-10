// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Unit Tests for prismd (DeviceCaptureStore, capture_ops, AuditLedger, audit_summary)

#include "audit_ledger.h"
#include "audit_summary.h"
#include "capture_ops.h"
#include "device_capture.h"

#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

// Weak fallback for standalone daemon unit-test builds that do not link
// libprism_engine.so; overridden automatically when the engine C-ABI is linked.
extern "C" __attribute__((weak)) int32_t prism_webgl_validate_pair(
    const char* os_family,
    const char* renderer) {
  if (!os_family || !*os_family || !renderer || !*renderer) {
    return -1;
  }
  auto to_lower = [](const char* s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
      return static_cast<char>(std::tolower(c));
    });
    return out;
  };
  const std::string os = to_lower(os_family);
  const std::string rend = to_lower(renderer);
  const bool has_metal =
      rend.find("metal") != std::string::npos ||
      rend.find("apple m") != std::string::npos ||
      rend.find("apple gpu") != std::string::npos;
  const bool has_d3d =
      rend.find("direct3d") != std::string::npos ||
      rend.find("d3d11") != std::string::npos ||
      rend.find("d3d12") != std::string::npos ||
      rend.find("d3d9") != std::string::npos;
  const bool has_mobile =
      rend.find("adreno") != std::string::npos ||
      rend.find("mali") != std::string::npos ||
      rend.find("powervr") != std::string::npos ||
      rend.find("xclipse") != std::string::npos;
  const bool has_mesa =
      rend.find("mesa") != std::string::npos ||
      rend.find("radeonsi") != std::string::npos;

  if (os == "windows") return (!has_metal && !has_mobile && !has_mesa) ? 1 : 0;
  if (os == "macos") return (!has_d3d && !has_mobile && !has_mesa) ? 1 : 0;
  if (os == "linux") return (!has_d3d && !has_metal && !has_mobile) ? 1 : 0;
  if (os == "android") return (!has_d3d && !has_metal) ? 1 : 0;
  return 0;
}

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

class TempDirGuard {
 public:
  explicit TempDirGuard(const std::string& prefix) {
    const auto now_ns = std::chrono::steady_clock::now().time_since_epoch().count();
    path_ = std::filesystem::temp_directory_path() /
            (prefix + "_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
             std::to_string(static_cast<long long>(now_ns)));
    std::filesystem::create_directories(path_);
  }

  ~TempDirGuard() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  TempDirGuard(const TempDirGuard&) = delete;
  TempDirGuard& operator=(const TempDirGuard&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

void TestDeviceCapturesAndOps(const std::filesystem::path& temp_dir) {
  prismd::DeviceCaptureStore store(temp_dir);

  const std::string win_id = "cap-win-01";
  const std::string win_gpu =
      "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0, D3D11)";
  const std::string win_ua =
      "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
  const std::string win_json =
      "{\"capture_id\":\"" + win_id +
      "\",\"os_family\":\"windows\",\"gpu_renderer\":\"" + win_gpu +
      "\",\"user_agent\":\"" + win_ua +
      "\",\"timezone\":\"America/New_York\",\"locale\":\"en-US\"}";

  const auto win_res = store.ImportCapture(
      win_id, "windows", win_gpu, win_ua, "America/New_York", "en-US", win_json);
  PRISM_REQUIRE(win_res.ok);
  PRISM_REQUIRE(win_res.error.empty());
  PRISM_REQUIRE(win_res.record.capture_id == win_id);
  PRISM_REQUIRE(win_res.record.sha256.size() == 64);

  const std::string linux_id = "cap-linux-01";
  const std::string linux_gpu =
      "ANGLE (Mesa, AMD Radeon RX 7800 XT (radeonsi, navi32, LLVM 18.1.3), OpenGL 4.6)";
  const std::string linux_ua =
      "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
  const std::string linux_json =
      "{\"capture_id\":\"" + linux_id +
      "\",\"os_family\":\"linux\",\"gpu_renderer\":\"" + linux_gpu +
      "\",\"user_agent\":\"" + linux_ua +
      "\",\"timezone\":\"Europe/Berlin\",\"locale\":\"de-DE\"}";

  const auto linux_res = store.ImportCapture(
      linux_id, "linux", linux_gpu, linux_ua, "Europe/Berlin", "de-DE", linux_json);
  PRISM_REQUIRE(linux_res.ok);
  PRISM_REQUIRE(linux_res.error.empty());
  PRISM_REQUIRE(linux_res.record.capture_id == linux_id);
  PRISM_REQUIRE(linux_res.record.sha256.size() == 64);

  PRISM_REQUIRE(store.ListCaptures().size() == 2);

  // FindCaptureById finds the imported Windows capture.
  const auto found_win = prismd::FindCaptureById(store, win_id);
  PRISM_REQUIRE(found_win.has_value());
  PRISM_REQUIRE(found_win->capture_id == win_id);
  PRISM_REQUIRE(found_win->os_family == "windows");
  PRISM_REQUIRE(found_win->gpu_renderer == win_gpu);
  PRISM_REQUIRE(found_win->timezone == "America/New_York");
  PRISM_REQUIRE(found_win->locale == "en-US");

  // FindCaptureById returns std::nullopt for an unknown capture ID.
  const auto missing = prismd::FindCaptureById(store, "cap-unknown-999");
  PRISM_REQUIRE(missing == std::nullopt);

  // FilterCapturesByOs is case-insensitive and returns 1 record for "WINDOWS".
  const auto win_filtered = prismd::FilterCapturesByOs(store, "WINDOWS");
  PRISM_REQUIRE(win_filtered.size() == 1);
  PRISM_REQUIRE(win_filtered[0].capture_id == win_id);
  PRISM_REQUIRE(win_filtered[0].os_family == "windows");

  // Verify Linux filter and unfiltered listing as well.
  const auto linux_filtered = prismd::FilterCapturesByOs(store, "Linux");
  PRISM_REQUIRE(linux_filtered.size() == 1);
  PRISM_REQUIRE(linux_filtered[0].capture_id == linux_id);

  const auto all_captures = prismd::FilterCapturesByOs(store, "");
  PRISM_REQUIRE(all_captures.size() == 2);
}

void TestAuditLedgerAndSummary(const std::filesystem::path& temp_dir) {
  prismd::AuditLedger ledger(temp_dir);

  const auto e1 = ledger.Append("profile.create", "profile_id=prof-win-01");
  const auto e2 = ledger.Append("engine.register", "engine_id=chromium-131");

  PRISM_REQUIRE(e1.seq == 1);
  PRISM_REQUIRE(e2.seq == 2);
  PRISM_REQUIRE(e1.hash.size() == 64);
  PRISM_REQUIRE(e2.hash.size() == 64);
  PRISM_REQUIRE(e2.prev_hash == e1.hash);

  auto summary = prismd::SummarizeAuditLedger(ledger);
  PRISM_REQUIRE(summary.total_entries == 2);
  PRISM_REQUIRE(summary.chain_valid == true);
  PRISM_REQUIRE(summary.latest_hash.size() == 64);
  PRISM_REQUIRE(summary.latest_hash == e2.hash);
  PRISM_REQUIRE(summary.event_counts["profile.create"] == 1);
  PRISM_REQUIRE(summary.event_counts["engine.register"] == 1);
  PRISM_REQUIRE(summary.event_counts.size() == 2);
}

}  // namespace

int main() {
  std::filesystem::path created_temp_dir;
  {
    TempDirGuard temp_dir("prismd_captures_and_audit");
    created_temp_dir = temp_dir.path();
    TestDeviceCapturesAndOps(temp_dir.path());
    TestAuditLedgerAndSummary(temp_dir.path());
  }
  PRISM_REQUIRE(!std::filesystem::exists(created_temp_dir));

  std::cout << "{\"suite\":\"prismd_captures_and_audit\",\"status\":\"PASS\"}\n";
  return 0;
}
