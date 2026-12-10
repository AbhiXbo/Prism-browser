#include "prism_cursor_biometrics.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>

namespace prism::cursor_biometrics {

namespace {

constexpr UInt128 kPcgMultiplier{0x2360ED051FC65DA4ULL, 0x4385DF649FCCF645ULL};
constexpr double kTwoPi = 2.0 * std::numbers::pi;
constexpr double kInv2Pow53 = 1.0 / 9007199254740992.0;

enum class Hand : std::uint8_t { kUnknown = 0, kLeft = 1, kRight = 2, kThumb = 3 };

struct KeyBiomechanics {
  Hand hand = Hand::kUnknown;
  std::uint8_t finger = 0;
  bool shifted = false;
};

constexpr char ToLowerAscii(char c) noexcept {
  if (c >= 'A' && c <= 'Z') {
    return static_cast<char>(c - 'A' + 'a');
  }
  return c;
}

constexpr bool IsShiftedChar(char c) noexcept {
  if (c >= 'A' && c <= 'Z') {
    return true;
  }
  switch (c) {
    case '~': case '!': case '@': case '#': case '$': case '%': case '^':
    case '&': case '*': case '(': case ')': case '_': case '+': case '{':
    case '}': case '|': case ':': case '"': case '<': case '>': case '?':
      return true;
    default:
      return false;
  }
}

constexpr bool IsPunctuationBoundary(char c) noexcept {
  switch (c) {
    case '.': case ',': case ';': case ':': case '!': case '?':
    case '\n': case '\r':
      return true;
    default:
      return false;
  }
}

constexpr KeyBiomechanics LookupQwerty(char raw) noexcept {
  const bool shifted = IsShiftedChar(raw);
  const char c = ToLowerAscii(raw);
  switch (c) {
    case '`': case '~': case '1': case '!': case 'q': case 'a': case 'z':
      return {Hand::kLeft, 1, shifted};
    case '2': case '@': case 'w': case 's': case 'x':
      return {Hand::kLeft, 2, shifted};
    case '3': case '#': case 'e': case 'd': case 'c':
      return {Hand::kLeft, 3, shifted};
    case '4': case '$': case '5': case '%': case 'r': case 't':
    case 'f': case 'g': case 'v': case 'b':
      return {Hand::kLeft, 4, shifted};
    case '6': case '^': case '7': case '&': case 'y': case 'u':
    case 'h': case 'j': case 'n': case 'm':
      return {Hand::kRight, 4, shifted};
    case '8': case '*': case 'i': case 'k': case ',': case '<':
      return {Hand::kRight, 3, shifted};
    case '9': case '(': case 'o': case 'l': case '.': case '>':
      return {Hand::kRight, 2, shifted};
    case '0': case ')': case '-': case '_': case '=': case '+':
    case 'p': case '[': case '{': case ']': case '}': case '\\': case '|':
    case ';': case ':': case '\'': case '"': case '/': case '?':
    case '\n': case '\r':
      return {Hand::kRight, 1, shifted};
    case ' ':
      return {Hand::kThumb, 5, false};
    default:
      return {Hand::kUnknown, 0, shifted};
  }
}

constexpr std::uint16_t PackDigraph(char a, char b) noexcept {
  return static_cast<std::uint16_t>(
      (static_cast<std::uint16_t>(static_cast<unsigned char>(a)) << 8U) |
      static_cast<std::uint16_t>(static_cast<unsigned char>(b)));
}

constexpr std::array<std::uint16_t, 44> kCommonDigraphs = {
    PackDigraph('a', 'l'), PackDigraph('a', 'n'), PackDigraph('a', 'r'),
    PackDigraph('a', 's'), PackDigraph('a', 't'), PackDigraph('c', 'e'),
    PackDigraph('c', 'o'), PackDigraph('d', 'e'), PackDigraph('e', 'a'),
    PackDigraph('e', 'd'), PackDigraph('e', 'n'), PackDigraph('e', 'r'),
    PackDigraph('e', 's'), PackDigraph('h', 'a'), PackDigraph('h', 'e'),
    PackDigraph('h', 'i'), PackDigraph('i', 'c'), PackDigraph('i', 'n'),
    PackDigraph('i', 'o'), PackDigraph('i', 's'), PackDigraph('i', 't'),
    PackDigraph('l', 'e'), PackDigraph('m', 'e'), PackDigraph('n', 'd'),
    PackDigraph('n', 'e'), PackDigraph('n', 'g'), PackDigraph('n', 't'),
    PackDigraph('o', 'f'), PackDigraph('o', 'n'), PackDigraph('o', 'r'),
    PackDigraph('o', 'u'), PackDigraph('r', 'a'), PackDigraph('r', 'e'),
    PackDigraph('r', 'i'), PackDigraph('r', 'o'), PackDigraph('s', 'e'),
    PackDigraph('s', 't'), PackDigraph('t', 'e'), PackDigraph('t', 'h'),
    PackDigraph('t', 'i'), PackDigraph('t', 'o'), PackDigraph('v', 'e'),
    PackDigraph('w', 'h'), PackDigraph('y', 'o'),
};

constexpr bool IsCommonDigraph(char prev, char curr) noexcept {
  const std::uint16_t key = PackDigraph(ToLowerAscii(prev), ToLowerAscii(curr));
  return std::binary_search(kCommonDigraphs.begin(), kCommonDigraphs.end(), key);
}

struct BezierSegment {
  Point2D p0;
  Point2D p1;
  Point2D p2;
  Point2D p3;
  double duration_ms = 0.0;
};

BezierSegment BuildHumanizedArc(Point2D p0, Point2D p3, double duration_ms,
                                double curvature_scale, SessionRng& rng) noexcept {
  const double dx = p3.x - p0.x;
  const double dy = p3.y - p0.y;
  const double dist = std::hypot(dx, dy);

  if (dist < 1e-6) {
    return {p0, p0, p3, p3, duration_ms};
  }

  const double nx = -dy / dist;
  const double ny = dx / dist;

  const double t1 = rng.Uniform(0.22, 0.38);
  const double t2 = rng.Uniform(0.64, 0.84);

  const double sign = rng.Bernoulli(0.5) ? 1.0 : -1.0;
  const double base_offset =
      sign * dist * rng.ClampedGaussian(curvature_scale, curvature_scale * 0.45,
                                        0.02, curvature_scale * 2.2);
  const double offset1 = base_offset * rng.Uniform(0.75, 1.15);
  const double offset2 = base_offset * rng.Uniform(0.45, 0.95);

  const Point2D p1{p0.x + dx * t1 + nx * offset1,
                   p0.y + dy * t1 + ny * offset1};
  const Point2D p2{p0.x + dx * t2 + nx * offset2,
                   p0.y + dy * t2 + ny * offset2};

  return {p0, p1, p2, p3, duration_ms};
}

}  // namespace

SessionRng::SessionRng(std::uint64_t session_seed,
                       std::uint64_t stream_id) noexcept {
  Seed(session_seed, stream_id);
}

std::uint64_t SessionRng::SplitMix64(std::uint64_t& x) noexcept {
  x += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = x;
  z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31U);
}

