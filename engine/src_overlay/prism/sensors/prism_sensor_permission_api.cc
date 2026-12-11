// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_sensor_permission_api.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>

namespace prism::sensors {

namespace {

constexpr double kStandardGravity = 9.80665;
constexpr double kTwoPi = 2.0 * std::numbers::pi_v<double>;

constexpr std::uint64_t kTagBaselinePitch = 0xA101ULL;
constexpr std::uint64_t kTagBaselineRoll = 0xA102ULL;
constexpr std::uint64_t kTagBaselineLux = 0xA103ULL;
constexpr std::uint64_t kTagGyroPhaseX = 0xA104ULL;
constexpr std::uint64_t kTagGyroPhaseY = 0xA105ULL;
constexpr std::uint64_t kTagGyroPhaseZ = 0xA106ULL;

constexpr std::uint64_t kTagAccelJitterX = 0xB201ULL;
constexpr std::uint64_t kTagAccelJitterY = 0xB202ULL;
constexpr std::uint64_t kTagAccelJitterZ = 0xB203ULL;

constexpr std::uint64_t kTagGyroJitterX = 0xC301ULL;
constexpr std::uint64_t kTagGyroJitterY = 0xC302ULL;
constexpr std::uint64_t kTagGyroJitterZ = 0xC303ULL;

constexpr std::uint64_t kTagAmbientJitter = 0xD401ULL;

constexpr std::uint64_t kTagNetMedium = 0xE501ULL;
constexpr std::uint64_t kTagNetRadio = 0xE502ULL;
constexpr std::uint64_t kTagNetRttJitter = 0xE503ULL;
constexpr std::uint64_t kTagNetDownlink = 0xE504ULL;

[[nodiscard]] std::uint32_t QuantizeRttMs(double raw_rtt_ms) noexcept {
  if (!std::isfinite(raw_rtt_ms)) {
    return 50U;
  }
  const double clamped = std::clamp(raw_rtt_ms, 25.0, 3000.0);
  const auto bucketed =
      static_cast<std::uint32_t>(std::llround(clamped / 50.0) * 50LL);
  return std::clamp(bucketed, 50U, 3000U);
}

[[nodiscard]] double QuantizeDownlinkMbps(double raw_mbps,
                                          bool apply_chromium_cap) noexcept {
  if (!std::isfinite(raw_mbps)) {
    return 0.05;
  }
  const double upper = apply_chromium_cap ? 10.0 : 1000.0;
  const double clamped = std::clamp(raw_mbps, 0.05, upper);
  return std::round(clamped * 20.0) / 20.0;
}

[[nodiscard]] EffectiveConnectionType ClassifyEffectiveType(
    std::uint32_t rtt_ms,
    double downlink_mbps) noexcept {
  if (!std::isfinite(downlink_mbps) || rtt_ms >= 1400U || downlink_mbps <= 0.05) {
    return EffectiveConnectionType::kSlow2G;
  }
  if (rtt_ms >= 400U || downlink_mbps <= 0.15) {
    return EffectiveConnectionType::k2G;
  }
  if (rtt_ms >= 200U || downlink_mbps <= 0.70) {
    return EffectiveConnectionType::k3G;
  }
  return EffectiveConnectionType::k4G;
}

[[nodiscard]] bool EqualsAsciiIgnoreCase(std::string_view lhs,
                                         std::string_view rhs) noexcept {
  if (lhs.size() != rhs.size()) {
    return false;
  }
  for (std::size_t i = 0; i < lhs.size(); ++i) {
    unsigned char a = static_cast<unsigned char>(lhs[i]);
    unsigned char b = static_cast<unsigned char>(rhs[i]);
    if (a >= 'A' && a <= 'Z') {
      a = static_cast<unsigned char>(a - 'A' + 'a');
    }
    if (b >= 'A' && b <= 'Z') {
      b = static_cast<unsigned char>(b - 'A' + 'a');
    }
    if (a != b) {
      return false;
    }
  }
  return true;
}

}  // namespace

std::string_view ToString(PermissionName permission) noexcept {
  switch (permission) {
    case PermissionName::kNotifications:
      return "notifications";
    case PermissionName::kGeolocation:
      return "geolocation";
    case PermissionName::kCamera:
      return "camera";
    case PermissionName::kMicrophone:
      return "microphone";
    case PermissionName::kClipboardRead:
      return "clipboard-read";
  }
  return "unknown";
}

std::optional<PermissionName> ParsePermissionName(
    std::string_view name) noexcept {
  if (name == "notifications") return PermissionName::kNotifications;
  if (name == "geolocation") return PermissionName::kGeolocation;
  if (name == "camera") return PermissionName::kCamera;
  if (name == "microphone") return PermissionName::kMicrophone;
  if (name == "clipboard-read") return PermissionName::kClipboardRead;
  return std::nullopt;
}

std::string_view ToString(PermissionState state) noexcept {
  switch (state) {
    case PermissionState::kGranted:
      return "granted";
    case PermissionState::kDenied:
      return "denied";
    case PermissionState::kPrompt:
      return "prompt";
  }
  return "denied";
}

std::string_view ToString(ConnectionType type) noexcept {
  switch (type) {
    case ConnectionType::kEthernet:
      return "ethernet";
    case ConnectionType::kWifi:
      return "wifi";
    case ConnectionType::kCellular:
      return "cellular";
    case ConnectionType::kNone:
      return "none";
    case ConnectionType::kUnknown:
      return "unknown";
  }
  return "unknown";
}

std::string_view ToString(EffectiveConnectionType effective_type) noexcept {
  switch (effective_type) {
    case EffectiveConnectionType::kSlow2G:
      return "slow-2g";
    case EffectiveConnectionType::k2G:
      return "2g";
    case EffectiveConnectionType::k3G:
      return "3g";
    case EffectiveConnectionType::k4G:
      return "4g";
  }
  return "4g";
}

std::string_view ToString(OsPlatform platform) noexcept {
  switch (platform) {
    case OsPlatform::kWindows:
      return "windows";
    case OsPlatform::kMacOS:
      return "macos";
    case OsPlatform::kLinux:
      return "linux";
    case OsPlatform::kAndroid:
      return "android";
    case OsPlatform::kIOS:
      return "ios";
  }
  return "unknown";
}

int ClampMaxTouchPointsForOs(const std::string& os_family,
                             int raw_points) noexcept {
  if (EqualsAsciiIgnoreCase(os_family, "android")) {
    return (raw_points > 0) ? 5 : 0;
  }
  if (EqualsAsciiIgnoreCase(os_family, "macos") ||
      EqualsAsciiIgnoreCase(os_family, "linux")) {
    return 0;
  }
  if (EqualsAsciiIgnoreCase(os_family, "windows")) {
    return (raw_points > 0) ? 10 : 0;
  }
  return 0;
}

bool IsMotionSensorAllowedByProfile(const std::string& os_family,
                                    bool explicit_opt_in) noexcept {
  return explicit_opt_in && EqualsAsciiIgnoreCase(os_family, "android");
}

std::size_t PrismSensorPermissionApi::OriginPermissionKeyHash::operator()(
    const OriginPermissionKey& key) const noexcept {
  const std::size_t h1 = std::hash<std::string>{}(key.origin);
  const std::size_t h2 =
      std::hash<std::uint8_t>{}(static_cast<std::uint8_t>(key.permission));
  return h1 ^ (h2 + 0x9e3779b97f4a7c15ULL + (h1 << 6U) + (h1 >> 2U));
}

PrismSensorPermissionApi::PrismSensorPermissionApi(const ProfileConfig& config)
    : config_(config), mobile_baseline_(ComputeMobileBaseline()) {}

void PrismSensorPermissionApi::UpdateProxyMetrics(
    std::uint32_t proxy_latency_ms,
    double proxy_downlink_mbps) noexcept {
  config_.proxy_latency_ms = proxy_latency_ms;
  config_.proxy_downlink_mbps = proxy_downlink_mbps;
}

std::uint64_t PrismSensorPermissionApi::SplitMix64(std::uint64_t x) noexcept {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31U);
}

