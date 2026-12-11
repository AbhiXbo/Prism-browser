// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.89 — C++20 C-ABI Adversarial Stress Suite
//
// Hammers the libprism_engine C-ABI from 8 concurrent threads x 1500 iterations
// each with boundary values, malformed wire-order strings, invalid pointers,
// and seed-divergent plus cross-thread shared determinism checks. The overlay
// must be thread-safe (no shared mutable state), null-safe, and deterministic
// under contention.

#include "prism_cabi.h"
#if __has_include("prism/webgl/prism_webgl_limits.h")
#include "prism/webgl/prism_webgl_limits.h"
#else
#include "../src_overlay/prism/webgl/prism_webgl_limits.h"
#endif

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

constexpr int kThreads = 8;
constexpr int kIterations = 1500;
constexpr uint64_t kSharedDeterminismSeed = 0x505249534D414456ULL;
constexpr std::array<uint64_t, 4> kCrossRealmSeeds = {
    0x505249534D414456ULL,  // MainWindow realm
    0x505249534D574F52ULL,  // DedicatedWorker realm
    0x505249534D534852ULL,  // SharedWorker realm
    0x505249534D535643ULL,  // ServiceWorker realm
};

constexpr std::array<const char*, 12> kMalformedAlpnCases = {
    ",",         ",,",         "h3,",         ",h3",
    "h3,,h2",    "   ",        "h3,h3",       "http/1.1,h2",
    "h2,h3",     "h4,h3",      "H3,H2",       "h3;h2",
};

constexpr std::array<const char*, 12> kMalformedHttp2Cases = {
    "0,1,2",     "1,2,7",      "1,1,2",       "6,5,4",
    "1,3,2",     ",",          "1,",          ",1",
    "1,,2",      "   ",        "10,20",       "a,b",
};

void Fail(std::atomic<int>& failures) {
  failures.fetch_add(1, std::memory_order_relaxed);
}

bool HasWebGlDiagnosticCode(const prism::webgl::CoherenceResult& res,
                            const char* code) {
  for (const auto& d : res.diagnostics) {
    if (d.code == code) {
      return true;
    }
  }
  return false;
}