UInt128 SessionRng::Add128(UInt128 a, UInt128 b) noexcept {
  const std::uint64_t lo = a.lo + b.lo;
  const std::uint64_t carry = (lo < a.lo) ? 1ULL : 0ULL;
  const std::uint64_t hi = a.hi + b.hi + carry;
  return {hi, lo};
}

UInt128 SessionRng::Mul128(UInt128 a, UInt128 b) noexcept {
  constexpr std::uint64_t kMask32 = 0xFFFFFFFFULL;
  const std::uint64_t a0 = a.lo & kMask32;
  const std::uint64_t a1 = a.lo >> 32U;
  const std::uint64_t b0 = b.lo & kMask32;
  const std::uint64_t b1 = b.lo >> 32U;

  const std::uint64_t p00 = a0 * b0;
  const std::uint64_t p01 = a0 * b1;
  const std::uint64_t p10 = a1 * b0;
  const std::uint64_t p11 = a1 * b1;

  const std::uint64_t mid = (p00 >> 32U) + (p01 & kMask32) + (p10 & kMask32);
  const std::uint64_t lo = (p00 & kMask32) | (mid << 32U);
  const std::uint64_t hi_low =
      p11 + (p01 >> 32U) + (p10 >> 32U) + (mid >> 32U);
  const std::uint64_t hi = hi_low + (a.hi * b.lo) + (a.lo * b.hi);

  return {hi, lo};
}