double PrismSensorPermissionApi::HashToUnitUnsigned(
    std::uint64_t seed,
    std::uint64_t domain_tag,
    std::uint64_t step) noexcept {
  const std::uint64_t mixed =
      SplitMix64(seed ^ SplitMix64(domain_tag ^ SplitMix64(step)));
  constexpr double kInvTwoPow53 = 1.0 / 9007199254740992.0;
  return static_cast<double>(mixed >> 11U) * kInvTwoPow53;
}

double PrismSensorPermissionApi::HashToUnitSigned(
    std::uint64_t seed,
    std::uint64_t domain_tag,
    std::uint64_t step) noexcept {
  return (HashToUnitUnsigned(seed, domain_tag, step) * 2.0) - 1.0;
}

PrismSensorPermissionApi::MobileSensorBaseline
PrismSensorPermissionApi::ComputeMobileBaseline() const noexcept {
  MobileSensorBaseline baseline{};
  const double pitch_deg =
      22.0 + 30.0 * HashToUnitUnsigned(config_.profile_seed, kTagBaselinePitch, 0ULL);
  const double roll_deg =
      4.0 * HashToUnitSigned(config_.profile_seed, kTagBaselineRoll, 0ULL);

  constexpr double kDegToRad = std::numbers::pi_v<double> / 180.0;
  const double pitch = pitch_deg * kDegToRad;
  const double roll = roll_deg * kDegToRad;

  baseline.gravity_x = kStandardGravity * std::sin(roll);
  baseline.gravity_y = kStandardGravity * std::sin(pitch) * std::cos(roll);
  baseline.gravity_z = kStandardGravity * std::cos(pitch) * std::cos(roll);

  baseline.gyro_phase_x =
      kTwoPi * HashToUnitUnsigned(config_.profile_seed, kTagGyroPhaseX, 0ULL);
  baseline.gyro_phase_y =
      kTwoPi * HashToUnitUnsigned(config_.profile_seed, kTagGyroPhaseY, 0ULL);
  baseline.gyro_phase_z =
      kTwoPi * HashToUnitUnsigned(config_.profile_seed, kTagGyroPhaseZ, 0ULL);

  baseline.ambient_lux_base =
      140.0 + 280.0 * HashToUnitUnsigned(config_.profile_seed, kTagBaselineLux, 0ULL);
  return baseline;
}