void RunWorker(
    int thread_index,
    const std::array<std::string, kCrossRealmSeeds.size()>& expected_realms,
    const std::string& oversized_4097,
    const std::string& exact_4096,
    std::atomic<int>& start_barrier,
    std::atomic<int>& failures) {
  start_barrier.fetch_add(1, std::memory_order_acq_rel);
  while (start_barrier.load(std::memory_order_acquire) < kThreads) {
    std::this_thread::yield();
  }

  const uint64_t base_seed =
      0x9E3779B97F4A7C15ULL * static_cast<uint64_t>(thread_index + 1);
  const float kNanF = std::numeric_limits<float>::quiet_NaN();
  const float kInfF = std::numeric_limits<float>::infinity();
  const std::array<std::array<float, 2>, 8> kInvalidAliasedRanges = {{
      {kNanF, 1.0f},
      {1.0f, kNanF},
      {kInfF, kInfF},
      {1.0f, kInfF},
      {-kInfF, 1.0f},
      {2.0f, 1.0f},
      {0.0f, 1.0f},
      {-1.0f, 1.0f},
  }};
  const auto base_webgl = prism::webgl::SynthesizeWebGlProfile(
      prism::webgl::TargetOs::kWindows,
      prism::webgl::GpuPreset::kNvidiaRtx4070);
  if (!base_webgl.has_value()) {
    Fail(failures);
    return;
  }

  for (int i = 0; i < kIterations; ++i) {
    const uint64_t seed =
        base_seed ^ (static_cast<uint64_t>(i) * 0x100000001B3ULL);

    // ---- Null & empty-string safety under concurrency --------------------
    if (prism_timing_clamp_microseconds(1.0, nullptr) !=
        PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_webtransport_clamp_mtu(1200, nullptr) != PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_tls_clamp_record_size_limit(128u, nullptr) !=
        PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_quic_clamp_datagram_frame_size(512, nullptr) !=
        PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_tls_validate_alpn_order(nullptr) != PRISM_ERR_INVALID_ARG ||
        prism_tls_validate_alpn_order("") != PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_http2_validate_settings_order(nullptr) != PRISM_ERR_INVALID_ARG ||
        prism_http2_validate_settings_order("") != PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_tls_validate_key_share_groups(nullptr) != PRISM_ERR_INVALID_ARG ||
        prism_quic_validate_transport_params_order(nullptr) !=
            PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }
    if (prism_ua_clamp_hardware_concurrency(4, nullptr) !=
        PRISM_ERR_INVALID_ARG) {
      Fail(failures);
    }

    // ---- Zero, negative, and extreme MTU / record / datagram clamps ------
    {
      int32_t mtu = -1;
      if (prism_webtransport_clamp_mtu(0, &mtu) != PRISM_ERR_INVALID_ARG ||
          prism_webtransport_clamp_mtu(-1, &mtu) != PRISM_ERR_INVALID_ARG ||
          prism_webtransport_clamp_mtu(
              std::numeric_limits<int32_t>::min(), &mtu) !=
              PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
      if (prism_webtransport_clamp_mtu(1, &mtu) != 1 || mtu != 1200) {
        Fail(failures);
      }
      if (prism_webtransport_clamp_mtu(1000, &mtu) != 1 || mtu != 1200) {
        Fail(failures);
      }
      if (prism_webtransport_clamp_mtu(1200, &mtu) != 1 || mtu != 1200) {
        Fail(failures);
      }
      if (prism_webtransport_clamp_mtu(1452, &mtu) != 1 || mtu != 1452) {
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
      if (prism_tls_clamp_record_size_limit(0u, &record_limit) != PRISM_OK ||
          record_limit != 64u) {
        Fail(failures);
      }
      if (prism_tls_clamp_record_size_limit(63u, &record_limit) != PRISM_OK ||
          record_limit != 64u) {
        Fail(failures);
      }
      if (prism_tls_clamp_record_size_limit(16385u, &record_limit) !=
              PRISM_OK ||
          record_limit != 16385u) {
        Fail(failures);
      }
      if (prism_tls_clamp_record_size_limit(16386u, &record_limit) !=
              PRISM_OK ||
          record_limit != 16385u) {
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
      int32_t datagram = -1;
      if (prism_quic_clamp_datagram_frame_size(-1, &datagram) !=
              PRISM_ERR_INVALID_ARG ||
          prism_quic_clamp_datagram_frame_size(
              std::numeric_limits<int32_t>::min(), &datagram) !=
              PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
      if (prism_quic_clamp_datagram_frame_size(0, &datagram) != PRISM_OK ||
          datagram != 0) {
        Fail(failures);
      }
      if (prism_quic_clamp_datagram_frame_size(
              std::numeric_limits<int32_t>::max(), &datagram) != PRISM_OK ||
          datagram != 1200) {
        Fail(failures);
      }
    }
    {
      uint32_t vectors = 0;
      if (prism_webgl2_clamp_uniform_vectors(0u, 4096u, &vectors) != PRISM_OK ||
          vectors != 256u) {
        Fail(failures);
      }
      if (prism_webgl2_clamp_uniform_vectors(
              std::numeric_limits<uint32_t>::max(), 4096u, &vectors) !=
              PRISM_OK ||
          vectors != 4096u) {
        Fail(failures);
      }
    }
    {
      uint32_t qpack = 0;
      if (prism_http3_validate_qpack_table_cap(0u, &qpack) != PRISM_OK ||
          qpack != 0u) {
        Fail(failures);
      }
      if (prism_http3_validate_qpack_table_cap(1u, &qpack) != PRISM_OK ||
          qpack != 4096u) {
        Fail(failures);
      }
      if (prism_http3_validate_qpack_table_cap(
              std::numeric_limits<uint32_t>::max(), &qpack) != PRISM_OK ||
          qpack != 16384u) {
        Fail(failures);
      }
    }

    // ---- Wire-order parsers (valid + adversarial malformed inputs) -------
    const std::size_t alpn_idx =
        static_cast<std::size_t>(i + thread_index) % kMalformedAlpnCases.size();
    const std::size_t h2_idx =
        static_cast<std::size_t>(i + thread_index) % kMalformedHttp2Cases.size();
    if (prism_tls_validate_alpn_order(kMalformedAlpnCases[alpn_idx]) != 0) {
      Fail(failures);
    }
    if (prism_http2_validate_settings_order(kMalformedHttp2Cases[h2_idx]) !=
        0) {
      Fail(failures);
    }

    if ((i % 2) == 0) {
      if (prism_tls_validate_alpn_order("h3,h2,http/1.1") != 1 ||
          prism_tls_validate_alpn_order(" h3 , h2 , http/1.1 ") != 1) {
        Fail(failures);
      }
      if (prism_http2_validate_settings_order("1,2,3,4,5,6") != 1 ||
          prism_http2_validate_settings_order(" 1 , 3 , 6 ") != 1) {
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
      if (prism_quic_validate_transport_params_order("bogus_param") != 0) {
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

    // ---- Seed-divergent & boundary determinism kernels ------------------
    if ((i % 32) == 0) {
      if (prism_canvas_verify_determinism(seed, 64, 64) != 1 ||
          prism_canvas_verify_determinism(kSharedDeterminismSeed, 32, 32) !=
              1) {
        Fail(failures);
      }
      if (prism_canvas_verify_determinism(seed, 0, 64) !=
              PRISM_ERR_INVALID_ARG ||
          prism_canvas_verify_determinism(seed, 4097, 64) !=
              PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
    }
    if ((i % 16) == 0) {
      if (prism_audio_verify_determinism(seed, 48000) != 1 ||
          prism_audio_verify_determinism(kSharedDeterminismSeed, 44100) != 1 ||
          prism_audio_verify_determinism(seed, 0) != PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
    }
    if ((i % 8) == 0) {
      if (prism_rects_verify_determinism(seed, 640.0, 480.0) != 1 ||
          prism_rects_verify_determinism(kSharedDeterminismSeed, 320.0,
                                         240.0) != 1 ||
          prism_rects_verify_determinism(seed, 0.0, 480.0) !=
              PRISM_ERR_INVALID_ARG ||
          prism_rects_verify_determinism(
              seed, std::numeric_limits<double>::quiet_NaN(), 480.0) !=
              PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
    }

    // ---- Concurrent trajectory generation & cross-thread determinism ----
    if ((i % 64) == 0) {
      char tiny[8];
      if (prism_biometrics_generate_trajectory(
              seed, 0.0, 0.0, 320.0, 240.0, 96.0, tiny, sizeof(tiny)) !=
          PRISM_ERR_BUFFER_TOO_SMALL) {
        Fail(failures);
      }
      if (prism_biometrics_generate_trajectory(
              seed, 0.0, 0.0, 320.0, 240.0, 0.0, tiny, sizeof(tiny)) !=
          PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }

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

      // Zero-length buffer handling under concurrency:
      // (non_null, 0) must return PRISM_ERR_BUFFER_TOO_SMALL without mutating
      // the sentinel; (nullptr, 0) must match expected_realms[0].size() + 1;
      // (nullptr, 1) must return PRISM_ERR_INVALID_ARG.
      char sentinel = 'Q';
      if (prism_biometrics_generate_trajectory(
              seed, 0.0, 0.0, 320.0, 240.0, 96.0, &sentinel, 0u) !=
              PRISM_ERR_BUFFER_TOO_SMALL ||
          sentinel != 'Q') {
        Fail(failures);
      }
      if (prism_biometrics_generate_trajectory(
              seed, 0.0, 0.0, 320.0, 240.0, 96.0, nullptr, 1u) !=
          PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
      const int32_t queried_needed = prism_biometrics_generate_trajectory(
          kCrossRealmSeeds[0], 0.0, 0.0, 320.0, 240.0, 96.0, nullptr, 0u);
      if (queried_needed !=
          static_cast<int32_t>(expected_realms[0].size() + 1u)) {
        Fail(failures);
      }

      // Multi-threaded cross-realm determinism: every thread must reproduce
      // the exact byte-for-byte reference trajectory for every realm seed.
      const std::size_t realm_idx =
          static_cast<std::size_t>(thread_index + (i / 64)) %
          kCrossRealmSeeds.size();
      char shared_json[8192];
      const int32_t shared_len = prism_biometrics_generate_trajectory(
          kCrossRealmSeeds[realm_idx], 0.0, 0.0, 320.0, 240.0, 96.0,
          shared_json, sizeof(shared_json));
      if (shared_len <= 0 ||
          std::string_view(shared_json, static_cast<std::size_t>(shared_len)) !=
              expected_realms[realm_idx]) {
        Fail(failures);
      }
    }

    // ---- C-ABI oversized (>4096 byte) string rejection under contention --
    if ((i % 16) == 0) {
      const char* over = oversized_4097.c_str();
      if (prism_tls_validate_alpn_order(over) != PRISM_ERR_INVALID_ARG ||
          prism_http2_validate_settings_order(over) != PRISM_ERR_INVALID_ARG ||
          prism_tls_validate_key_share_groups(over) != PRISM_ERR_INVALID_ARG ||
          prism_tls_validate_sigalgs_order(over) != PRISM_ERR_INVALID_ARG ||
          prism_tls_validate_cert_compression_algs(over) !=
              PRISM_ERR_INVALID_ARG ||
          prism_quic_validate_transport_params_order(over) !=
              PRISM_ERR_INVALID_ARG ||
          prism_webgl_validate_pair("windows", over) != PRISM_ERR_INVALID_ARG ||
          prism_ua_validate_coherence("windows", over) !=
              PRISM_ERR_INVALID_ARG ||
          prism_timezone_validate_iana(over) != PRISM_ERR_INVALID_ARG ||
          prism_hardware_bus_is_blocked(over) != PRISM_ERR_INVALID_ARG ||
          prism_autofill_check_scope(over, "https://a.example", "prof-a",
                                     "https://a.example") !=
              PRISM_ERR_INVALID_ARG ||
          prism_webauthn_test_isolation("prof-a", over, "prof-b") !=
              PRISM_ERR_INVALID_ARG) {
        Fail(failures);
      }
      if (prism_hardware_bus_is_blocked(exact_4096.c_str()) != 1 ||
          prism_tls_validate_alpn_order(exact_4096.c_str()) != 0) {
        Fail(failures);
      }
    }

    // ---- WebGL aliased range NaN/Inf/inverted bounds rejection -----------
    if ((i % 32) == 0) {
      const std::size_t range_idx =
          static_cast<std::size_t>(thread_index + (i / 32)) %
          kInvalidAliasedRanges.size();
      auto bad_line = *base_webgl;
      bad_line.limits.aliased_line_width_range =
          kInvalidAliasedRanges[range_idx];
      const auto line_res = prism::webgl::VerifyWebGlCoherence(
          prism::webgl::TargetOs::kWindows, bad_line);
      if (line_res.ok ||
          !HasWebGlDiagnosticCode(line_res, "INVALID_WEBGL_ALIASED_RANGE")) {
        Fail(failures);
      }

      auto bad_point = *base_webgl;
      bad_point.limits.aliased_point_size_range =
          kInvalidAliasedRanges[range_idx];
      const auto point_res = prism::webgl::VerifyWebGlCoherence(
          prism::webgl::TargetOs::kWindows, bad_point);
      if (point_res.ok ||
          !HasWebGlDiagnosticCode(point_res, "INVALID_WEBGL_ALIASED_RANGE")) {
        Fail(failures);
      }
    }
  }
}

}  // namespace

int main() {
  std::array<std::string, kCrossRealmSeeds.size()> expected_realms;
  char ref_buf[8192];
  for (std::size_t r = 0; r < kCrossRealmSeeds.size(); ++r) {
    const int32_t ref_len = prism_biometrics_generate_trajectory(
        kCrossRealmSeeds[r], 0.0, 0.0, 320.0, 240.0, 96.0, ref_buf,
        sizeof(ref_buf));
    if (ref_len <= 0) {
      std::cerr
          << "CPP20_ADVERSARIAL_STRESS_FAIL (reference trajectory failed)\n";
      return 1;
    }
    expected_realms[r].assign(ref_buf, static_cast<std::size_t>(ref_len));
  }
  for (std::size_t a = 0; a < expected_realms.size(); ++a) {
    for (std::size_t b = a + 1; b < expected_realms.size(); ++b) {
      if (expected_realms[a] == expected_realms[b]) {
        std::cerr << "CPP20_ADVERSARIAL_STRESS_FAIL (cross-realm collision)\n";
        return 1;
      }
    }
  }

  const std::string oversized_4097(4097u, 'a');
  const std::string exact_4096(4096u, 'x');

  std::atomic<int> start_barrier{0};
  std::atomic<int> failures{0};
  std::vector<std::thread> threads;
  threads.reserve(kThreads);
  for (int t = 0; t < kThreads; ++t) {
    threads.emplace_back(RunWorker, t, std::cref(expected_realms),
                         std::cref(oversized_4097), std::cref(exact_4096),
                         std::ref(start_barrier), std::ref(failures));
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