void SessionRng::Seed(std::uint64_t session_seed,
                      std::uint64_t stream_id) noexcept {
  std::uint64_t seed_mix = session_seed;
  std::uint64_t stream_mix = stream_id ^ 0xA0761D6478BD642FULL;

  const UInt128 init_state{SplitMix64(seed_mix), SplitMix64(seed_mix)};
  const UInt128 init_seq{SplitMix64(stream_mix), SplitMix64(stream_mix)};

  inc_.hi = (init_seq.hi << 1U) | (init_seq.lo >> 63U);
  inc_.lo = (init_seq.lo << 1U) | 1ULL;

  state_ = {0, 0};
  Step();
  state_ = Add128(state_, init_state);
  Step();

  has_spare_gaussian_ = false;
  spare_gaussian_ = 0.0;
}

void SessionRng::Step() noexcept {
  state_ = Add128(Mul128(state_, kPcgMultiplier), inc_);
}

std::uint64_t SessionRng::NextU64() noexcept {
  Step();
  const std::uint64_t xored = state_.hi ^ state_.lo;
  const int rot = static_cast<int>(state_.hi >> 58U);
  return std::rotr(xored, rot);
}

double SessionRng::NextDouble() noexcept {
  return static_cast<double>(NextU64() >> 11U) * kInv2Pow53;
}

double SessionRng::Uniform(double min_val, double max_val) noexcept {
  if (max_val <= min_val) {
    return min_val;
  }
  return min_val + (max_val - min_val) * NextDouble();
}

double SessionRng::NextGaussian(double mean, double stddev) noexcept {
  if (stddev <= 0.0) {
    return mean;
  }
  if (has_spare_gaussian_) {
    has_spare_gaussian_ = false;
    return mean + stddev * spare_gaussian_;
  }

  const double u1 =
      (static_cast<double>(NextU64() >> 11U) + 0.5) * kInv2Pow53;
  const double u2 = NextDouble();

  const double mag = std::sqrt(-2.0 * std::log(u1));
  const double theta = kTwoPi * u2;

  spare_gaussian_ = mag * std::sin(theta);
  has_spare_gaussian_ = true;

  return mean + stddev * (mag * std::cos(theta));
}

double SessionRng::ClampedGaussian(double mean, double stddev, double min_val,
                                   double max_val) noexcept {
  return std::clamp(NextGaussian(mean, stddev), min_val, max_val);
}

bool SessionRng::Bernoulli(double p) noexcept {
  if (p <= 0.0) {
    return false;
  }
  if (p >= 1.0) {
    return true;
  }
  return NextDouble() < p;
}

CursorTrajectoryGenerator::CursorTrajectoryGenerator(
    const TrajectoryConfig& config) noexcept
    : config_(config) {}

double CursorTrajectoryGenerator::EstimateFittsDurationMs(
    double distance_px, double target_width_px) const noexcept {
  const double width = (target_width_px > 0.0)
                           ? target_width_px
                           : std::max(config_.default_target_width_px, 1.0);
  const double dist = std::max(distance_px, 0.0);
  const double index_of_difficulty = std::log2(1.0 + dist / width);
  const double raw_ms = config_.fitts_a_ms + config_.fitts_b_ms * index_of_difficulty;
  return std::clamp(raw_ms, config_.min_duration_ms, config_.max_duration_ms);
}

double CursorTrajectoryGenerator::MinimumJerk(double tau) noexcept {
  const double t = std::clamp(tau, 0.0, 1.0);
  const double t2 = t * t;
  const double t3 = t2 * t;
  return t3 * (10.0 + t * (-15.0 + 6.0 * t));
}

