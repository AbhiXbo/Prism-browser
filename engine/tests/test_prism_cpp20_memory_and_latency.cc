// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — C++20 Memory & Latency Bound Suite
//
// Proves the C-ABI hot paths (clamping, wire-order validation, WebGL limits,
// biometrics trajectory bounds, and deterministic farbling) are allocation-free
// and bounded in time. Zero-KiB VmRSS growth invariance is asserted on Linux
// via /proc/self/status; other platforms still enforce latency and correctness.

#include "prism_cabi.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

namespace {

int g_failures = 0;

constexpr std::array<const char*, 8> kMalformedAlpnCases = {
    ",",      "h3,",    ",h3",    "h3,,h2",
    "h3,h3",  "h2,h3",  "h4,h3",  "   ",
};

constexpr std::array<const char*, 8> kMalformedHttp2Cases = {
    "0,1,2",  "1,2,7",  "1,1,2",  "6,5,4",
    "1,3,2",  "1,,2",   ",",      "   ",
};

void Check(bool condition, const char* what) {
  if (!condition) {
    std::cerr << "FAIL: " << what << "\n";
    ++g_failures;
  }
}

double ElapsedMs(std::chrono::steady_clock::time_point start,
                 std::chrono::steady_clock::time_point end) {
  return std::chrono::duration<double, std::milli>(end - start).count();
}

// Returns resident set size in KiB, or -1 when unavailable (non-Linux).
long ReadVmRssKb() {
#if defined(__linux__)
  std::ifstream status("/proc/self/status");
  std::string line;
  while (std::getline(status, line)) {
    if (line.rfind("VmRSS:", 0) == 0) {
      std::istringstream value(line.substr(6));
      long kb = 0;
      value >> kb;
      return kb;
    }
  }
#endif
  return -1;
}

void TestDeterministicKernelsOnce() {
  constexpr uint64_t kSeed = 0x505249534D000002ULL;
  Check(prism_canvas_verify_determinism(kSeed, 64, 64) == 1,
        "canvas determinism under latency suite");
  Check(prism_audio_verify_determinism(kSeed, 48000) == 1,
        "audio determinism under latency suite");
  Check(prism_rects_verify_determinism(kSeed, 640.0, 480.0) == 1,
        "rects determinism under latency suite");
}

void TestWebGlAndBiometricsBounds() {
  // WebGL pair validation: coherent OS/renderer pairs and cross-OS mismatches.
  Check(prism_webgl_validate_pair(nullptr, "ANGLE") == PRISM_ERR_INVALID_ARG,
        "webgl validate pair rejects null os");
  Check(prism_webgl_validate_pair("windows", nullptr) == PRISM_ERR_INVALID_ARG,
        "webgl validate pair rejects null renderer");
  Check(prism_webgl_validate_pair(
            "windows",
            "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0, D3D11)") == 1,
        "webgl validate pair accepts coherent Windows D3D11");
  Check(prism_webgl_validate_pair(
            "macos",
            "ANGLE (Apple, ANGLE Metal Renderer: Apple M3, Unspecified Version)") == 1,
        "webgl validate pair accepts coherent macOS Metal");
  Check(prism_webgl_validate_pair(
            "macos",
            "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0, D3D11)") == 0,
        "webgl validate pair rejects D3D11 on macOS");
  Check(prism_webgl_validate_pair(
            "windows",
            "ANGLE (Apple, ANGLE Metal Renderer: Apple M3, Unspecified Version)") == 0,
        "webgl validate pair rejects Metal on Windows");

  // WebGL2 hardened numeric limits via C-ABI.
  uint32_t out_u32 = 0u;
  Check(prism_webgl2_clamp_uniform_vectors(1024u, 4096u, nullptr) ==
            PRISM_ERR_INVALID_ARG,
        "webgl2 uniform vectors rejects null out");
  Check(prism_webgl2_clamp_uniform_vectors(0u, 4096u, &out_u32) == PRISM_OK &&
            out_u32 == 256u,
        "webgl2 uniform vectors floors 0 to 256");
  Check(prism_webgl2_clamp_uniform_vectors(4096u, 1024u, &out_u32) == PRISM_OK &&
            out_u32 == 1024u,
        "webgl2 uniform vectors caps at tier_max 1024");
  Check(prism_webgl2_clamp_uniform_vectors(
            std::numeric_limits<uint32_t>::max(),
            std::numeric_limits<uint32_t>::max(), &out_u32) == PRISM_OK &&
            out_u32 == 4096u,
        "webgl2 uniform vectors caps UINT32_MAX to 4096");

  Check(prism_webgl2_clamp_max_color_attachments(8u, nullptr) ==
            PRISM_ERR_INVALID_ARG,
        "webgl2 color attachments rejects null out");
  Check(prism_webgl2_clamp_max_color_attachments(0u, &out_u32) == PRISM_OK &&
            out_u32 == 4u,
        "webgl2 color attachments floors 0 to 4");
  Check(prism_webgl2_clamp_max_color_attachments(4u, &out_u32) == PRISM_OK &&
            out_u32 == 4u,
        "webgl2 color attachments keeps 4 at 4");
  Check(prism_webgl2_clamp_max_color_attachments(
            std::numeric_limits<uint32_t>::max(), &out_u32) == PRISM_OK &&
            out_u32 == 8u,
        "webgl2 color attachments caps UINT32_MAX to 8");

  Check(prism_webgl2_clamp_max_uniform_block_size_bytes(32768u, 65536u, nullptr) ==
            PRISM_ERR_INVALID_ARG,
        "webgl2 uniform block size rejects null out");
  Check(prism_webgl2_clamp_max_uniform_block_size_bytes(0u, 0u, &out_u32) ==
                PRISM_OK &&
            out_u32 == 16384u,
        "webgl2 uniform block size floors 0 to 16384");
  Check(prism_webgl2_clamp_max_uniform_block_size_bytes(16399u, 0u, &out_u32) ==
                PRISM_OK &&
            out_u32 == 16384u,
        "webgl2 uniform block size aligns down to 16-byte multiple");
  Check(prism_webgl2_clamp_max_uniform_block_size_bytes(
            65536u, 100u, &out_u32) == PRISM_OK &&
            out_u32 == 16384u,
        "webgl2 uniform block size sanitizes sub-floor tier_max");
  Check(prism_webgl2_clamp_max_uniform_block_size_bytes(
            std::numeric_limits<uint32_t>::max(), 0u, &out_u32) == PRISM_OK &&
            out_u32 == 65536u,
        "webgl2 uniform block size caps UINT32_MAX to 65536");

  // Biometrics trajectory C-ABI zero-len & boundary validation.
  const double kNaN = std::numeric_limits<double>::quiet_NaN();
  const double kInf = std::numeric_limits<double>::infinity();
  std::array<char, 256> small_buf{};
  Check(prism_biometrics_generate_trajectory(1u, kNaN, 0.0, 10.0, 10.0, 24.0,
                                             small_buf.data(), small_buf.size()) ==
            PRISM_ERR_INVALID_ARG,
        "biometrics trajectory rejects NaN coordinate");
  Check(prism_biometrics_generate_trajectory(1u, 0.0, 0.0, kInf, 10.0, 24.0,
                                             small_buf.data(), small_buf.size()) ==
            PRISM_ERR_INVALID_ARG,
        "biometrics trajectory rejects Inf coordinate");
  Check(prism_biometrics_generate_trajectory(1u, 0.0, 0.0, 10.0, 10.0, 0.0,
                                             small_buf.data(), small_buf.size()) ==
            PRISM_ERR_INVALID_ARG,
        "biometrics trajectory rejects zero target width");
  Check(prism_biometrics_generate_trajectory(1u, 0.0, 0.0, 10.0, 10.0, -4.0,
                                             small_buf.data(), small_buf.size()) ==
            PRISM_ERR_INVALID_ARG,
        "biometrics trajectory rejects negative target width");
  Check(prism_biometrics_generate_trajectory(1u, 0.0, 0.0, 10.0, 10.0, 24.0,
                                             nullptr, 64u) ==
            PRISM_ERR_INVALID_ARG,
        "biometrics trajectory rejects null buffer with nonzero len");
  Check(prism_biometrics_generate_trajectory(1u, 0.0, 0.0, 10.0, 10.0, 24.0,
                                             small_buf.data(), 0u) ==
            PRISM_ERR_BUFFER_TOO_SMALL,
        "biometrics trajectory rejects non-null buffer with zero len");

  // Zero-distance trajectory: size query, undersized buffer, and exact fit.
  const int32_t zero_needed = prism_biometrics_generate_trajectory(
      42u, 100.0, 200.0, 100.0, 200.0, 24.0, nullptr, 0u);
  Check(zero_needed > 2 && static_cast<std::size_t>(zero_needed) <= small_buf.size(),
        "biometrics zero-distance size query returns valid needed length");
  if (zero_needed > 2 && static_cast<std::size_t>(zero_needed) <= small_buf.size()) {
    Check(prism_biometrics_generate_trajectory(
              42u, 100.0, 200.0, 100.0, 200.0, 24.0, small_buf.data(),
              static_cast<std::size_t>(zero_needed - 1)) ==
              PRISM_ERR_BUFFER_TOO_SMALL,
          "biometrics zero-distance rejects buf_len == needed - 1");
    const int32_t written = prism_biometrics_generate_trajectory(
        42u, 100.0, 200.0, 100.0, 200.0, 24.0, small_buf.data(),
        static_cast<std::size_t>(zero_needed));
    Check(written == zero_needed - 1,
          "biometrics zero-distance writes exact JSON byte count");
    Check(small_buf[0] == '[' &&
              small_buf[static_cast<std::size_t>(written - 1)] == ']',
          "biometrics zero-distance emits valid JSON array");
  }

  // Autofill C-ABI scope check boundaries.
  Check(prism_autofill_check_scope(nullptr, "https://a.example", "p1",
                                   "https://a.example") == PRISM_ERR_INVALID_ARG,
        "autofill check scope rejects null arg");
  Check(prism_autofill_check_scope("prof-1", "HTTPS://App.Example:443", "prof-1",
                                   "https://app.example") == 1,
        "autofill check scope matches canonicalized same profile/origin");
  Check(prism_autofill_check_scope("prof-1", "https://app.example", "prof-2",
                                   "https://app.example") == 0,
        "autofill check scope denies cross-profile");
  Check(prism_autofill_check_scope("prof-1", "https://app.example", "prof-1",
                                   "https://evil.example") == 0,
        "autofill check scope denies cross-origin");
}

void TestClampLatency() {
  constexpr int kIterations = 200000;

  // Warm up branch predictors / icache before timing (no volatile compound
  // assignment; folded into the printed sink to prevent dead-code elimination).
  uint64_t warm = 0;
  for (int i = 0; i < 2000; ++i) {
    uint32_t out = 0;
    prism_tls_clamp_record_size_limit(static_cast<uint32_t>(i), &out);
    warm += out;
  }

  uint64_t sink = warm;
  int mismatches = 0;
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < kIterations; ++i) {
    uint32_t record_limit = 0;
    const uint32_t raw_record =
        (i == 0) ? 0u
                 : ((i == 1) ? std::numeric_limits<uint32_t>::max()
                             : static_cast<uint32_t>(i * 37));
    if (prism_tls_clamp_record_size_limit(raw_record, &record_limit) !=
        PRISM_OK) {
      ++mismatches;
    }
    if ((i == 0 && record_limit != 64u) ||
        (i == 1 && record_limit != 16385u)) {
      ++mismatches;
    }
    sink += record_limit;

    int32_t mtu = 0;
    if ((i % 1024) == 0) {
      if (prism_webtransport_clamp_mtu(0, &mtu) != PRISM_ERR_INVALID_ARG ||
          prism_webtransport_clamp_mtu(
              std::numeric_limits<int32_t>::min(), &mtu) !=
              PRISM_ERR_INVALID_ARG ||
          prism_webtransport_clamp_mtu(
              std::numeric_limits<int32_t>::max(), &mtu) != 1 ||
          mtu != 1452) {
        ++mismatches;
      }
      sink += static_cast<uint64_t>(mtu);
    } else {
      if (prism_webtransport_clamp_mtu(1000 + (i % 600), &mtu) != 1) {
        ++mismatches;
      }
      sink += static_cast<uint64_t>(mtu);
    }
  }
  const auto end = std::chrono::steady_clock::now();
  const double elapsed = ElapsedMs(start, end);
  const double per_call_us = (elapsed * 1000.0) / (kIterations * 2.0);