void PrismSensorPermissionApi::SetOriginPermissionOverride(
    std::string_view origin,
    PermissionName permission,
    PermissionState state) {
  OriginPermissionKey key{std::string(origin), permission};
  origin_overrides_[std::move(key)] = state;
}

void PrismSensorPermissionApi::ClearOriginPermissionOverrides() noexcept {
  origin_overrides_.clear();
}

PermissionQueryResult PrismSensorPermissionApi::QueryPermission(
    const PermissionQueryRequest& request) const {
  PermissionQueryResult result{};
  result.permission = request.permission;
  result.permission_name = ToString(request.permission);

  if (!request.is_secure_context) {
    result.state = PermissionState::kDenied;
    result.state_string = ToString(result.state);
    result.reason = "insecure_context";
    return result;
  }

  if (request.permission == PermissionName::kCamera && !config_.has_camera) {
    result.state = PermissionState::kDenied;
    result.state_string = ToString(result.state);
    result.reason = "hardware_absent";
    return result;
  }
  if (request.permission == PermissionName::kMicrophone && !config_.has_microphone) {
    result.state = PermissionState::kDenied;
    result.state_string = ToString(result.state);
    result.reason = "hardware_absent";
    return result;
  }

  if (!request.origin.empty()) {
    const OriginPermissionKey lookup{std::string(request.origin), request.permission};
    if (const auto it = origin_overrides_.find(lookup); it != origin_overrides_.end()) {
      if (config_.privacy_policy == PrivacyPolicyTier::kStrict &&
          it->second == PermissionState::kGranted) {
        result.state = PermissionState::kDenied;
        result.state_string = ToString(result.state);
        result.reason = "strict_policy_override_blocked";
        return result;
      }
      result.state = it->second;
      result.state_string = ToString(result.state);
      result.reason = "origin_override";
      return result;
    }
  }

  result.state = PermissionState::kDenied;
  result.reason = "policy_unknown";
  switch (config_.privacy_policy) {
    case PrivacyPolicyTier::kStandard:
      result.state = PermissionState::kPrompt;
      result.reason = "policy_standard";
      break;
    case PrivacyPolicyTier::kBalanced:
      if (request.permission == PermissionName::kNotifications ||
          request.permission == PermissionName::kClipboardRead) {
        result.state = PermissionState::kDenied;
        result.reason = "policy_balanced_denied";
      } else {
        result.state = PermissionState::kPrompt;
        result.reason = "policy_balanced_prompt";
      }
      break;
    case PrivacyPolicyTier::kStrict:
      result.state = PermissionState::kDenied;
      result.reason = "policy_strict";
      break;
  }

  result.state_string = ToString(result.state);
  return result;
}

std::optional<PermissionQueryResult>
PrismSensorPermissionApi::QueryPermissionByName(
    std::string_view permission_name,
    std::string_view origin,
    bool is_secure_context) const {
  const auto parsed = ParsePermissionName(permission_name);
  if (!parsed.has_value()) {
    return std::nullopt;
  }
  return QueryPermission(PermissionQueryRequest{*parsed, origin, is_secure_context});
}

bool PrismSensorPermissionApi::IsSensorExposed(SensorType /*sensor*/) const noexcept {
  if (config_.force_suppress_sensors) {
    return false;
  }
  return IsMobilePlatform(config_.os_platform);
}

