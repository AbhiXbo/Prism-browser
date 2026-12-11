// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_geolocation_coords.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <string_view>

namespace prism::geolocation {

namespace {

constexpr double kEarthRadiusMeters = 6'378'137.0;
constexpr double kDegToRad = std::numbers::pi / 180.0;
constexpr double kRadToDeg = 180.0 / std::numbers::pi;
constexpr double kMinCosLatitude = 1.0e-6;
constexpr double kMinAccuracyMeters = 1.0;
constexpr double kMaxAccuracyMeters = 50'000.0;
constexpr double kMinAltitudeMeters = -500.0;
constexpr double kMaxAltitudeMeters = 100'000.0;
constexpr double kMinAltitudeAccuracyMeters = 1.0;
constexpr double kMaxAltitudeAccuracyMeters = 10'000.0;
constexpr std::uint64_t kDefaultDriftBucketMs = 30'000;

constexpr std::uint64_t kSaltAnchor = 0x505249534D414E43ULL;
constexpr std::uint64_t kSaltTemporal = 0x505249534D544D50ULL;
constexpr std::uint64_t kSaltAccuracy = 0x505249534D414343ULL;
constexpr std::uint64_t kSaltAltitude = 0x505249534D414C54ULL;

[[nodiscard]] constexpr std::uint64_t SplitMix64(std::uint64_t x) noexcept {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

[[nodiscard]] constexpr std::uint64_t MixKey(std::uint64_t a,
                                             std::uint64_t b,
                                             std::uint64_t salt) noexcept {
  std::uint64_t h = SplitMix64(a ^ salt);
  h = SplitMix64(h ^ b);
  return h;
}

[[nodiscard]] double UniformOpenClosed01(std::uint64_t bits) noexcept {
  constexpr double kInv2Pow53 = 1.0 / 9007199254740992.0;
  const std::uint64_t top53 = bits >> 11;
  return static_cast<double>(top53 + 1ULL) * kInv2Pow53;
}

[[nodiscard]] double UniformSigned(std::uint64_t bits) noexcept {
  return 2.0 * UniformOpenClosed01(bits) - 1.0;
}

struct OffsetMeters {
  double north = 0.0;
  double east = 0.0;
};

[[nodiscard]] OffsetMeters SampleBoundedGaussian2D(
    std::uint64_t seed,
    double sigma_meters,
    double max_radius_meters) noexcept {
  if (!std::isfinite(sigma_meters) || !std::isfinite(max_radius_meters) ||
      sigma_meters <= 0.0 || max_radius_meters <= 0.0) {
    return {};
  }

  const double u1 = UniformOpenClosed01(SplitMix64(seed));
  const double u2 = UniformOpenClosed01(SplitMix64(seed + 1ULL));

  const double neg_two_log_u1 = std::max(0.0, -2.0 * std::log(u1));
  const double r_raw = sigma_meters * std::sqrt(neg_two_log_u1);
  const double r = std::min(r_raw, max_radius_meters);
  const double theta = 2.0 * std::numbers::pi * u2;

  return OffsetMeters{
      .north = r * std::cos(theta),
      .east = r * std::sin(theta),
  };
}

[[nodiscard]] double SmoothStep(double t) noexcept {
  if (!std::isfinite(t)) {
    return 0.0;
  }
  const double c = std::clamp(t, 0.0, 1.0);
  return c * c * (3.0 - 2.0 * c);
}

[[nodiscard]] std::uint64_t QuantizeCoordForSeed(double deg) noexcept {
  if (!std::isfinite(deg)) {
    return 0ULL;
  }
  const double bounded = std::clamp(deg, -180.0, 180.0);
  const auto scaled =
      static_cast<std::int64_t>(std::llround(bounded * 100'000.0));
  return static_cast<std::uint64_t>(scaled);
}

void ApplyMetersOffset(double base_lat,
                       double base_lon,
                       OffsetMeters offset,
                       double& out_lat,
                       double& out_lon) noexcept {
  const double safe_base_lat = ClampLatitude(base_lat);
  const double safe_base_lon = NormalizeLongitude(base_lon);
  const double safe_north = std::isfinite(offset.north) ? offset.north : 0.0;
  const double safe_east = std::isfinite(offset.east) ? offset.east : 0.0;

  const double dlat_deg = (safe_north / kEarthRadiusMeters) * kRadToDeg;
  const double new_lat = ClampLatitude(safe_base_lat + dlat_deg);

  const double cos_lat =
      std::max(std::cos(new_lat * kDegToRad), kMinCosLatitude);
  const double dlon_deg =
      (safe_east / (kEarthRadiusMeters * cos_lat)) * kRadToDeg;
  const double new_lon = NormalizeLongitude(safe_base_lon + dlon_deg);

  out_lat = new_lat;
  out_lon = new_lon;
}

[[nodiscard]] double RoundToTenths(double value) noexcept {
  if (!std::isfinite(value)) {
    return 0.0;
  }
  const double rounded = std::round(value * 10.0) / 10.0;
  return rounded == 0.0 ? 0.0 : rounded;
}

[[nodiscard]] double DefaultAccuracyForDevice(DeviceClass device_class) noexcept {
  return device_class == DeviceClass::kMobile ? kDefaultMobileAccuracyMeters
                                              : kDefaultDesktopAccuracyMeters;
}

}  // namespace

std::uint64_t DeriveProfileSeed(std::string_view profile_id) noexcept {
  std::uint64_t hash = 0xCBF29CE484222325ULL;
  for (const char ch : profile_id) {
    hash ^= static_cast<std::uint8_t>(ch);
    hash *= 0x100000001B3ULL;
  }
  return SplitMix64(hash);
}

double ClampLatitude(double latitude) noexcept {
  if (std::isnan(latitude)) {
    return 0.0;
  }
  if (std::isinf(latitude)) {
    return std::signbit(latitude) ? -90.0 : 90.0;
  }
  const double clamped = std::clamp(latitude, -90.0, 90.0);
  return clamped == 0.0 ? 0.0 : clamped;
}

double NormalizeLongitude(double longitude) noexcept {
  if (!std::isfinite(longitude)) {
    return 0.0;
  }
  if (longitude >= -180.0 && longitude <= 180.0) {
    return longitude == 0.0 ? 0.0 : longitude;
  }
  double wrapped = std::fmod(longitude + 180.0, 360.0);
  if (!std::isfinite(wrapped)) {
    return 0.0;
  }
  if (wrapped < 0.0) {
    wrapped += 360.0;
  }
  wrapped = std::clamp(wrapped - 180.0, -180.0, 180.0);
  if (wrapped == -180.0 && longitude > 0.0) {
    return 180.0;
  }
  return wrapped == 0.0 ? 0.0 : wrapped;
}

double ClampLongitude(double longitude) noexcept {
  if (std::isnan(longitude)) {
    return 0.0;
  }
  if (std::isinf(longitude)) {
    return std::signbit(longitude) ? -180.0 : 180.0;
  }
  const double clamped = std::clamp(longitude, -180.0, 180.0);
  return clamped == 0.0 ? 0.0 : clamped;
}

GeolocationPosition SynthesizePosition(const GeolocationConfig& config,
                                       std::uint64_t timestamp_ms) noexcept {
  const GeolocationSynthesizer synthesizer(config);
  return synthesizer.Synthesize(timestamp_ms);
}

GeolocationSynthesizer::GeolocationSynthesizer(
    GeolocationConfig config) noexcept
    : config_(config) {
  RecomputeProfileAnchor();
}

void GeolocationSynthesizer::UpdateConfig(GeolocationConfig config) noexcept {
  config_ = config;
  RecomputeProfileAnchor();
}

void GeolocationSynthesizer::RecomputeProfileAnchor() noexcept {
  const double clamped_exit_lat = ClampLatitude(config_.exit_geo.latitude);
  const double normalized_exit_lon =
      NormalizeLongitude(config_.exit_geo.longitude);

  const std::uint64_t geo_hash =
      MixKey(QuantizeCoordForSeed(clamped_exit_lat),
             QuantizeCoordForSeed(normalized_exit_lon),
             static_cast<std::uint64_t>(config_.device_class));
  effective_seed_ = MixKey(config_.profile_seed, geo_hash, kSaltAnchor);

  double target_accuracy = DefaultAccuracyForDevice(config_.device_class);
  if (config_.base_accuracy_meters.has_value() &&
      std::isfinite(*config_.base_accuracy_meters) &&
      *config_.base_accuracy_meters > 0.0) {
    target_accuracy = *config_.base_accuracy_meters;
  }

  const double accuracy_spread =
      (config_.device_class == DeviceClass::kMobile) ? 0.25 : 0.20;
  const double acc_jitter =
      UniformSigned(MixKey(effective_seed_, 0ULL, kSaltAccuracy));
  profile_base_accuracy_ = std::clamp(
      target_accuracy * (1.0 + accuracy_spread * acc_jitter),
      kMinAccuracyMeters, kMaxAccuracyMeters);

  double anchor_max_radius =
      (std::isfinite(config_.exit_geo.exit_radius_meters) &&
       config_.exit_geo.exit_radius_meters > 0.0)
          ? config_.exit_geo.exit_radius_meters
          : (profile_base_accuracy_ * 1.5);
  anchor_max_radius = std::clamp(anchor_max_radius, 0.0, 25'000.0);

  const double anchor_sigma = anchor_max_radius * 0.5;
  const OffsetMeters anchor_offset = SampleBoundedGaussian2D(
      MixKey(effective_seed_, 1ULL, kSaltAnchor), anchor_sigma,
      anchor_max_radius);

  ApplyMetersOffset(clamped_exit_lat, normalized_exit_lon, anchor_offset,
                    anchor_latitude_, anchor_longitude_);

  anchor_altitude_.reset();
  profile_altitude_accuracy_ = 0.0;

  if (config_.device_class == DeviceClass::kMobile) {
    std::optional<double> base_alt = config_.exit_geo.altitude_meters;
    if (base_alt.has_value() && !std::isfinite(*base_alt)) {
      base_alt.reset();
    }
    if (!base_alt.has_value() && config_.populate_mobile_kinematics) {
      const double u =
          UniformOpenClosed01(MixKey(effective_seed_, 0ULL, kSaltAltitude));
      base_alt = 5.0 + u * 115.0;
    }
    if (base_alt.has_value()) {
      const double alt_offset =
          UniformSigned(MixKey(effective_seed_, 1ULL, kSaltAltitude)) * 2.5;
      anchor_altitude_ = std::clamp(*base_alt + alt_offset, kMinAltitudeMeters,
                                    kMaxAltitudeMeters);
      const double alt_acc_factor =
          1.0 +
          0.20 * UniformSigned(MixKey(effective_seed_, 2ULL, kSaltAltitude));
      profile_altitude_accuracy_ = std::clamp(
          profile_base_accuracy_ * 0.85 * alt_acc_factor,
          kMinAltitudeAccuracyMeters, kMaxAltitudeAccuracyMeters);
    }
  }
}

GeolocationPosition GeolocationSynthesizer::Synthesize(
    std::uint64_t timestamp_ms) const noexcept {
  GeolocationPosition pos{};
  pos.timestamp = timestamp_ms;

  double final_lat = anchor_latitude_;
  double final_lon = anchor_longitude_;
  double final_acc = profile_base_accuracy_;
  std::optional<double> final_alt = anchor_altitude_;
  double final_alt_acc = profile_altitude_accuracy_;

  if (config_.enable_temporal_drift) {
    const std::uint64_t bucket_ms =
        config_.drift_bucket_ms > 0 ? config_.drift_bucket_ms
                                    : kDefaultDriftBucketMs;
    const std::uint64_t bucket_idx = timestamp_ms / bucket_ms;
    const double frac = static_cast<double>(timestamp_ms % bucket_ms) /
                        static_cast<double>(bucket_ms);
    const double alpha = SmoothStep(frac);

    const bool is_mobile = (config_.device_class == DeviceClass::kMobile);
    const double sigma = profile_base_accuracy_ * (is_mobile ? 0.12 : 0.08);
    const double max_r = profile_base_accuracy_ * (is_mobile ? 0.30 : 0.20);

    const OffsetMeters j0 = SampleBoundedGaussian2D(
        MixKey(effective_seed_, bucket_idx, kSaltTemporal), sigma, max_r);
    const OffsetMeters j1 = SampleBoundedGaussian2D(
        MixKey(effective_seed_, bucket_idx + 1ULL, kSaltTemporal), sigma, max_r);

    const OffsetMeters interp{
        .north = j0.north + (j1.north - j0.north) * alpha,
        .east = j0.east + (j1.east - j0.east) * alpha,
    };

    ApplyMetersOffset(anchor_latitude_, anchor_longitude_, interp, final_lat,
                      final_lon);

    const double acc_span = is_mobile ? 0.10 : 0.06;
    const double a0 =
        UniformSigned(MixKey(effective_seed_, bucket_idx, kSaltAccuracy));
    const double a1 =
        UniformSigned(MixKey(effective_seed_, bucket_idx + 1ULL, kSaltAccuracy));
    const double a_interp = a0 + (a1 - a0) * alpha;
    final_acc = std::clamp(profile_base_accuracy_ * (1.0 + acc_span * a_interp),
                           kMinAccuracyMeters, kMaxAccuracyMeters);

    if (final_alt.has_value()) {
      const double z0 =
          UniformSigned(MixKey(effective_seed_, bucket_idx, kSaltAltitude));
      const double z1 = UniformSigned(
          MixKey(effective_seed_, bucket_idx + 1ULL, kSaltAltitude));
      const double z_interp = z0 + (z1 - z0) * alpha;
      final_alt = std::clamp(*final_alt + z_interp * 1.5, kMinAltitudeMeters,
                             kMaxAltitudeMeters);
      final_alt_acc = std::clamp(
          profile_altitude_accuracy_ * (1.0 + 0.08 * a_interp),
          kMinAltitudeAccuracyMeters, kMaxAltitudeAccuracyMeters);
    }
  }

  pos.latitude = ClampLatitude(final_lat);
  pos.longitude = NormalizeLongitude(final_lon);
  pos.accuracy = std::clamp(RoundToTenths(final_acc), kMinAccuracyMeters,
                            kMaxAccuracyMeters);

  if (final_alt.has_value()) {
    pos.altitude = std::clamp(RoundToTenths(*final_alt), kMinAltitudeMeters,
                              kMaxAltitudeMeters);
    pos.altitudeAccuracy =
        std::clamp(RoundToTenths(final_alt_acc), kMinAltitudeAccuracyMeters,
                   kMaxAltitudeAccuracyMeters);
  }

  if (config_.device_class == DeviceClass::kMobile &&
      config_.populate_mobile_kinematics) {
    pos.speed = 0.0;
    pos.heading = std::nullopt;
  } else {
    pos.speed = std::nullopt;
    pos.heading = std::nullopt;
  }

  return pos;
}

}  // namespace prism::geolocation