  Check(mismatches == 0, "clamp hot path return codes stay stable");
  Check(elapsed < 10000.0,
        "200k x 2 clamp calls must finish well under 10s");
  std::cout << "LATENCY clamp: " << (kIterations * 2) << " calls in "
            << elapsed << " ms (" << per_call_us << " us/call, sink=" << sink
            << ")\n";
}

void TestParserLatency() {
  constexpr int kIterations = 20000;

  uint64_t sink = 0;
  int mismatches = 0;
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < kIterations; ++i) {
    if (prism_tls_validate_alpn_order("h3,h2,http/1.1") != 1) {
      ++mismatches;
    }
    if (prism_tls_validate_key_share_groups("X25519MLKEM768,x25519") != 1) {
      ++mismatches;
    }
    if (prism_http2_validate_settings_order("1,2,3,4,5,6") != 1) {
      ++mismatches;
    }
    if ((i % 4) == 0) {
      const std::size_t idx =
          static_cast<std::size_t>(i / 4) % kMalformedAlpnCases.size();
      if (prism_tls_validate_alpn_order(kMalformedAlpnCases[idx]) != 0 ||
          prism_http2_validate_settings_order(kMalformedHttp2Cases[idx]) != 0) {
        ++mismatches;
      }
    }
    sink += static_cast<uint64_t>(i);
  }
  const auto end = std::chrono::steady_clock::now();
  const double elapsed = ElapsedMs(start, end);

  Check(mismatches == 0, "parser hot path return codes stay stable");
  Check(elapsed < 10000.0, "parser hot path calls must finish under 10s");
  std::cout << "LATENCY parser: " << (kIterations * 3 + (kIterations / 4) * 2)
            << " calls in " << elapsed << " ms (sink=" << sink << ")\n";
}

