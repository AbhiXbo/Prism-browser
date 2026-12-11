// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_battery_gamepad_speech.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <numbers>
#include <sstream>
#include <utility>

namespace prism::fingerprint {
namespace {

constexpr uint64_t kBatteryDomainSalt = 0x9E3779B97F4A7C15ULL;
constexpr double kMobileBatteryFloor = 0.05;
constexpr double kDischargeTimeQuantumSec = 60.0;
constexpr double kMaxElapsedSeconds = 1.0e9;
constexpr std::size_t kMaxLocaleTagLength = 256U;

class SplitMix64 {
 public:
  explicit constexpr SplitMix64(uint64_t seed) noexcept : state_(seed) {}

  constexpr uint64_t NextU64() noexcept {
    uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }

  double NextUnitDouble() noexcept {
    return static_cast<double>(NextU64() >> 11) * (1.0 / 9007199254740992.0);
  }

  double NextRange(double lo, double hi) noexcept {
    return lo + (hi - lo) * NextUnitDouble();
  }

 private:
  uint64_t state_;
};

std::string EscapeJsString(std::string_view input) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(input.size() + 4);
  for (char raw : input) {
    const auto ch = static_cast<unsigned char>(raw);
    switch (ch) {
      case '\\':
        out += "\\\\";
        break;
      case '"':
        out += "\\\"";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (ch < 0x20U) {
          out += "\\u00";
          out.push_back(kHex[(ch >> 4U) & 0x0FU]);
          out.push_back(kHex[ch & 0x0FU]);
        } else {
          out.push_back(static_cast<char>(ch));
        }
        break;
    }
  }
  return out;
}

std::string FormatJsDouble(double value) {
  if (std::isinf(value)) {
    return value > 0.0 ? "Infinity" : "-Infinity";
  }
  if (std::isnan(value)) {
    return "NaN";
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::setprecision(6) << value;
  return oss.str();
}

std::string PrimaryLanguageSubtag(std::string_view normalized_bcp47) {
  const std::size_t dash = normalized_bcp47.find('-');
  if (dash == std::string_view::npos) {
    return std::string(normalized_bcp47);
  }
  return std::string(normalized_bcp47.substr(0, dash));
}

SpeechVoice MakeVoice(std::string name,
                      std::string lang,
                      bool local_service = true,
                      std::string voice_uri = {}) {
  SpeechVoice v;
  v.voice_uri = voice_uri.empty() ? name : std::move(voice_uri);
  v.name = std::move(name);
  v.lang = std::move(lang);
  v.local_service = local_service;
  v.is_default = false;
  return v;
}

void AssignSingleDefault(std::vector<SpeechVoice>& voices,
                         std::string_view target_locale,
                         std::string_view target_lang) {
  if (voices.empty()) {
    return;
  }
  for (auto& voice : voices) {
    voice.is_default = false;
  }

  for (auto& voice : voices) {
    if (voice.lang == target_locale) {
      voice.is_default = true;
      return;
    }
  }
  for (auto& voice : voices) {
    if (PrimaryLanguageSubtag(voice.lang) == target_lang) {
      voice.is_default = true;
      return;
    }
  }
  voices.front().is_default = true;
}

}  // namespace

ProfileConfig ProfileConfig::MakeCoherent(uint64_t seed,
                                          OperatingSystem os,
                                          std::string locale) {
  ProfileConfig cfg;
  cfg.profile_seed = seed;
  cfg.os = os;
  cfg.form_factor = (os == OperatingSystem::kAndroid)
                        ? DeviceFormFactor::kMobile
                        : DeviceFormFactor::kDesktop;
  cfg.locale = std::move(locale);
  cfg.gamepad_policy = GamepadSpoofPolicy::kEmptyFourSlots;
  cfg.speech_filter_mode = SpeechFilterMode::kLanguageFamily;
  return cfg;
}

std::string BatteryStatus::ToJsObjectLiteral() const {
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << "{charging:" << (charging ? "true" : "false")
      << ",chargingTime:" << FormatJsDouble(charging_time)
      << ",dischargingTime:" << FormatJsDouble(discharging_time) << ",level:";
  if (std::isfinite(level)) {
    oss << std::fixed << std::setprecision(2) << level;
  } else {
    oss << FormatJsDouble(level);
  }
  oss << "}";
  return oss.str();
}

BatterySpoofer::BatterySpoofer(uint64_t profile_seed,
                               DeviceFormFactor form_factor)
    : form_factor_(form_factor),
      session_start_(std::chrono::steady_clock::now()) {
  if (form_factor_ == DeviceFormFactor::kDesktop) {
    initial_level_ = 1.0;
    base_drain_per_sec_ = 0.0;
    ripple_amplitude_ = 0.0;
    ripple_omega_ = 0.0;
    ripple_phase_ = 0.0;
    return;
  }

  SplitMix64 rng(profile_seed ^ kBatteryDomainSalt);
  initial_level_ = rng.NextRange(0.42, 0.94);
  const double endurance_seconds = rng.NextRange(5.5 * 3600.0, 11.0 * 3600.0);
  base_drain_per_sec_ = 1.0 / endurance_seconds;
  ripple_amplitude_ = rng.NextRange(0.06, 0.14);
  const double cycle_seconds = rng.NextRange(20.0 * 60.0, 45.0 * 60.0);
  ripple_omega_ = (2.0 * std::numbers::pi) / cycle_seconds;
  ripple_phase_ = rng.NextRange(0.0, 2.0 * std::numbers::pi);
}

BatteryStatus BatterySpoofer::EvaluateAt(double elapsed_seconds) const {
  constexpr double kInf = std::numeric_limits<double>::infinity();

  if (form_factor_ == DeviceFormFactor::kDesktop ||
      !(ripple_omega_ > 0.0) || !(base_drain_per_sec_ > 0.0)) {
    return BatteryStatus{
        .charging = true,
        .charging_time = 0.0,
        .discharging_time = kInf,
        .level = 1.0,
    };
  }

  const double t = (std::isfinite(elapsed_seconds) && elapsed_seconds > 0.0)
                       ? std::min(elapsed_seconds, kMaxElapsedSeconds)
                       : 0.0;
  const double angle = ripple_omega_ * t + ripple_phase_;
  const double ripple_integral =
      (ripple_amplitude_ / ripple_omega_) *
      (std::sin(angle) - std::sin(ripple_phase_));
  const double drained = base_drain_per_sec_ * (t + ripple_integral);

  const double candidate_level = initial_level_ - drained;
  const double raw_level = std::isfinite(candidate_level)
                               ? std::clamp(candidate_level,
                                            kMobileBatteryFloor, 1.0)
                               : kMobileBatteryFloor;
  const double quantized_level = std::round(raw_level * 100.0) / 100.0;

  double instantaneous_drain =
      base_drain_per_sec_ * (1.0 + ripple_amplitude_ * std::cos(angle));
  if (!std::isfinite(instantaneous_drain) || instantaneous_drain <= 0.0) {
    instantaneous_drain = base_drain_per_sec_;
  }
  const double raw_remaining_sec = quantized_level / instantaneous_drain;
  const double quantized_remaining_sec =
      std::isfinite(raw_remaining_sec)
          ? std::max(kDischargeTimeQuantumSec,
                     std::round(raw_remaining_sec / kDischargeTimeQuantumSec) *
                         kDischargeTimeQuantumSec)
          : kDischargeTimeQuantumSec;

  return BatteryStatus{
      .charging = false,
      .charging_time = kInf,
      .discharging_time = quantized_remaining_sec,
      .level = quantized_level,
  };
}

BatteryStatus BatterySpoofer::QueryNow() const {
  const auto now = std::chrono::steady_clock::now();
  const std::chrono::duration<double> elapsed = now - session_start_;
  return EvaluateAt(elapsed.count());
}

GamepadSpoofer::GamepadSpoofer(GamepadSpoofPolicy policy) : policy_(policy) {}

GamepadSlotArray GamepadSpoofer::GetGamepads(
    const GamepadSlotArray* host_gamepads) const {
  GamepadSlotArray empty{};
  if (policy_ != GamepadSpoofPolicy::kPassthrough ||
      host_gamepads == nullptr) {
    return empty;
  }
  return *host_gamepads;
}

bool GamepadSpoofer::ShouldSuppressConnectionEvents() const noexcept {
  return policy_ != GamepadSpoofPolicy::kPassthrough;
}

std::size_t GamepadSpoofer::ConnectedCount(
    const GamepadSlotArray& slots) noexcept {
  std::size_t count = 0;
  for (const auto& slot : slots) {
    if (slot.has_value() && slot->connected) {
      ++count;
    }
  }
  return count;
}

std::string GamepadSpoofer::ToJsArrayLiteral(const GamepadSlotArray& slots) {
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << '[';
  for (std::size_t i = 0; i < slots.size(); ++i) {
    if (i > 0) {
      oss << ", ";
    }
    if (!slots[i].has_value()) {
      oss << "null";
      continue;
    }
    const GamepadSnapshot& gp = *slots[i];
    oss << "{id:\"" << EscapeJsString(gp.id) << "\",index:" << gp.index
        << ",connected:" << (gp.connected ? "true" : "false")
        << ",timestamp:" << FormatJsDouble(gp.timestamp_ms) << ",mapping:\""
        << EscapeJsString(gp.mapping) << "\",axes:[";
    for (std::size_t a = 0; a < gp.axes.size(); ++a) {
      if (a > 0) {
        oss << ',';
      }
      oss << FormatJsDouble(gp.axes[a]);
    }
    oss << "],buttons:[";
    for (std::size_t b = 0; b < gp.button_values.size(); ++b) {
      if (b > 0) {
        oss << ',';
      }
      oss << FormatJsDouble(gp.button_values[b]);
    }
    oss << "]}";
  }
  oss << ']';
  return oss.str();
}

std::string SpeechSynthesisSpoofer::NormalizeLocaleTag(
    std::string_view locale) {
  if (locale.empty() || locale.size() > kMaxLocaleTagLength) {
    return "en-US";
  }

  std::vector<std::string> parts;
  std::string current;
  for (char ch : locale) {
    if (ch == '-' || ch == '_') {
      if (!current.empty()) {
        parts.push_back(std::move(current));
        current.clear();
      }
    } else if (!std::isspace(static_cast<unsigned char>(ch))) {
      current.push_back(ch);
    }
  }
  if (!current.empty()) {
    parts.push_back(std::move(current));
  }
  if (parts.empty()) {
    return "en-US";
  }

  for (std::size_t i = 0; i < parts.size(); ++i) {
    auto& sub = parts[i];
    if (i == 0) {
      std::transform(sub.begin(), sub.end(), sub.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
      });
    } else if (sub.size() == 2) {
      std::transform(sub.begin(), sub.end(), sub.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
      });
    } else if (sub.size() == 4) {
      std::transform(sub.begin(), sub.end(), sub.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
      });
      sub[0] = static_cast<char>(
          std::toupper(static_cast<unsigned char>(sub[0])));
    } else {
      std::transform(sub.begin(), sub.end(), sub.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
      });
    }
  }

  std::string normalized;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    if (i > 0) {
      normalized.push_back('-');
    }
    normalized += parts[i];
  }
  return normalized;
}