Point2D CursorTrajectoryGenerator::EvalCubicBezier(Point2D p0, Point2D p1,
                                                   Point2D p2, Point2D p3,
                                                   double u) noexcept {
  const double t = std::clamp(u, 0.0, 1.0);
  const double inv = 1.0 - t;
  const double inv2 = inv * inv;
  const double inv3 = inv2 * inv;
  const double t2 = t * t;
  const double t3 = t2 * t;

  return {
      inv3 * p0.x + 3.0 * inv2 * t * p1.x + 3.0 * inv * t2 * p2.x + t3 * p3.x,
      inv3 * p0.y + 3.0 * inv2 * t * p1.y + 3.0 * inv * t2 * p2.y + t3 * p3.y,
  };
}

std::vector<CursorSample> CursorTrajectoryGenerator::Generate(
    Point2D start, Point2D end, SessionRng& rng, double start_time_ms,
    double target_width_px) const {
  const double dx = end.x - start.x;
  const double dy = end.y - start.y;
  const double distance = std::hypot(dx, dy);

  if (distance < 1e-6) {
    return {{start.x, start.y, start_time_ms, 0.0}};
  }

  const double base_duration_ms = EstimateFittsDurationMs(distance, target_width_px);
  const double duration_scale = rng.ClampedGaussian(
      1.0, config_.duration_jitter_ratio, 0.72, 1.38);
  const double total_duration_ms = std::clamp(
      base_duration_ms * duration_scale, config_.min_duration_ms,
      config_.max_duration_ms);

  const bool apply_overshoot =
      (distance >= config_.overshoot_min_distance_px) &&
      rng.Bernoulli(config_.overshoot_probability);

  std::vector<BezierSegment> segments;
  segments.reserve(apply_overshoot ? 2U : 1U);

  if (apply_overshoot) {
    const double ux = dx / distance;
    const double uy = dy / distance;
    const double nx = -uy;
    const double ny = ux;

    const double overshoot_frac = rng.ClampedGaussian(
        config_.overshoot_fraction_mean, config_.overshoot_fraction_stddev,
        0.015, 0.12);
    const double overshoot_dist =
        std::min(distance * overshoot_frac, config_.overshoot_max_px);
    const double lateral_drift =
        rng.ClampedGaussian(0.0, overshoot_dist * 0.28, -overshoot_dist * 0.6,
                            overshoot_dist * 0.6);

    const Point2D overshoot_pt{
        end.x + ux * overshoot_dist + nx * lateral_drift,
        end.y + uy * overshoot_dist + ny * lateral_drift,
    };

    const double primary_ratio = rng.Uniform(0.79, 0.86);
    const double primary_ms = total_duration_ms * primary_ratio;
    const double corrective_ms = total_duration_ms - primary_ms;

    segments.push_back(BuildHumanizedArc(start, overshoot_pt, primary_ms,
                                         config_.curvature_scale, rng));
    segments.push_back(BuildHumanizedArc(overshoot_pt, end, corrective_ms,
                                         config_.curvature_scale * 0.65, rng));
  } else {
    segments.push_back(BuildHumanizedArc(start, end, total_duration_ms,
                                         config_.curvature_scale, rng));
  }

  const double hz = std::max(config_.sample_rate_hz, 15.0);
  const double nominal_dt_ms = 1000.0 / hz;
  const std::size_t approx_steps = std::max<std::size_t>(
      2U, static_cast<std::size_t>(std::ceil(total_duration_ms / nominal_dt_ms)));

  std::vector<double> rel_times_ms;
  rel_times_ms.reserve(approx_steps + 2U);
  rel_times_ms.push_back(0.0);

  double cursor_t = 0.0;
  while (true) {
    const double step_dt =
        nominal_dt_ms *
        rng.ClampedGaussian(1.0, config_.sample_jitter_ratio, 0.70, 1.35);
    cursor_t += std::max(step_dt, 1.0);
    if (cursor_t >= total_duration_ms - 0.5 * nominal_dt_ms) {
      break;
    }
    rel_times_ms.push_back(cursor_t);
  }
  rel_times_ms.push_back(total_duration_ms);

  const double phase_x = rng.Uniform(0.0, kTwoPi);
  const double phase_y = rng.Uniform(0.0, kTwoPi);
  const double tremor_freq =
      config_.tremor_freq_hz * rng.ClampedGaussian(1.0, 0.12, 0.75, 1.25);

  std::vector<CursorSample> samples;
  samples.reserve(rel_times_ms.size());

  double seg_start_ms = 0.0;
  std::size_t seg_idx = 0;

  for (std::size_t i = 0; i < rel_times_ms.size(); ++i) {
    const double rel_t = rel_times_ms[i];
    const double global_tau = rel_t / total_duration_ms;

    while (seg_idx + 1U < segments.size() &&
           rel_t > seg_start_ms + segments[seg_idx].duration_ms) {
      seg_start_ms += segments[seg_idx].duration_ms;
      ++seg_idx;
    }

    const BezierSegment& seg = segments[seg_idx];
    const double local_tau =
        (seg.duration_ms > 1e-6) ? ((rel_t - seg_start_ms) / seg.duration_ms) : 1.0;
    const double u = MinimumJerk(local_tau);
    Point2D pt = EvalCubicBezier(seg.p0, seg.p1, seg.p2, seg.p3, u);

    if (i == 0) {
      pt = start;
    } else if (i + 1U == rel_times_ms.size()) {
      pt = end;
    } else if (config_.tremor_amplitude_px > 0.0) {
      const double envelope = std::sin(std::numbers::pi * global_tau);
      const double t_sec = rel_t * 0.001;
      const double amp = config_.tremor_amplitude_px * envelope;

      const double tx =
          amp * (0.65 * std::sin(kTwoPi * tremor_freq * t_sec + phase_x) +
                 0.35 * rng.ClampedGaussian(0.0, 0.5, -1.2, 1.2));
      const double ty =
          amp * (0.65 * std::sin(kTwoPi * (tremor_freq * 1.13) * t_sec + phase_y) +
                 0.35 * rng.ClampedGaussian(0.0, 0.5, -1.2, 1.2));
      pt.x += tx;
      pt.y += ty;
    }

    double velocity_px_per_s = 0.0;
    if (!samples.empty()) {
      const CursorSample& prev = samples.back();
      const double dt_s = (start_time_ms + rel_t - prev.timestamp_ms) * 0.001;
      if (dt_s > 1e-9) {
        velocity_px_per_s = std::hypot(pt.x - prev.x, pt.y - prev.y) / dt_s;
      }
    }

    samples.push_back({pt.x, pt.y, start_time_ms + rel_t, velocity_px_per_s});
  }

  return samples;
}

