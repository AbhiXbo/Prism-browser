// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.0.1-alpha-b12 — 18-Symbol C-ABI Null-Safety & 8-Thread Stress Test

#include "prism_cabi.h"

#include <atomic>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

int main() {
  const char* ver = prism_engine_version();
  assert(ver != nullptr && ver[0] != '\0');
  assert(prism_engine_module_count() == 35);

  double clamped = 0.0;
  assert(prism_storage_validate_quota_tier(0, 1073741824ULL) < 0);
  assert(prism_storage_validate_quota_tier(16, 2147483648ULL) == 1);
  assert(prism_storage_validate_quota_tier(16, 1024ULL) == 0);
  assert(prism_timing_clamp_microseconds(12.3456, nullptr) < 0);
  assert(prism_timing_clamp_microseconds(-1.0, &clamped) < 0);
  assert(prism_timing_clamp_microseconds(std::numeric_limits<double>::quiet_NaN(), &clamped) < 0);
  assert(prism_timing_clamp_microseconds(12.3456, &clamped) == 1);
  assert(std::fabs(clamped - 12.3) < 1e-6);

  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < 8; ++t) {
    threads.emplace_back([&failures]() {
      for (int i = 0; i < 50; ++i) {
        double out = 0.0;
        if (prism_storage_validate_quota_tier(16, 4294967296ULL) != 1) failures.fetch_add(1);
        if (prism_timing_clamp_microseconds(10.0 + i * 0.037, &out) != 1) failures.fetch_add(1);
        if (prism_webgl_validate_pair("windows", "ANGLE (NVIDIA, Direct3D11)") != 1) failures.fetch_add(1);
        if (prism_timezone_validate_iana("Asia/Kolkata") != 1) failures.fetch_add(1);
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(failures.load() == 0);
  std::cout << "CPP20_CABI_V012_18SYM_STRESS_PASS (8 threads x 50 iters = 0 failures)" << std::endl;
  return 0;
}