std::vector<SpeechVoice> SpeechSynthesisSpoofer::FullCatalogForOs(
    OperatingSystem os) {
  switch (os) {
    case OperatingSystem::kWindows:
      return {
          MakeVoice("Microsoft David - English (United States)", "en-US"),
          MakeVoice("Microsoft Zira - English (United States)", "en-US"),
          MakeVoice("Microsoft Mark - English (United States)", "en-US"),
          MakeVoice("Microsoft George - English (United Kingdom)", "en-GB"),
          MakeVoice("Microsoft Hazel - English (United Kingdom)", "en-GB"),
          MakeVoice("Microsoft Susan - English (United Kingdom)", "en-GB"),
          MakeVoice("Microsoft Catherine - English (Australia)", "en-AU"),
          MakeVoice("Microsoft James - English (Australia)", "en-AU"),
          MakeVoice("Microsoft Heera - English (India)", "en-IN"),
          MakeVoice("Microsoft Ravi - English (India)", "en-IN"),
          MakeVoice("Microsoft Hedda - German (Germany)", "de-DE"),
          MakeVoice("Microsoft Stefan - German (Germany)", "de-DE"),
          MakeVoice("Microsoft Hortense - French (France)", "fr-FR"),
          MakeVoice("Microsoft Paul - French (France)", "fr-FR"),
          MakeVoice("Microsoft Helena - Spanish (Spain)", "es-ES"),
          MakeVoice("Microsoft Pablo - Spanish (Spain)", "es-ES"),
          MakeVoice("Microsoft Sabina - Spanish (Mexico)", "es-MX"),
          MakeVoice("Microsoft Haruka - Japanese (Japan)", "ja-JP"),
          MakeVoice("Microsoft Ayumi - Japanese (Japan)", "ja-JP"),
          MakeVoice("Microsoft Huihui - Chinese (Simplified, PRC)", "zh-CN"),
          MakeVoice("Microsoft Kangkang - Chinese (Simplified, PRC)", "zh-CN"),
          MakeVoice("Microsoft Heami - Korean (Korea)", "ko-KR"),
          MakeVoice("Microsoft Hemant - Hindi (India)", "hi-IN"),
          MakeVoice("Microsoft Kalpana - Hindi (India)", "hi-IN"),
          MakeVoice("Microsoft Maria - Portuguese (Brazil)", "pt-BR"),
          MakeVoice("Microsoft Elsa - Italian (Italy)", "it-IT"),
      };
    case OperatingSystem::kMacOS:
      return {
          MakeVoice("Samantha", "en-US"),
          MakeVoice("Alex", "en-US"),
          MakeVoice("Victoria", "en-US"),
          MakeVoice("Fred", "en-US"),
          MakeVoice("Daniel", "en-GB"),
          MakeVoice("Serena", "en-GB"),
          MakeVoice("Moira", "en-IE"),
          MakeVoice("Karen", "en-AU"),
          MakeVoice("Tessa", "en-ZA"),
          MakeVoice("Rishi", "en-IN"),
          MakeVoice("Anna", "de-DE"),
          MakeVoice("Thomas", "fr-FR"),
          MakeVoice("Amelie", "fr-CA"),
          MakeVoice("Monica", "es-ES"),
          MakeVoice("Paulina", "es-MX"),
          MakeVoice("Kyoko", "ja-JP"),
          MakeVoice("Tingting", "zh-CN"),
          MakeVoice("Yuna", "ko-KR"),
          MakeVoice("Lekha", "hi-IN"),
          MakeVoice("Luciana", "pt-BR"),
          MakeVoice("Alice", "it-IT"),
      };
    case OperatingSystem::kUbuntu:
      return {
          MakeVoice("English (America)", "en-US"),
          MakeVoice("English (Great Britain)", "en-GB"),
          MakeVoice("English (Scotland)", "en-GB"),
          MakeVoice("English (Lancaster)", "en-GB"),
          MakeVoice("English (West Indies)", "en-029"),
          MakeVoice("German", "de-DE"),
          MakeVoice("French (France)", "fr-FR"),
          MakeVoice("French (Belgium)", "fr-BE"),
          MakeVoice("Spanish (Spain)", "es-ES"),
          MakeVoice("Spanish (Latin America)", "es-419"),
          MakeVoice("Hindi", "hi-IN"),
          MakeVoice("Japanese", "ja-JP"),
          MakeVoice("Chinese (Mandarin)", "zh-CN"),
          MakeVoice("Korean", "ko-KR"),
          MakeVoice("Portuguese (Brazil)", "pt-BR"),
          MakeVoice("Italian", "it-IT"),
      };
    case OperatingSystem::kAndroid:
      return {
          MakeVoice("Google US English", "en-US", true),
          MakeVoice("Google UK English Female", "en-GB", true),
          MakeVoice("Google UK English Male", "en-GB", true),
          MakeVoice("Google English (India)", "en-IN", true),
          MakeVoice("Google Deutsch", "de-DE", true),
          MakeVoice("Google français", "fr-FR", true),
          MakeVoice("Google español", "es-ES", true),
          MakeVoice("Google español de Estados Unidos", "es-US", true),
          MakeVoice("Google हिन्दी", "hi-IN", true),
          MakeVoice("Google 日本語", "ja-JP", true),
          MakeVoice("Google 普通话（中国大陆）", "zh-CN", true),
          MakeVoice("Google 한국의", "ko-KR", true),
          MakeVoice("Google português do Brasil", "pt-BR", true),
          MakeVoice("Google italiano", "it-IT", true),
      };
  }
  return {};
}

