// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_FINGERPRINT_BATTERY_GAMEPAD_SPEECH_H_
#define PRISM_FINGERPRINT_BATTERY_GAMEPAD_SPEECH_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::fingerprint {

inline constexpr std::string_view kPrismModuleVersion = "7.0.0-wave4";
inline constexpr std::size_t kGamepadSlotCount = 4;

enum class OperatingSystem {
  kWindows,
  kMacOS,
  kUbuntu,
  kAndroid,
};

enum class DeviceFormFactor {
  kDesktop,
  kMobile,
};

enum class GamepadSpoofPolicy {
  kEmptyFourSlots,
  kPassthrough,
};

enum class SpeechFilterMode {
  kLanguageFamily,
  kExactLocaleOnly,
  kFullOsCatalog,
};

struct ProfileConfig {
  uint64_t profile_seed = 0;
  OperatingSystem os = OperatingSystem::kWindows;
  DeviceFormFactor form_factor = DeviceFormFactor::kDesktop;
  std::string locale = "en-US";
  GamepadSpoofPolicy gamepad_policy = GamepadSpoofPolicy::kEmptyFourSlots;
  SpeechFilterMode speech_filter_mode = SpeechFilterMode::kLanguageFamily;

  static ProfileConfig MakeCoherent(uint64_t seed,
                                    OperatingSystem os,
                                    std::string locale = "en-US");
};

struct BatteryStatus {
  bool charging = true;
  double charging_time = 0.0;
  double discharging_time = 0.0;
  double level = 1.0;

  [[nodiscard]] std::string ToJsObjectLiteral() const;
};

class BatterySpoofer {
 public:
  BatterySpoofer(uint64_t profile_seed, DeviceFormFactor form_factor);

  [[nodiscard]] BatteryStatus EvaluateAt(double elapsed_seconds) const;
  [[nodiscard]] BatteryStatus QueryNow() const;

  [[nodiscard]] DeviceFormFactor form_factor() const noexcept {
    return form_factor_;
  }
  [[nodiscard]] double initial_level() const noexcept { return initial_level_; }
  [[nodiscard]] double base_drain_per_second() const noexcept {
    return base_drain_per_sec_;
  }

 private:
  DeviceFormFactor form_factor_;
  std::chrono::steady_clock::time_point session_start_;
  double initial_level_ = 1.0;
  double base_drain_per_sec_ = 0.0;
  double ripple_amplitude_ = 0.0;
  double ripple_omega_ = 0.0;
  double ripple_phase_ = 0.0;
};

struct GamepadSnapshot {
  std::string id;
  std::uint32_t index = 0;
  bool connected = false;
  double timestamp_ms = 0.0;
  std::string mapping;
  std::vector<double> axes;
  std::vector<double> button_values;
};

using GamepadSlotArray =
    std::array<std::optional<GamepadSnapshot>, kGamepadSlotCount>;

class GamepadSpoofer {
 public:
  explicit GamepadSpoofer(
      GamepadSpoofPolicy policy = GamepadSpoofPolicy::kEmptyFourSlots);

  [[nodiscard]] GamepadSlotArray GetGamepads(
      const GamepadSlotArray* host_gamepads = nullptr) const;

  [[nodiscard]] bool ShouldSuppressConnectionEvents() const noexcept;
  [[nodiscard]] GamepadSpoofPolicy policy() const noexcept { return policy_; }

  [[nodiscard]] static std::size_t ConnectedCount(
      const GamepadSlotArray& slots) noexcept;
  [[nodiscard]] static std::string ToJsArrayLiteral(
      const GamepadSlotArray& slots);

 private:
  GamepadSpoofPolicy policy_;
};

struct SpeechVoice {
  std::string voice_uri;
  std::string name;
  std::string lang;
  bool local_service = true;
  bool is_default = false;
};

class SpeechSynthesisSpoofer {
 public:
  SpeechSynthesisSpoofer(
      OperatingSystem os,
      std::string locale,
      SpeechFilterMode filter_mode = SpeechFilterMode::kLanguageFamily);

  [[nodiscard]] const std::vector<SpeechVoice>& GetVoices() const noexcept {
    return voices_;
  }
  [[nodiscard]] OperatingSystem os() const noexcept { return os_; }
  [[nodiscard]] const std::string& normalized_locale() const noexcept {
    return normalized_locale_;
  }

  [[nodiscard]] std::string ToJsArrayLiteral() const;

  [[nodiscard]] static std::vector<SpeechVoice> FullCatalogForOs(
      OperatingSystem os);
  [[nodiscard]] static std::string NormalizeLocaleTag(std::string_view locale);

 private:
  OperatingSystem os_;
  std::string normalized_locale_;
  SpeechFilterMode filter_mode_;
  std::vector<SpeechVoice> voices_;
};

class SecondarySurfaceSpoofer {
 public:
  explicit SecondarySurfaceSpoofer(ProfileConfig config);

  [[nodiscard]] const ProfileConfig& config() const noexcept { return config_; }
  [[nodiscard]] const BatterySpoofer& battery() const noexcept {
    return battery_;
  }
  [[nodiscard]] const GamepadSpoofer& gamepad() const noexcept {
    return gamepad_;
  }
  [[nodiscard]] const SpeechSynthesisSpoofer& speech() const noexcept {
    return speech_;
  }

 private:
  ProfileConfig config_;
  BatterySpoofer battery_;
  GamepadSpoofer gamepad_;
  SpeechSynthesisSpoofer speech_;
};

}  // namespace prism::fingerprint

#endif  // PRISM_FINGERPRINT_BATTERY_GAMEPAD_SPEECH_H_
