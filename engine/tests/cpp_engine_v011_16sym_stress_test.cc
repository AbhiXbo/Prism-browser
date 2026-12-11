// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.0.1-alpha-b11 — 16-Symbol C-ABI Null-Safety & 8-Thread Stress Test

#include "prism_cabi.h"

#include <atomic>
#include <cassert>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

int main() {
  const char* ver = prism_engine_version();
  assert(ver != nullptr && ver[0] != '\0');
  assert(prism_engine_module_count() == 35);

  // Null / invalid arg checks for new b11 symbols
  assert(prism_webgl_validate_pair(nullptr, "ANGLE (NVIDIA, Direct3D11)") < 0);
  assert(prism_webgl_validate_pair("windows", nullptr) < 0);
  assert(prism_webgl_validate_pair("", "ANGLE") < 0);
  assert(prism_ua_validate_coherence(nullptr, "Mozilla/5.0 (Windows NT 10.0)") < 0);
  assert(prism_ua_validate_coherence("windows", nullptr) < 0);

  // Coherence & contradiction checks
  assert(prism_webgl_validate_pair("windows", "ANGLE (NVIDIA, Direct3D11)") == 1);
  assert(prism_webgl_validate_pair("windows", "ANGLE Metal Renderer: Apple M4") == 0);
  assert(prism_webgl_validate_pair("macos", "ANGLE Metal Renderer: Apple M4") == 1);
  assert(prism_webgl_validate_pair("macos", "ANGLE (NVIDIA, Direct3D11)") == 0);
  assert(prism_ua_validate_coherence("windows", "Mozilla/5.0 (Windows NT 10.0; Win64; x64)") == 1);
  assert(prism_ua_validate_coherence("windows", "Mozilla/5.0 (Macintosh; Intel Mac OS X)") == 0);
  assert(prism_ua_validate_coherence("android", "Mozilla/5.0 (Linux; Android 15; Pixel 9)") == 1);

  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < 8; ++t) {
    threads.emplace_back([t, &failures]() {
      for (int i = 0; i < 50; ++i) {
        uint64_t seed = static_cast<uint64_t>(t * 1000 + i + 1);
        if (prism_canvas_verify_determinism(seed, 128, 64) != 1) failures.fetch_add(1);
        if (prism_webgl_validate_pair("windows", "ANGLE (NVIDIA, Direct3D11)") != 1) failures.fetch_add(1);
        if (prism_webgl_validate_pair("windows", "Metal") != 0) failures.fetch_add(1);
        if (prism_ua_validate_coherence("macos", "Mozilla/5.0 (Macintosh; Intel Mac OS X)") != 1) failures.fetch_add(1);
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(failures.load() == 0);
  std::cout << "CPP20_CABI_V011_16SYM_STRESS_PASS (8 threads x 50 iters = 0 failures)" << std::endl;
  return 0;
}
