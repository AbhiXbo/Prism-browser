// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_SENSORS_PRISM_SENSOR_PERMISSION_API_H_
#define PRISM_SENSORS_PRISM_SENSOR_PERMISSION_API_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace prism::sensors {

enum class OsPlatform : std::uint8_t {
  kWindows = 0,
  kMacOS = 1,
  kLinux = 2,
  kAndroid = 3,
  kIOS = 4,
};

enum class PrivacyPolicyTier : std::uint8_t {
  kStandard = 0,
  kBalanced = 1,
  kStrict = 2,
};

enum class PermissionName : std::uint8_t {
  kNotifications = 0,
  kGeolocation = 1,
  kCamera = 2,
  kMicrophone = 3,
  kClipboardRead = 4,
};

enum class PermissionState : std::uint8_t {
  kGranted = 0,
  kDenied = 1,
  kPrompt = 2,
};

enum class SensorType : std::uint8_t {
  kAccelerometer = 0,
  kGyroscope = 1,
  kAmbientLight = 2,
};

enum class DesktopNetworkMedium : std::uint8_t {
  kAuto = 0,
  kEthernet = 1,
  kWifi = 2,
};

enum class MobileRadioGeneration : std::uint8_t {
  kAuto = 0,
  k4G = 1,
  k5G = 2,
};

enum class ConnectionType : std::uint8_t {
  kEthernet = 0,
  kWifi = 1,
  kCellular = 2,
  kNone = 3,
  kUnknown = 4,
};

enum class EffectiveConnectionType : std::uint8_t {
  kSlow2G = 0,
  k2G = 1,
  k3G = 2,
  k4G = 3,
};

struct ProfileConfig {
  std::uint64_t profile_seed = 0x505249534D313000ULL;
  OsPlatform os_platform = OsPlatform::kWindows;
  PrivacyPolicyTier privacy_policy = PrivacyPolicyTier::kBalanced;
  bool has_camera = true;
  bool has_microphone = true;
  std::uint32_t proxy_latency_ms = 45;
  double proxy_downlink_mbps = 0.0;
  DesktopNetworkMedium desktop_medium = DesktopNetworkMedium::kAuto;
  MobileRadioGeneration mobile_radio = MobileRadioGeneration::kAuto;
  bool save_data_enabled = false;
  bool is_online = true;
  bool chromium_network_quantization = true;
  bool force_suppress_sensors = false;
};

struct PermissionQueryRequest {
  PermissionName permission = PermissionName::kNotifications;
  std::string_view origin{};
  bool is_secure_context = true;
};

struct PermissionQueryResult {
  PermissionName permission = PermissionName::kNotifications;
  PermissionState state = PermissionState::kDenied;
  std::string_view permission_name{};
  std::string_view state_string{};
  std::string_view reason{};
};

struct Vec3Reading {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
  std::uint64_t timestamp_ms = 0;
};

struct AmbientLightReading {
  double illuminance_lux = 0.0;
  std::uint64_t timestamp_ms = 0;
};

template <typename ReadingT>
struct SensorReadResult {
  bool available = false;
  bool suppressed = true;
  std::optional<ReadingT> reading{};
  std::string_view error_name{};
};

struct NetworkConnectionState {
  EffectiveConnectionType effective_type = EffectiveConnectionType::k4G;
  double downlink_mbps = 10.0;
  std::uint32_t rtt_ms = 50;
  bool save_data = false;
  ConnectionType type = ConnectionType::kEthernet;
  std::string_view radio_generation{};
};

[[nodiscard]] constexpr bool IsMobilePlatform(OsPlatform platform) noexcept {
  return platform == OsPlatform::kAndroid || platform == OsPlatform::kIOS;
}

[[nodiscard]] constexpr bool IsDesktopPlatform(OsPlatform platform) noexcept {
  return !IsMobilePlatform(platform);
}

