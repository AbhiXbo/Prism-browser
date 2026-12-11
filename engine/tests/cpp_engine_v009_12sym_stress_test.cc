// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.0.1-alpha-b09 — 12-Symbol C-ABI Null-Safety & 8-Thread Stress Test

#include "prism_cabi.h"

#include <atomic>
#include <cassert>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

int main() {
  const char* ver = prism_engine_version();
  assert(ver != nullptr && ver[0] != '\0');
  assert(prism_engine_module_count() == 35);

  // Null / invalid arg checks for new b09 symbols
  assert(prism_rects_verify_determinism(42, 0.0, 100.0) < 0);
  assert(prism_rects_verify_determinism(42, 100.0, -5.0) < 0);
  assert(prism_rects_verify_determinism(42, std::numeric_limits<double>::quiet_NaN(), 100.0) < 0);
  assert(prism_webrtc_check_policy(nullptr) < 0);
  assert(prism_webrtc_check_policy("") < 0);

  // Functional checks
  assert(prism_rects_verify_determinism(9001, 320.5, 144.25) == 1);
  assert(prism_webrtc_check_policy("disable_non_proxied_udp") == 1);
  assert(prism_webrtc_check_policy("proxy_only") == 1);
  assert(prism_webrtc_check_policy("default") == 0);
  assert(prism_webrtc_check_policy("real") == 0);

  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < 8; ++t) {
    threads.emplace_back([t, &failures]() {
      for (int i = 0; i < 50; ++i) {
        uint64_t seed = static_cast<uint64_t>(t * 1000 + i + 1);
        if (prism_canvas_verify_determinism(seed, 128, 64) != 1) failures.fetch_add(1);
        if (prism_audio_verify_determinism(seed, 48000) != 1) failures.fetch_add(1);
        if (prism_rects_verify_determinism(seed, 240.0, 80.0) != 1) failures.fetch_add(1);
        if (prism_webrtc_check_policy("disable_non_proxied_udp") != 1) failures.fetch_add(1);
        if (prism_webrtc_check_policy("real") != 0) failures.fetch_add(1);
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(failures.load() == 0);
  std::cout << "CPP20_CABI_V009_12SYM_STRESS_PASS (8 threads x 50 iters = 0 failures)" << std::endl;
  return 0;
}
