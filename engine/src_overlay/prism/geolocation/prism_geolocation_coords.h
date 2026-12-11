// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef ENGINE_SRC_OVERLAY_PRISM_GEOLOCATION_PRISM_GEOLOCATION_COORDS_H_
#define ENGINE_SRC_OVERLAY_PRISM_GEOLOCATION_PRISM_GEOLOCATION_COORDS_H_

#include <cstdint>
#include <optional>
#include <string_view>

namespace prism::geolocation {

enum class DeviceClass : std::uint8_t {
  kDesktop = 0,
  kMobile = 1,
};

struct ProxyExitGeo {
  double latitude = 0.0;
  double longitude = 0.0;
  std::optional<double> altitude_meters = std::nullopt;
  double exit_radius_meters = 0.0;
};

struct GeolocationConfig {
  std::uint64_t profile_seed = 0;
  ProxyExitGeo exit_geo{};
  DeviceClass device_class = DeviceClass::kDesktop;
  std::optional<double> base_accuracy_meters = std::nullopt;
  bool enable_temporal_drift = true;
  std::uint64_t drift_bucket_ms = 30'000;
  bool populate_mobile_kinematics = false;
};

struct GeolocationPosition {
  double latitude = 0.0;
  double longitude = 0.0;
  double accuracy = 0.0;
  std::optional<double> altitude;
  std::optional<double> altitudeAccuracy;
  std::optional<double> heading;
  std::optional<double> speed;
  std::uint64_t timestamp = 0;
};

inline constexpr double kDefaultDesktopAccuracyMeters = 35.0;
inline constexpr double kDefaultMobileAccuracyMeters = 12.0;

[[nodiscard]] std::uint64_t DeriveProfileSeed(std::string_view profile_id) noexcept;
[[nodiscard]] double ClampLatitude(double latitude) noexcept;
[[nodiscard]] double NormalizeLongitude(double longitude) noexcept;
[[nodiscard]] double ClampLongitude(double longitude) noexcept;

[[nodiscard]] GeolocationPosition SynthesizePosition(
    const GeolocationConfig& config,
    std::uint64_t timestamp_ms) noexcept;

class GeolocationSynthesizer {
 public:
  explicit GeolocationSynthesizer(GeolocationConfig config) noexcept;

  [[nodiscard]] GeolocationPosition Synthesize(
      std::uint64_t timestamp_ms) const noexcept;

  [[nodiscard]] const GeolocationConfig& config() const noexcept {
    return config_;
  }

  void UpdateConfig(GeolocationConfig config) noexcept;

 private:
  void RecomputeProfileAnchor() noexcept;

  GeolocationConfig config_{};
  double anchor_latitude_ = 0.0;
  double anchor_longitude_ = 0.0;
  double profile_base_accuracy_ = kDefaultDesktopAccuracyMeters;
  std::optional<double> anchor_altitude_{};
  double profile_altitude_accuracy_ = 0.0;
  std::uint64_t effective_seed_ = 0;
};

}  // namespace prism::geolocation

#endif  // ENGINE_SRC_OVERLAY_PRISM_GEOLOCATION_PRISM_GEOLOCATION_COORDS_H_