[[nodiscard]] std::string_view ToString(PermissionName permission) noexcept;
[[nodiscard]] std::optional<PermissionName> ParsePermissionName(std::string_view name) noexcept;
[[nodiscard]] std::string_view ToString(PermissionState state) noexcept;
[[nodiscard]] std::string_view ToString(ConnectionType type) noexcept;
[[nodiscard]] std::string_view ToString(EffectiveConnectionType effective_type) noexcept;
[[nodiscard]] std::string_view ToString(OsPlatform platform) noexcept;

[[nodiscard]] int ClampMaxTouchPointsForOs(const std::string& os_family,
                                           int raw_points) noexcept;
[[nodiscard]] bool IsMotionSensorAllowedByProfile(
    const std::string& os_family,
    bool explicit_opt_in) noexcept;

class PrismSensorPermissionApi {
 public:
  explicit PrismSensorPermissionApi(const ProfileConfig& config);

  [[nodiscard]] const ProfileConfig& config() const noexcept { return config_; }

  void UpdateProxyMetrics(std::uint32_t proxy_latency_ms,
                          double proxy_downlink_mbps = 0.0) noexcept;

  void SetOriginPermissionOverride(std::string_view origin,
                                   PermissionName permission,
                                   PermissionState state);
  void ClearOriginPermissionOverrides() noexcept;

  [[nodiscard]] PermissionQueryResult QueryPermission(
      const PermissionQueryRequest& request) const;

  [[nodiscard]] std::optional<PermissionQueryResult> QueryPermissionByName(
      std::string_view permission_name,
      std::string_view origin = {},
      bool is_secure_context = true) const;

  [[nodiscard]] bool IsSensorExposed(SensorType sensor) const noexcept;

  [[nodiscard]] SensorReadResult<Vec3Reading> ReadAccelerometer(
      std::uint64_t timestamp_ms) const noexcept;

  [[nodiscard]] SensorReadResult<Vec3Reading> ReadGyroscope(
      std::uint64_t timestamp_ms) const noexcept;

  [[nodiscard]] SensorReadResult<AmbientLightReading> ReadAmbientLight(
      std::uint64_t timestamp_ms) const noexcept;

  [[nodiscard]] NetworkConnectionState SynthesizeNetworkConnection() const noexcept;
  [[nodiscard]] std::string SynthesizeNetworkConnectionJson() const;

 private:
  struct OriginPermissionKey {
    std::string origin;
    PermissionName permission;

    bool operator==(const OriginPermissionKey& other) const noexcept {
      return permission == other.permission && origin == other.origin;
    }
  };

  struct OriginPermissionKeyHash {
    std::size_t operator()(const OriginPermissionKey& key) const noexcept;
  };

  struct MobileSensorBaseline {
    double gravity_x = 0.0;
    double gravity_y = 0.0;
    double gravity_z = 9.80665;
    double gyro_phase_x = 0.0;
    double gyro_phase_y = 0.0;
    double gyro_phase_z = 0.0;
    double ambient_lux_base = 240.0;
  };

  [[nodiscard]] static std::uint64_t SplitMix64(std::uint64_t x) noexcept;
  [[nodiscard]] static double HashToUnitSigned(std::uint64_t seed,
                                               std::uint64_t domain_tag,
                                               std::uint64_t step) noexcept;
  [[nodiscard]] static double HashToUnitUnsigned(std::uint64_t seed,
                                                 std::uint64_t domain_tag,
                                                 std::uint64_t step) noexcept;

  [[nodiscard]] MobileSensorBaseline ComputeMobileBaseline() const noexcept;
  [[nodiscard]] ConnectionType ResolveConnectionType() const noexcept;
  [[nodiscard]] MobileRadioGeneration ResolveMobileRadio() const noexcept;

  ProfileConfig config_;
  MobileSensorBaseline mobile_baseline_;
  std::unordered_map<OriginPermissionKey, PermissionState, OriginPermissionKeyHash>
      origin_overrides_;
};

}  // namespace prism::sensors

#endif  // PRISM_SENSORS_PRISM_SENSOR_PERMISSION_API_H_