SensorReadResult<Vec3Reading> PrismSensorPermissionApi::ReadAccelerometer(
    std::uint64_t timestamp_ms) const noexcept {
  SensorReadResult<Vec3Reading> result{};
  if (!IsSensorExposed(SensorType::kAccelerometer)) {
    result.available = false;
    result.suppressed = true;
    result.error_name = "NotAllowedError";
    return result;
  }

  const double t_sec = static_cast<double>(timestamp_ms) * 0.001;
  const std::uint64_t frame = timestamp_ms / 20ULL;

  const double tremor_x =
      0.014 * std::sin(kTwoPi * 1.15 * t_sec + mobile_baseline_.gyro_phase_x);
  const double tremor_y =
      0.018 * std::sin(kTwoPi * 1.45 * t_sec + mobile_baseline_.gyro_phase_y);
  const double tremor_z =
      0.012 * std::sin(kTwoPi * 1.75 * t_sec + mobile_baseline_.gyro_phase_z);

  const double noise_x =
      0.011 * HashToUnitSigned(config_.profile_seed, kTagAccelJitterX, frame);
  const double noise_y =
      0.011 * HashToUnitSigned(config_.profile_seed, kTagAccelJitterY, frame);
  const double noise_z =
      0.011 * HashToUnitSigned(config_.profile_seed, kTagAccelJitterZ, frame);

  result.available = true;
  result.suppressed = false;
  result.reading = Vec3Reading{
      .x = mobile_baseline_.gravity_x + tremor_x + noise_x,
      .y = mobile_baseline_.gravity_y + tremor_y + noise_y,
      .z = mobile_baseline_.gravity_z + tremor_z + noise_z,
      .timestamp_ms = timestamp_ms,
  };
  return result;
}

SensorReadResult<Vec3Reading> PrismSensorPermissionApi::ReadGyroscope(
    std::uint64_t timestamp_ms) const noexcept {
  SensorReadResult<Vec3Reading> result{};
  if (!IsSensorExposed(SensorType::kGyroscope)) {
    result.available = false;
    result.suppressed = true;
    result.error_name = "NotAllowedError";
    return result;
  }

  const double t_sec = static_cast<double>(timestamp_ms) * 0.001;
  const std::uint64_t frame = timestamp_ms / 20ULL;

  const double drift_x =
      0.0018 * std::cos(kTwoPi * 0.85 * t_sec + mobile_baseline_.gyro_phase_x);
  const double drift_y =
      0.0021 * std::cos(kTwoPi * 1.10 * t_sec + mobile_baseline_.gyro_phase_y);
  const double drift_z =
      0.0015 * std::cos(kTwoPi * 0.95 * t_sec + mobile_baseline_.gyro_phase_z);

  const double noise_x =
      0.0014 * HashToUnitSigned(config_.profile_seed, kTagGyroJitterX, frame);
  const double noise_y =
      0.0014 * HashToUnitSigned(config_.profile_seed, kTagGyroJitterY, frame);
  const double noise_z =
      0.0014 * HashToUnitSigned(config_.profile_seed, kTagGyroJitterZ, frame);

  result.available = true;
  result.suppressed = false;
  result.reading = Vec3Reading{
      .x = drift_x + noise_x,
      .y = drift_y + noise_y,
      .z = drift_z + noise_z,
      .timestamp_ms = timestamp_ms,
  };
  return result;
}

SensorReadResult<AmbientLightReading> PrismSensorPermissionApi::ReadAmbientLight(
    std::uint64_t timestamp_ms) const noexcept {
  SensorReadResult<AmbientLightReading> result{};
  if (!IsSensorExposed(SensorType::kAmbientLight)) {
    result.available = false;
    result.suppressed = true;
    result.error_name = "NotAllowedError";
    return result;
  }

  const double t_sec = static_cast<double>(timestamp_ms) * 0.001;
  const std::uint64_t frame = timestamp_ms / 250ULL;

  const double slow_wave =
      1.8 * std::sin(kTwoPi * 0.08 * t_sec + mobile_baseline_.gyro_phase_x);
  const double micro_noise =
      1.5 * HashToUnitSigned(config_.profile_seed, kTagAmbientJitter, frame);

  const double raw_lux =
      std::max(0.0, mobile_baseline_.ambient_lux_base + slow_wave + micro_noise);

  result.available = true;
  result.suppressed = false;
  result.reading = AmbientLightReading{
      .illuminance_lux = std::round(raw_lux),
      .timestamp_ms = timestamp_ms,
  };
  return result;
}