SpeechSynthesisSpoofer::SpeechSynthesisSpoofer(OperatingSystem os,
                                               std::string locale,
                                               SpeechFilterMode filter_mode)
    : os_(os),
      normalized_locale_(NormalizeLocaleTag(locale)),
      filter_mode_(filter_mode) {
  const std::vector<SpeechVoice> catalog = FullCatalogForOs(os_);
  const std::string primary_lang = PrimaryLanguageSubtag(normalized_locale_);

  if (filter_mode_ == SpeechFilterMode::kFullOsCatalog) {
    voices_ = catalog;
    AssignSingleDefault(voices_, normalized_locale_, primary_lang);
    return;
  }

  std::vector<SpeechVoice> exact_matches;
  std::vector<SpeechVoice> sibling_matches;

  for (const auto& voice : catalog) {
    if (voice.lang == normalized_locale_) {
      exact_matches.push_back(voice);
    } else if (PrimaryLanguageSubtag(voice.lang) == primary_lang) {
      sibling_matches.push_back(voice);
    }
  }

  if (filter_mode_ == SpeechFilterMode::kExactLocaleOnly) {
    if (!exact_matches.empty()) {
      voices_ = std::move(exact_matches);
    } else if (!sibling_matches.empty()) {
      voices_ = std::move(sibling_matches);
    }
  } else {
    voices_.reserve(exact_matches.size() + sibling_matches.size());
    voices_.insert(voices_.end(), exact_matches.begin(), exact_matches.end());
    voices_.insert(voices_.end(), sibling_matches.begin(),
                   sibling_matches.end());
  }

  if (voices_.empty()) {
    for (const auto& voice : catalog) {
      if (voice.lang == "en-US") {
        voices_.push_back(voice);
      }
    }
    if (voices_.empty() && !catalog.empty()) {
      voices_.push_back(catalog.front());
    }
  }

  AssignSingleDefault(voices_, normalized_locale_, primary_lang);
}

std::string SpeechSynthesisSpoofer::ToJsArrayLiteral() const {
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << '[';
  for (std::size_t i = 0; i < voices_.size(); ++i) {
    if (i > 0) {
      oss << ", ";
    }
    const SpeechVoice& v = voices_[i];
    oss << "{voiceURI:\"" << EscapeJsString(v.voice_uri) << "\",name:\""
        << EscapeJsString(v.name) << "\",lang:\"" << EscapeJsString(v.lang)
        << "\",localService:" << (v.local_service ? "true" : "false")
        << ",default:" << (v.is_default ? "true" : "false") << "}";
  }
  oss << ']';
  return oss.str();
}

SecondarySurfaceSpoofer::SecondarySurfaceSpoofer(ProfileConfig config)
    : config_(std::move(config)),
      battery_(config_.profile_seed, config_.form_factor),
      gamepad_(config_.gamepad_policy),
      speech_(config_.os, config_.locale, config_.speech_filter_mode) {}

}  // namespace prism::fingerprint