KeystrokeCadenceGenerator::KeystrokeCadenceGenerator(
    const KeystrokeConfig& config) noexcept
    : config_(config) {}

double KeystrokeCadenceGenerator::DigraphMultiplier(char prev,
                                                    char curr) const noexcept {
  if (prev == '\0') {
    return 1.0;
  }

  double mult = 1.0;

  if (ToLowerAscii(prev) == ToLowerAscii(curr) && prev != ' ') {
    mult *= config_.double_letter_factor;
  } else {
    const KeyBiomechanics b_prev = LookupQwerty(prev);
    const KeyBiomechanics b_curr = LookupQwerty(curr);

    if (b_prev.hand != Hand::kUnknown && b_curr.hand != Hand::kUnknown &&
        b_prev.hand != Hand::kThumb && b_curr.hand != Hand::kThumb) {
      if (b_prev.hand != b_curr.hand) {
        mult *= config_.hand_alternation_factor;
      } else if (b_prev.finger == b_curr.finger) {
        mult *= config_.same_finger_factor;
      }
    }
  }

  if (IsCommonDigraph(prev, curr)) {
    mult *= config_.common_digraph_factor;
  }

  return std::clamp(mult, 0.50, 1.85);
}

std::vector<KeystrokeEvent> KeystrokeCadenceGenerator::GenerateSequence(
    std::string_view text, SessionRng& rng, double start_time_ms) const {
  std::vector<KeystrokeEvent> events;
  events.reserve(text.size());

  double current_down_ms = start_time_ms;
  double prev_up_ms = start_time_ms;
  char prev_char = '\0';

  for (std::size_t i = 0; i < text.size(); ++i) {
    const char ch = text[i];
    const KeyBiomechanics curr_bio = LookupQwerty(ch);
    double flight_ms = 0.0;

    if (i > 0) {
      const double digraph_mult = DigraphMultiplier(prev_char, ch);
      const double fatigue_ms =
          static_cast<double>(i) * config_.fatigue_drift_per_char_ms;

      double mean_iki = config_.base_iki_ms * digraph_mult + fatigue_ms;
      if (prev_char == ' ') {
        mean_iki += config_.word_boundary_pause_ms;
      } else if (IsPunctuationBoundary(prev_char)) {
        mean_iki += config_.punctuation_pause_ms;
      }
      if (curr_bio.shifted) {
        mean_iki += config_.shift_modifier_penalty_ms;
      }

      flight_ms = rng.ClampedGaussian(
          mean_iki, config_.iki_stddev_ms * std::sqrt(digraph_mult),
          config_.min_iki_ms, config_.max_iki_ms);

      if (rng.Bernoulli(config_.hesitation_probability)) {
        flight_ms += rng.ClampedGaussian(config_.hesitation_mean_ms,
                                         config_.hesitation_stddev_ms, 35.0,
                                         420.0);
      }

      current_down_ms += flight_ms;

      const KeyBiomechanics prev_bio = LookupQwerty(prev_char);
      const bool same_finger =
          (prev_bio.hand != Hand::kUnknown && prev_bio.hand == curr_bio.hand &&
           prev_bio.finger == curr_bio.finger) ||
          (ToLowerAscii(prev_char) == ToLowerAscii(ch));
      if (same_finger) {
        const double min_down =
            prev_up_ms + config_.min_same_finger_release_gap_ms;
        if (current_down_ms < min_down) {
          flight_ms += (min_down - current_down_ms);
          current_down_ms = min_down;
        }
      }
    }

    const double dwell_mean =
        config_.base_dwell_ms * (curr_bio.shifted ? 1.08 : 1.0);
    const double dwell_ms = rng.ClampedGaussian(
        dwell_mean, config_.dwell_stddev_ms, config_.min_dwell_ms,
        config_.max_dwell_ms);
    const double key_up_ms = current_down_ms + dwell_ms;

    events.push_back({ch, current_down_ms, key_up_ms, dwell_ms, flight_ms});
    prev_up_ms = key_up_ms;
    prev_char = ch;
  }

  return events;
}

bool CoarsenPointerLockDelta(double raw_dx,
                             double raw_dy,
                             double* out_dx,
                             double* out_dy) noexcept {
  if (out_dx == nullptr || out_dy == nullptr ||
      !std::isfinite(raw_dx) || !std::isfinite(raw_dy)) {
    return false;
  }

  const double clamped_dx =
      std::clamp(raw_dx, -kPointerLockMaxAbsDeltaPx, kPointerLockMaxAbsDeltaPx);
  const double clamped_dy =
      std::clamp(raw_dy, -kPointerLockMaxAbsDeltaPx, kPointerLockMaxAbsDeltaPx);

  double qx = std::round(clamped_dx / kPointerLockDeltaStepPx) * kPointerLockDeltaStepPx;
  double qy = std::round(clamped_dy / kPointerLockDeltaStepPx) * kPointerLockDeltaStepPx;

  if (!std::isfinite(qx) || !std::isfinite(qy)) {
    return false;
  }
  if (qx == 0.0) {
    qx = 0.0;
  }
  if (qy == 0.0) {
    qy = 0.0;
  }

  *out_dx = qx;
  *out_dy = qy;
  return true;
}

}  // namespace prism::cursor_biometrics
