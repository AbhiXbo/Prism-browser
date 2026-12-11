// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_CURSOR_BIOMETRICS_PRISM_CURSOR_BIOMETRICS_H_
#define PRISM_CURSOR_BIOMETRICS_PRISM_CURSOR_BIOMETRICS_H_

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace prism::cursor_biometrics {

// Portable 128-bit unsigned integer (ISO C++20 compliant; avoids compiler
// extensions such as __uint128_t under -Wpedantic -Werror).
struct UInt128 {
  std::uint64_t hi = 0;
  std::uint64_t lo = 0;

  constexpr bool operator==(const UInt128&) const noexcept = default;
};

// (1) Deterministic PCG64 (PCG-XSL-RR-128/64) PRNG with Box-Muller Gaussian
// sampler, seeded per browser session.
class SessionRng {
 public:
  explicit SessionRng(std::uint64_t session_seed,
                      std::uint64_t stream_id = 0x9E3779B97F4A7C15ULL) noexcept;

  void Seed(std::uint64_t session_seed,
            std::uint64_t stream_id = 0x9E3779B97F4A7C15ULL) noexcept;

  [[nodiscard]] std::uint64_t NextU64() noexcept;
  [[nodiscard]] double NextDouble() noexcept;
  [[nodiscard]] double Uniform(double min_val, double max_val) noexcept;
  [[nodiscard]] double NextGaussian(double mean = 0.0,
                                    double stddev = 1.0) noexcept;
  [[nodiscard]] double ClampedGaussian(double mean, double stddev,
                                       double min_val, double max_val) noexcept;
  [[nodiscard]] bool Bernoulli(double p) noexcept;

 private:
  void Step() noexcept;
  [[nodiscard]] static UInt128 Add128(UInt128 a, UInt128 b) noexcept;
  [[nodiscard]] static UInt128 Mul128(UInt128 a, UInt128 b) noexcept;
  [[nodiscard]] static std::uint64_t SplitMix64(std::uint64_t& x) noexcept;

  UInt128 state_{0, 0};
  UInt128 inc_{0, 1};
  bool has_spare_gaussian_ = false;
  double spare_gaussian_ = 0.0;
};

// (2) Fitts-law humanized cubic Bezier cursor trajectory types & generator.
struct Point2D {
  double x = 0.0;
  double y = 0.0;
};

struct CursorSample {
  double x = 0.0;
  double y = 0.0;
  double timestamp_ms = 0.0;
  double velocity_px_per_s = 0.0;
};

struct TrajectoryConfig {
  double fitts_a_ms = 55.0;
  double fitts_b_ms = 145.0;
  double default_target_width_px = 24.0;
  double min_duration_ms = 45.0;
  double max_duration_ms = 1600.0;
  double duration_jitter_ratio = 0.08;

  double sample_rate_hz = 120.0;
  double sample_jitter_ratio = 0.06;

  double curvature_scale = 0.16;

  double overshoot_probability = 0.35;
  double overshoot_min_distance_px = 60.0;
  double overshoot_fraction_mean = 0.045;
  double overshoot_fraction_stddev = 0.015;
  double overshoot_max_px = 28.0;

  double tremor_amplitude_px = 0.45;
  double tremor_freq_hz = 10.5;
};

class CursorTrajectoryGenerator {
 public:
  explicit CursorTrajectoryGenerator(const TrajectoryConfig& config = {}) noexcept;

  [[nodiscard]] double EstimateFittsDurationMs(double distance_px,
                                               double target_width_px) const noexcept;
  [[nodiscard]] static double MinimumJerk(double tau) noexcept;
  [[nodiscard]] static Point2D EvalCubicBezier(Point2D p0, Point2D p1,
                                               Point2D p2, Point2D p3,
                                               double u) noexcept;
  [[nodiscard]] std::vector<CursorSample> Generate(
      Point2D start, Point2D end, SessionRng& rng, double start_time_ms = 0.0,
      double target_width_px = 0.0) const;

  [[nodiscard]] const TrajectoryConfig& config() const noexcept { return config_; }

 private:
  TrajectoryConfig config_;
};

// (3) Humanized keystroke inter-key / dwell timing generator with digraph cadence.
struct KeystrokeEvent {
  char key = '\0';
  double key_down_ms = 0.0;
  double key_up_ms = 0.0;
  double dwell_ms = 0.0;
  double flight_ms = 0.0;
};

struct KeystrokeConfig {
  double base_iki_ms = 115.0;
  double iki_stddev_ms = 24.0;
  double min_iki_ms = 28.0;
  double max_iki_ms = 650.0;

  double base_dwell_ms = 82.0;
  double dwell_stddev_ms = 16.0;
  double min_dwell_ms = 24.0;
  double max_dwell_ms = 240.0;

  double common_digraph_factor = 0.74;
  double hand_alternation_factor = 0.88;
  double same_finger_factor = 1.28;
  double double_letter_factor = 0.84;
  double min_same_finger_release_gap_ms = 14.0;

  double word_boundary_pause_ms = 42.0;
  double punctuation_pause_ms = 55.0;
  double shift_modifier_penalty_ms = 24.0;
  double fatigue_drift_per_char_ms = 0.06;

  double hesitation_probability = 0.035;
  double hesitation_mean_ms = 140.0;
  double hesitation_stddev_ms = 45.0;
};

class KeystrokeCadenceGenerator {
 public:
  explicit KeystrokeCadenceGenerator(const KeystrokeConfig& config = {}) noexcept;

  [[nodiscard]] std::vector<KeystrokeEvent> GenerateSequence(
      std::string_view text, SessionRng& rng, double start_time_ms = 0.0) const;
  [[nodiscard]] double DigraphMultiplier(char prev, char curr) const noexcept;
  [[nodiscard]] const KeystrokeConfig& config() const noexcept { return config_; }

 private:
  KeystrokeConfig config_;
};

// (4) High-DPI pointer lock delta coarsening (0.5px quantization with finite bounds).
inline constexpr double kPointerLockDeltaStepPx = 0.5;
inline constexpr double kPointerLockMaxAbsDeltaPx = 4096.0;

[[nodiscard]] bool CoarsenPointerLockDelta(double raw_dx,
                                           double raw_dy,
                                           double* out_dx,
                                           double* out_dy) noexcept;

}  // namespace prism::cursor_biometrics

#endif  // PRISM_CURSOR_BIOMETRICS_PRISM_CURSOR_BIOMETRICS_H_
