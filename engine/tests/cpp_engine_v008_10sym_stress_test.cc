// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.0.1-alpha-b08 — 10-Symbol C-ABI Null-Safety & 8-Thread Stress Test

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

  // Null / invalid arg checks for new b08 symbols
  assert(prism_audio_verify_determinism(101, 0) < 0);
  assert(prism_audio_verify_determinism(101, -48000) < 0);
  assert(prism_fonts_verify_os_allowlist(nullptr, "Arial") < 0);
  assert(prism_fonts_verify_os_allowlist("windows", nullptr) < 0);
  assert(prism_fonts_verify_os_allowlist("", "Arial") < 0);

  // Functional checks
  assert(prism_audio_verify_determinism(777, 48000) == 1);
  assert(prism_fonts_verify_os_allowlist("windows", "Segoe UI") == 1);
  assert(prism_fonts_verify_os_allowlist("windows", "San Francisco") == 0);
  assert(prism_fonts_verify_os_allowlist("macos", "Helvetica Neue") == 1);
  assert(prism_fonts_verify_os_allowlist("linux", "DejaVu Sans") == 1);

  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < 8; ++t) {
    threads.emplace_back([t, &failures]() {
      for (int i = 0; i < 50; ++i) {
        uint64_t seed = static_cast<uint64_t>(t * 1000 + i + 1);
        if (prism_canvas_verify_determinism(seed, 128, 64) != 1) failures.fetch_add(1);
        if (prism_tls_validate_ja4_profile("windows") != 1) failures.fetch_add(1);
        if (prism_audio_verify_determinism(seed, 48000) != 1) failures.fetch_add(1);
        if (prism_fonts_verify_os_allowlist("windows", "Segoe UI") != 1) failures.fetch_add(1);
        if (prism_fonts_verify_os_allowlist("windows", "San Francisco") != 0) failures.fetch_add(1);
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(failures.load() == 0);
  std::cout << "CPP20_CABI_V008_10SYM_STRESS_PASS (8 threads x 50 iters = 0 failures)" << std::endl;
  return 0;
}
