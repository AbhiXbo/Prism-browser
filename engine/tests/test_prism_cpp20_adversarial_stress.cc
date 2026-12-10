// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.88 — C++20 C-ABI Adversarial Stress Suite
//
// Hammers the libprism_engine C-ABI from 8 concurrent threads x 1500 iterations
// each with boundary values, invalid pointers and seed-divergent farbling. The
// overlay must be thread-safe (no shared mutable state), null-safe, and
// deterministic under contention.

#include "prism_cabi.h"

#include <atomic>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr int kThreads = 8;
constexpr int kIterations = 1500;

void Fail(std::atomic<int>& failures) {
  failures.fetch_add(1, std::memory_order_relaxed);
}

void RunWorker(int thread_index, std::atomic<int>& failures) {
  const uint64_t base_seed =
      0x9E3779B97F4A7C15ULL * static_cast<uint64_t>(thread_index + 1);

  for (int i = 0; i < kIterations; ++i) {
    const uint64_t seed = base_seed ^ (static_cast<uint64_t>(i) * 0x100000001B3ULL);

    // ---- Null safety under concurrency -----------------------------------
    if (prism_timing_clamp_microseconds(1.0, nullptr) != PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_webtransport_clamp_mtu(1200, nullptr) != PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_tls_validate_alpn_order(nullptr) != PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_ua_clamp_hardware_concurrency(4, nullptr) !=
        PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }

    // ---- Integer boundary clamps -----------------------------------------
    {
      int32_t mtu = 0;
      if (prism_webtransport_clamp_mtu(1000, &mtu) != 1 || mtu != 1200) {
        Fail(failures);
      }
      if (prism_webtransport_clamp_mtu(
              std::numeric_limits<int32_t>::max(), &mtu) != 1 ||
          mtu != 1452) {
        Fail(failures);
      }
    }
    {
      uint32_t record_limit = 0;
      if (prism_tls_clamp_record_size_limit(0, &record_limit) != PRISM_OK ||
          record_limit != 64u) {
        Fail(failures);
      }
      if (prism_tls_clamp_record_size_limit(
              std::numeric_limits<uint32_t>::max(), &record_limit) !=
              PRISM_OK ||
          record_limit != 16385u) {
        Fail(failures);
      }
    }
    {
      int32_t datagram = 0;
      if (prism_quic_clamp_datagram_frame_size(
              std::numeric_limits<int32_t>::max(), &datagram) != PRISM_OK ||
          datagram != 1200) {
        Fail(failures);
      }
    }
    {
      uint32_t vectors = 0;
      if (prism_webgl2_clamp_uniform_vectors(
              std::numeric_limits<uint32_t>::max(), 4096u, &vectors) !=
              PRISM_OK ||
          vectors != 4096u) {
        Fail(failures);
      }
    }
    {
      uint32_t qpack = 0;
      if (prism_http3_validate_qpack_table_cap(
              std::numeric_limits<uint32_t>::max(), &qpack) != PRISM_OK ||
          qpack != 16384u) {
        Fail(failures);
      }
    }

    // ---- Wire-order parsers (valid + invalid) ---------------------------
    if ((i % 2) == 0) {
      if (prism_tls_validate_alpn_order("h3,h2,http/1.1") != 1) {
        Fail(failures);
      }
      if (prism_tls_validate_key_share_groups("X25519MLKEM768,x25519") != 1) {
        Fail(failures);
      }
      if (prism_quic_validate_transport_params_order(
              "initial_max_data,max_idle_timeout") != 1) {
        Fail(failures);
      }
    } else {
      if (prism_tls_validate_alpn_order("h2,h3") != 0) {
        Fail(failures);
      }
      if (prism_tls_validate_key_share_groups("x25519,x25519") != 0) {
        Fail(failures);
      }
      if (prism_quic_validate_transport_params_order(
              "bogus_param") != 0) {
        Fail(failures);
      }
    }

    // ---- OS-coherence validators ----------------------------------------
    if ((i % 3) == 0) {
      if (prism_webgl_validate_pair("windows",
                                    "ANGLE (NVIDIA, Direct3D11)") != 1) {
        Fail(failures);
      }
      if (prism_timezone_validate_iana("Asia/Kolkata") != 1) {
        Fail(failures);
      }
      if (prism_webrtc_check_policy("disable_non_proxied_udp") != 1) {
        Fail(failures);
      }
    }

    // ---- Seed-divergent determinism kernels -----------------------------
    if ((i % 32) == 0) {
      if (prism_canvas_verify_determinism(seed, 64, 64) != 1) {
        Fail(failures);
      }
      if (prism_canvas_verify_determinism(seed, 0, 64) !=
          PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
    }
    if ((i % 16) == 0) {
      if (prism_audio_verify_determinism(seed, 48000) != 1) {
        Fail(failures);
      }
    }
    if ((i % 8) == 0) {
      if (prism_rects_verify_determinism(seed, 640.0, 480.0) != 1) {
        Fail(failures);
      }
    }

    // ---- Concurrent trajectory generation -------------------------------
    if ((i % 64) == 0) {
      char json[8192];
      const int32_t len = prism_biometrics_generate_trajectory(
          seed, 0.0, 0.0, 320.0, 240.0, 96.0, json, sizeof(json));
      if (len <= 0) {
        Fail(failures);
      }
      // Re-running the same seed on the same thread must reproduce bytes.
      char json2[8192];
      const int32_t len2 = prism_biometrics_generate_trajectory(
          seed, 0.0, 0.0, 320.0, 240.0, 96.0, json2, sizeof(json2));
      if (len != len2) {
        Fail(failures);
      } else if (len > 0 &&
                 std::string(json, static_cast<std::size_t>(len)) !=
                     std::string(json2, static_cast<std::size_t>(len2))) {
        Fail(failures);
      }
    }
  }
}

}  // namespace

int main() {
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back(RunWorker, t, std::ref(failures));
  }
  for (auto& thread : threads) {
    thread.join();
  }

  if (failures.load(std::memory_order_relaxed) != 0) {
    std::cerr << "CPP20_ADVERSARIAL_STRESS_FAIL (" << failures.load()
              << " failure(s))\n";
    return 1;
  }
  std::cout << "CPP20_ADVERSARIAL_STRESS_PASS (" << kThreads << " threads x "
            << kIterations << " iterations = " << (kThreads * kIterations)
            << " checks, 0 failures)\n";
  return 0;
}