void TestFarblingLatency() {
  constexpr int kIterations = 100;
  int mismatches = 0;
  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < kIterations; ++i) {
    const uint64_t seed = 0xABCDEF0123456789ULL ^ static_cast<uint64_t>(i);
    if (prism_canvas_verify_determinism(seed, 64, 64) != 1) {
      ++mismatches;
    }
    if (prism_audio_verify_determinism(seed, 48000) != 1) {
      ++mismatches;
    }
    if (prism_rects_verify_determinism(seed, 640.0, 480.0) != 1) {
      ++mismatches;
    }
  }
  const auto end = std::chrono::steady_clock::now();
  const double elapsed = ElapsedMs(start, end);

  Check(mismatches == 0, "farbling kernels stay deterministic under timing");
  Check(elapsed < 60000.0, "100 farbling rounds must finish under 60s");
  std::cout << "LATENCY farbling: " << kIterations
            << " rounds (canvas+audio+rects) in " << elapsed << " ms\n";
}

void TestMemoryGrowth() {
  constexpr int kIterations = 200000;

  // Warm up /proc/self/status reader and all hot-path PLT entries before
  // sampling rss_before so lazy bindings and stdio buffers do not skew RSS.
  uint64_t warm_sink = 0;
  {
    uint32_t u32 = 0u;
    int32_t i32 = 0;
    prism_tls_clamp_record_size_limit(1024u, &u32);
    warm_sink += u32;
    prism_http3_validate_qpack_table_cap(1024u, &u32);
    warm_sink += u32;
    prism_webtransport_clamp_mtu(1200, &i32);
    warm_sink += static_cast<uint64_t>(i32);
    prism_webgl2_clamp_uniform_vectors(1024u, 4096u, &u32);
    warm_sink += u32;
    prism_webgl2_clamp_max_color_attachments(8u, &u32);
    warm_sink += u32;
    prism_webgl2_clamp_max_uniform_block_size_bytes(32768u, 65536u, &u32);
    warm_sink += u32;
    (void)prism_tls_validate_alpn_order("h3,h2,http/1.1");
    (void)prism_http2_validate_settings_order("1,2,3,4,5,6");
    (void)ReadVmRssKb();
  }

  const long rss_before = ReadVmRssKb();
  if (rss_before < 0) {
    std::cout << "MEMORY RSS check skipped (not Linux)\n";
    return;
  }

  uint64_t sink = warm_sink;
  for (int i = 0; i < kIterations; ++i) {
    uint32_t record_limit = 0;
    const uint32_t raw_record =
        ((i & 1023) == 0) ? 0u
                          : (((i & 1023) == 1)
                                 ? std::numeric_limits<uint32_t>::max()
                                 : static_cast<uint32_t>(i));
    prism_tls_clamp_record_size_limit(raw_record, &record_limit);
    sink += record_limit;

    uint32_t qpack = 0;
    prism_http3_validate_qpack_table_cap(static_cast<uint32_t>(i), &qpack);
    sink += qpack;

    uint32_t webgl_u32 = 0;
    prism_webgl2_clamp_uniform_vectors(static_cast<uint32_t>(i), 4096u,
                                       &webgl_u32);
    sink += webgl_u32;
    prism_webgl2_clamp_max_color_attachments(static_cast<uint32_t>(i & 15),
                                             &webgl_u32);
    sink += webgl_u32;
    prism_webgl2_clamp_max_uniform_block_size_bytes(
        static_cast<uint32_t>(i) * 17u, 65536u, &webgl_u32);
    sink += webgl_u32;

    int32_t mtu = 0;
    if (prism_webtransport_clamp_mtu(1000 + (i % 600), &mtu) == 1) {
      sink += static_cast<uint64_t>(mtu);
    }

    if ((i % 4) == 0) {
      const std::size_t idx =
          static_cast<std::size_t>(i / 4) % kMalformedAlpnCases.size();
      if (prism_tls_validate_alpn_order("h3,h2,http/1.1") != 1 ||
          prism_tls_validate_alpn_order(kMalformedAlpnCases[idx]) != 0 ||
          prism_http2_validate_settings_order("1,2,3,4,5,6") != 1 ||
          prism_http2_validate_settings_order(kMalformedHttp2Cases[idx]) != 0) {
        ++g_failures;
      }
    }
  }

  const long rss_after = ReadVmRssKb();
  const long growth_kb = rss_after - rss_before;
  std::cout << "MEMORY VmRSS: before=" << rss_before
            << " KiB after=" << rss_after << " KiB growth=" << growth_kb
            << " KiB (sink=" << sink << ")\n";
  Check(growth_kb == 0L,
        "allocation-free C-ABI hot path must exhibit 0 KiB VmRSS growth");
}

}  // namespace

int main() {
  TestDeterministicKernelsOnce();
  TestWebGlAndBiometricsBounds();
  TestClampLatency();
  TestParserLatency();
  TestFarblingLatency();
  TestMemoryGrowth();

  if (g_failures != 0) {
    std::cerr << "CPP20_MEMORY_LATENCY_FAIL (" << g_failures
              << " assertion(s))\n";
    return 1;
  }
  std::cout << "CPP20_MEMORY_LATENCY_PASS\n";
  return 0;
}
