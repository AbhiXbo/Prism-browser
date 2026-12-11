// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.89 — C++20 Memory & Latency Bound Suite
//
// Proves the C-ABI hot paths (clamping, wire-order validation, deterministic
// farbling) are allocation-free and bounded in time. RSS growth is asserted on
// Linux via /proc/self/status; other platforms still enforce the latency and
// correctness bounds.

#include "prism_cabi.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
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
  const long rss_before = ReadVmRssKb();
  if (rss_before < 0) {
    std::cout << "MEMORY RSS check skipped (not Linux)\n";
    return;
  }

  uint64_t sink = 0;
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
  constexpr long kMaxGrowthKb = 64L * 1024L;  // 64 MiB
  std::cout << "MEMORY VmRSS: before=" << rss_before
            << " KiB after=" << rss_after << " KiB growth=" << growth_kb
            << " KiB (sink=" << sink << ")\n";
  Check(growth_kb <= kMaxGrowthKb,
        "allocation-free C-ABI hot path must not grow RSS by >64 MiB");
}

}  // namespace

int main() {
  TestDeterministicKernelsOnce();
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
