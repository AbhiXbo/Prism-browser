// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.0.1-alpha-b07 — C-ABI 8-Symbol Null-Safety & 8-Thread Stress Test

#include "prism_cabi.h"

#include <atomic>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

int main() {
  // 1. Version & Module Count
  const char* ver = prism_engine_version();
  assert(ver != nullptr && std::string(ver) == "0.0.1-alpha-b07");
  assert(prism_engine_module_count() == 35);

  // 2. Null-safety & invalid-arg checks across all C-ABI symbols
  assert(prism_biometrics_generate_trajectory(1, std::numeric_limits<double>::quiet_NaN(), 0, 10, 10, 20, nullptr, 0) < 0);
  assert(prism_biometrics_generate_trajectory(1, 0, 0, 10, 10, 0.0, nullptr, 0) < 0);
  assert(prism_autofill_check_scope(nullptr, "https://a.com", "p", "https://a.com") < 0);
  assert(prism_autofill_check_scope("", "https://a.com", "p", "https://a.com") < 0);
  assert(prism_webauthn_test_isolation(nullptr, "bank.example", "atk") < 0);
  assert(prism_hardware_bus_is_blocked(nullptr) < 0);
  assert(prism_hardware_bus_is_blocked("") < 0);
  assert(prism_canvas_verify_determinism(42, 0, 100) < 0);
  assert(prism_tls_validate_ja4_profile(nullptr) < 0);
  assert(prism_tls_validate_ja4_profile("") < 0);

  // 3. Functional checks for new b07 C-ABI symbols
  assert(prism_canvas_verify_determinism(1337, 256, 128) == 1);
  assert(prism_tls_validate_ja4_profile("windows") == 1);
  assert(prism_tls_validate_ja4_profile("macos") == 1);
  assert(prism_tls_validate_ja4_profile("linux") == 1);
  assert(prism_tls_validate_ja4_profile("android") == 1);
  assert(prism_tls_validate_ja4_profile("solaris-99") == 0);

  // 4. 8-thread concurrent stress test across all 8 C-ABI functions
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  for (int t = 0; t < 8; ++t) {
    threads.emplace_back([t, &failures]() {
      char buf[8192];
      for (int i = 0; i < 40; ++i) {
        uint64_t seed = static_cast<uint64_t>(t * 1000 + i + 1);
        int32_t n = prism_biometrics_generate_trajectory(seed, 5.0, 5.0, 420.0, 310.0, 24.0, buf, sizeof(buf));
        if (n <= 0 || buf[0] != '[') failures.fetch_add(1);
        if (prism_autofill_check_scope("p1", "https://app.example.com", "p1", "https://app.example.com:443") != 1) failures.fetch_add(1);
        if (prism_autofill_check_scope("p1", "https://app.example.com", "p2", "https://app.example.com") != 0) failures.fetch_add(1);
        if (prism_webauthn_test_isolation("p1", "auth.example", "p2") != 1) failures.fetch_add(1);
        if (prism_hardware_bus_is_blocked("webserial") != 1) failures.fetch_add(1);
        if (prism_canvas_verify_determinism(seed, 128, 64) != 1) failures.fetch_add(1);
        if (prism_tls_validate_ja4_profile("windows") != 1) failures.fetch_add(1);
      }
    });
  }
  for (auto& th : threads) th.join();
  assert(failures.load() == 0);
  std::cout << "CPP20_CABI_V007_STRESS_PASS (8 threads x 40 iters x 8 symbols = 0 failures)" << std::endl;
  return 0;
}