ConnectionType PrismSensorPermissionApi::ResolveConnectionType() const noexcept {
  if (!config_.is_online) {
    return ConnectionType::kNone;
  }
  if (IsMobilePlatform(config_.os_platform)) {
    return ConnectionType::kCellular;
  }
  switch (config_.desktop_medium) {
    case DesktopNetworkMedium::kEthernet:
      return ConnectionType::kEthernet;
    case DesktopNetworkMedium::kWifi:
      return ConnectionType::kWifi;
    case DesktopNetworkMedium::kAuto: {
      const double r =
          HashToUnitUnsigned(config_.profile_seed, kTagNetMedium, 0ULL);
      const double wifi_threshold =
          (config_.os_platform == OsPlatform::kMacOS) ? 0.80 : 0.45;
      return (r < wifi_threshold) ? ConnectionType::kWifi
                                  : ConnectionType::kEthernet;
    }
  }
  return ConnectionType::kEthernet;
}

MobileRadioGeneration PrismSensorPermissionApi::ResolveMobileRadio() const noexcept {
  if (config_.mobile_radio != MobileRadioGeneration::kAuto) {
    return config_.mobile_radio;
  }
  const double r = HashToUnitUnsigned(config_.profile_seed, kTagNetRadio, 0ULL);
  return (r < 0.65) ? MobileRadioGeneration::k5G : MobileRadioGeneration::k4G;
}

NetworkConnectionState PrismSensorPermissionApi::SynthesizeNetworkConnection()
    const noexcept {
  NetworkConnectionState state{};
  state.save_data = config_.save_data_enabled;
  state.type = ResolveConnectionType();

  if (!config_.is_online || state.type == ConnectionType::kNone) {
    state.effective_type = EffectiveConnectionType::k4G;
    state.downlink_mbps = 0.0;
    state.rtt_ms = 0U;
    return state;
  }

  const double jitter =
      10.0 * HashToUnitSigned(config_.profile_seed, kTagNetRttJitter, 0ULL);
  const double base_rtt = static_cast<double>(config_.proxy_latency_ms) + jitter;
  state.rtt_ms = config_.chromium_network_quantization
                     ? QuantizeRttMs(base_rtt)
                     : static_cast<std::uint32_t>(std::clamp(base_rtt, 10.0, 3000.0));

  double raw_downlink = config_.proxy_downlink_mbps;
  if (!std::isfinite(raw_downlink) || raw_downlink <= 0.0) {
    const double dl_var =
        HashToUnitUnsigned(config_.profile_seed, kTagNetDownlink, 0ULL);
    if (state.type == ConnectionType::kCellular) {
      const auto radio = ResolveMobileRadio();
      state.radio_generation = (radio == MobileRadioGeneration::k5G) ? "5g" : "4g";
      raw_downlink = (radio == MobileRadioGeneration::k5G)
                         ? (8.0 + 4.0 * dl_var)
                         : (3.5 + 4.5 * dl_var);
    } else if (state.type == ConnectionType::kWifi) {
      raw_downlink = 7.5 + 4.5 * dl_var;
    } else {
      raw_downlink = 9.5 + 2.5 * dl_var;
    }
    if (state.rtt_ms >= 250U) {
      raw_downlink *= 0.4;
    }
  } else if (state.type == ConnectionType::kCellular) {
    const auto radio = ResolveMobileRadio();
    state.radio_generation = (radio == MobileRadioGeneration::k5G) ? "5g" : "4g";
  }

  state.downlink_mbps =
      QuantizeDownlinkMbps(raw_downlink, config_.chromium_network_quantization);
  state.effective_type = ClassifyEffectiveType(state.rtt_ms, state.downlink_mbps);
  return state;
}

std::string PrismSensorPermissionApi::SynthesizeNetworkConnectionJson() const {
  const auto st = SynthesizeNetworkConnection();
  char buf[256];
  const int n = std::snprintf(
      buf, sizeof(buf),
      "{\"effectiveType\":\"%.*s\",\"downlink\":%.2f,\"rtt\":%u,\"saveData\":%s,\"type\":\"%.*s\"}",
      static_cast<int>(ToString(st.effective_type).size()),
      ToString(st.effective_type).data(),
      st.downlink_mbps,
      st.rtt_ms,
      st.save_data ? "true" : "false",
      static_cast<int>(ToString(st.type).size()),
      ToString(st.type).data());
  return (n > 0 && static_cast<std::size_t>(n) < sizeof(buf))
             ? std::string(buf, static_cast<std::size_t>(n))
             : "{}";
}

}  // namespace prism::sensors
