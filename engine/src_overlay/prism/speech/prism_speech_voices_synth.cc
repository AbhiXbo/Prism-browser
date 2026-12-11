// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_speech_voices_synth.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::speech {

namespace {

struct StaticVoiceTemplate {
  std::string_view voice_uri;
  std::string_view name;
  std::string_view lang;
  bool local_service;
  bool core_voice;
};

class SplitMix64 {
 public:
  explicit constexpr SplitMix64(std::uint64_t seed) noexcept : state_(seed) {}

  [[nodiscard]] constexpr std::uint64_t Next() noexcept {
    std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31U);
  }

  [[nodiscard]] constexpr std::uint64_t NextBounded(std::uint64_t bound) noexcept {
    if (bound <= 1U) {
      return 0U;
    }
    const std::uint64_t threshold = (~bound + 1U) % bound;
    for (;;) {
      const std::uint64_t r = Next();
      if (r >= threshold) {
        return r % bound;
      }
    }
  }

 private:
  std::uint64_t state_;
};

[[nodiscard]] constexpr std::uint64_t MixPlatformSeed(
    OsPlatform platform, std::uint64_t seed, std::uint64_t domain_tag) noexcept {
  const std::uint64_t plat = static_cast<std::uint64_t>(platform) + 1ULL;
  return seed ^ (plat * 0xD6E8FEB86659FD93ULL) ^ domain_tag;
}

[[nodiscard]] constexpr bool IsAsciiSpace(char c) noexcept {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' ||
         c == '\v';
}

[[nodiscard]] constexpr char AsciiToLower(char c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

[[nodiscard]] constexpr char AsciiToUpper(char c) noexcept {
  return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
}

[[nodiscard]] std::string ToLowerCopy(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) out.push_back(AsciiToLower(c));
  return out;
}

[[nodiscard]] std::string ToUpperCopy(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) out.push_back(AsciiToUpper(c));
  return out;
}

[[nodiscard]] std::string ToTitleCopy(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size(); ++i) {
    out.push_back(i == 0 ? AsciiToUpper(s[i]) : AsciiToLower(s[i]));
  }
  return out;
}

constexpr std::array<StaticVoiceTemplate, 18> kWindowsVoices = {{
    {"Microsoft David - English (United States)", "Microsoft David - English (United States)", "en-US", true, true},
    {"Microsoft Mark - English (United States)", "Microsoft Mark - English (United States)", "en-US", true, true},
    {"Microsoft Zira - English (United States)", "Microsoft Zira - English (United States)", "en-US", true, true},
    {"Microsoft George - English (United Kingdom)", "Microsoft George - English (United Kingdom)", "en-GB", true, true},
    {"Microsoft Hazel - English (United Kingdom)", "Microsoft Hazel - English (United Kingdom)", "en-GB", true, false},
    {"Microsoft Heera - English (India)", "Microsoft Heera - English (India)", "en-IN", true, true},
    {"Microsoft Catherine - English (Australia)", "Microsoft Catherine - English (Australia)", "en-AU", true, true},
    {"Microsoft Hedda - German (Germany)", "Microsoft Hedda - German (Germany)", "de-DE", true, true},
    {"Microsoft Hortense - French (France)", "Microsoft Hortense - French (France)", "fr-FR", true, true},
    {"Microsoft Helena - Spanish (Spain)", "Microsoft Helena - Spanish (Spain)", "es-ES", true, true},
    {"Microsoft Haruka - Japanese (Japan)", "Microsoft Haruka - Japanese (Japan)", "ja-JP", true, true},
    {"Microsoft Huihui - Chinese (Simplified, PRC)", "Microsoft Huihui - Chinese (Simplified, PRC)", "zh-CN", true, true},
    {"Microsoft Kalpana - Hindi (India)", "Microsoft Kalpana - Hindi (India)", "hi-IN", true, true},
    {"Google US English", "Google US English", "en-US", false, true},
    {"Google UK English Female", "Google UK English Female", "en-GB", false, false},
    {"Google Deutsch", "Google Deutsch", "de-DE", false, false},
    {"Google français", "Google français", "fr-FR", false, false},
    {"Google हिन्दी", "Google हिन्दी", "hi-IN", false, false},
}};

constexpr std::array<StaticVoiceTemplate, 12> kMacOsVoices = {{
    {"Samantha", "Samantha", "en-US", true, true},
    {"Alex", "Alex", "en-US", true, true},
    {"Victoria", "Victoria", "en-US", true, false},
    {"Daniel", "Daniel", "en-GB", true, true},
    {"Karen", "Karen", "en-AU", true, true},
    {"Rishi", "Rishi", "en-IN", true, true},
    {"Anna", "Anna", "de-DE", true, true},
    {"Thomas", "Thomas", "fr-FR", true, true},
    {"Mónica", "Mónica", "es-ES", true, true},
    {"Kyoko", "Kyoko", "ja-JP", true, true},
    {"Tingting", "Tingting", "zh-CN", true, true},
    {"Lekha", "Lekha", "hi-IN", true, true},
}};

constexpr std::array<StaticVoiceTemplate, 10> kLinuxSpeechdVoices = {{
    {"English (America)", "English (America)", "en-US", true, true},
    {"English (Great Britain)", "English (Great Britain)", "en-GB", true, true},
    {"English (India)", "English (India)", "en-IN", true, true},
    {"German", "German", "de-DE", true, true},
    {"French (France)", "French (France)", "fr-FR", true, true},
    {"Spanish (Spain)", "Spanish (Spain)", "es-ES", true, true},
    {"Japanese", "Japanese", "ja-JP", true, true},
    {"Chinese (Mandarin)", "Chinese (Mandarin)", "zh-CN", true, true},
    {"Hindi", "Hindi", "hi-IN", true, true},
    {"Dutch", "Dutch", "nl-NL", true, false},
}};

constexpr std::array<StaticVoiceTemplate, 10> kAndroidVoices = {{
    {"English United States", "English United States", "en-US", true, true},
    {"English United Kingdom", "English United Kingdom", "en-GB", true, true},
    {"English India", "English India", "en-IN", true, true},
    {"German Germany", "German Germany", "de-DE", true, true},
    {"French France", "French France", "fr-FR", true, true},
    {"Japanese Japan", "Japanese Japan", "ja-JP", true, true},
    {"Hindi India", "Hindi India", "hi-IN", true, true},
    {"en-us-x-sfg-network", "English United States (Network)", "en-US", false, false},
    {"en-gb-x-rjs-network", "English United Kingdom (Network)", "en-GB", false, false},
    {"hi-in-x-hie-network", "Hindi India (Network)", "hi-IN", false, false},
}};

constexpr std::array<StaticVoiceTemplate, 10> kIosVoices = {{
    {"com.apple.voice.compact.en-US.Samantha", "Samantha", "en-US", true, true},
    {"com.apple.ttsbundle.siri_Nicky_en-US_compact", "Nicky", "en-US", true, false},
    {"com.apple.voice.compact.en-GB.Daniel", "Daniel", "en-GB", true, true},
    {"com.apple.voice.compact.en-AU.Karen", "Karen", "en-AU", true, true},
    {"com.apple.voice.compact.en-IN.Rishi", "Rishi", "en-IN", true, true},
    {"com.apple.voice.compact.de-DE.Anna", "Anna", "de-DE", true, true},
    {"com.apple.voice.compact.fr-FR.Thomas", "Thomas", "fr-FR", true, true},
    {"com.apple.voice.compact.ja-JP.Kyoko", "Kyoko", "ja-JP", true, true},
    {"com.apple.voice.compact.zh-CN.Tingting", "Tingting", "zh-CN", true, true},
    {"com.apple.voice.compact.hi-IN.Lekha", "Lekha", "hi-IN", true, true},
}};

[[nodiscard]] std::span<const StaticVoiceTemplate> GetPlatformTemplates(
    OsPlatform platform) noexcept {
  switch (platform) {
    case OsPlatform::kWindows: return kWindowsVoices;
    case OsPlatform::kMacOS: return kMacOsVoices;
    case OsPlatform::kLinux: return kLinuxSpeechdVoices;
    case OsPlatform::kAndroid: return kAndroidVoices;
    case OsPlatform::kIOS: return kIosVoices;
  }
  return kWindowsVoices;
}

[[nodiscard]] SynthesizedVoice MaterializeVoice(const StaticVoiceTemplate& tpl) {
  return SynthesizedVoice{
      .voice_uri = std::string(tpl.voice_uri),
      .name = std::string(tpl.name),
      .lang = NormalizeLocaleTag(tpl.lang),
      .local_service = tpl.local_service,
      .is_default = false,
  };
}

[[nodiscard]] std::vector<ParsedLocale> BuildNormalizedLocaleSet(
    std::string_view primary_locale,
    const std::vector<std::string>& accepted_locales) {
  std::vector<ParsedLocale> result;
  auto try_add = [&result](std::string_view raw) {
    ParsedLocale parsed = ParseAndNormalizeLocale(raw);
    if (parsed.empty()) return;
    const bool exists = std::any_of(result.begin(), result.end(),
                                    [&](const ParsedLocale& item) {
                                      return item.normalized == parsed.normalized;
                                    });
    if (!exists) result.push_back(std::move(parsed));
  };
  try_add(primary_locale);
  for (const auto& loc : accepted_locales) try_add(loc);
  if (result.empty()) result.push_back(ParseAndNormalizeLocale("en-US"));
  return result;
}

}  // namespace

ParsedLocale ParseAndNormalizeLocale(std::string_view raw_locale) {
  ParsedLocale parsed;
  while (!raw_locale.empty() && IsAsciiSpace(raw_locale.front())) {
    raw_locale.remove_prefix(1);
  }
  while (!raw_locale.empty() && IsAsciiSpace(raw_locale.back())) {
    raw_locale.remove_suffix(1);
  }
  if (raw_locale.empty()) return parsed;

  std::vector<std::string_view> subtags;
  std::size_t pos = 0;
  while (pos < raw_locale.size()) {
    const std::size_t next = raw_locale.find_first_of("-_", pos);
    const std::size_t len = (next == std::string_view::npos) ? (raw_locale.size() - pos) : (next - pos);
    if (len > 0) subtags.push_back(raw_locale.substr(pos, len));
    if (next == std::string_view::npos) break;
    pos = next + 1;
  }
  if (subtags.empty()) return parsed;

  parsed.language = ToLowerCopy(subtags[0]);
  std::size_t idx = 1;
  if (idx < subtags.size() && subtags[idx].size() == 4) {
    parsed.script = ToTitleCopy(subtags[idx]);
    ++idx;
  }
  if (idx < subtags.size() && (subtags[idx].size() == 2 || subtags[idx].size() == 3)) {
    parsed.region = ToUpperCopy(subtags[idx]);
  }

  parsed.normalized = parsed.language;
  if (!parsed.script.empty()) parsed.normalized += "-" + parsed.script;
  if (!parsed.region.empty()) parsed.normalized += "-" + parsed.region;
  return parsed;
}

std::string NormalizeLocaleTag(std::string_view raw_locale) {
  return ParseAndNormalizeLocale(raw_locale).normalized;
}

bool LocaleExactMatch(std::string_view lhs, std::string_view rhs) {
  const std::string n1 = NormalizeLocaleTag(lhs);
  const std::string n2 = NormalizeLocaleTag(rhs);
  return !n1.empty() && n1 == n2;
}

bool LocaleLanguageMatch(std::string_view lhs, std::string_view rhs) {
  const auto p1 = ParseAndNormalizeLocale(lhs);
  const auto p2 = ParseAndNormalizeLocale(rhs);
  return !p1.empty() && p1.language == p2.language;
}

std::optional<std::size_t> SelectDefaultVoiceIndex(
    const std::vector<SynthesizedVoice>& voices,
    std::string_view primary_locale,
    const std::vector<std::string>& accepted_locales) {
  if (voices.empty()) return std::nullopt;
  const auto locales = BuildNormalizedLocaleSet(primary_locale, accepted_locales);

  // 1. Local voice exact match on primary/accepted locale
  for (const auto& loc : locales) {
    for (std::size_t i = 0; i < voices.size(); ++i) {
      if (voices[i].local_service && LocaleExactMatch(voices[i].lang, loc.normalized)) {
        return i;
      }
    }
  }
  // 2. Any voice exact match
  for (const auto& loc : locales) {
    for (std::size_t i = 0; i < voices.size(); ++i) {
      if (LocaleExactMatch(voices[i].lang, loc.normalized)) {
        return i;
      }
    }
  }
  // 3. Language match
  for (const auto& loc : locales) {
    for (std::size_t i = 0; i < voices.size(); ++i) {
      if (LocaleLanguageMatch(voices[i].lang, loc.normalized)) {
        return i;
      }
    }
  }
  return 0U;
}

void ApplyDefaultVoiceSelection(
    std::vector<SynthesizedVoice>& voices,
    std::string_view primary_locale,
    const std::vector<std::string>& accepted_locales) {
  for (auto& v : voices) v.is_default = false;
  if (const auto idx = SelectDefaultVoiceIndex(voices, primary_locale, accepted_locales);
      idx.has_value() && *idx < voices.size()) {
    voices[*idx].is_default = true;
  }
}

std::vector<SynthesizedVoice> FilterVoicesByLocale(
    const std::vector<SynthesizedVoice>& voices,
    std::string_view locale_tag,
    bool allow_language_fallback) {
  std::vector<SynthesizedVoice> out;
  for (const auto& v : voices) {
    if (LocaleExactMatch(v.lang, locale_tag)) out.push_back(v);
  }
  if (out.empty() && allow_language_fallback) {
    for (const auto& v : voices) {
      if (LocaleLanguageMatch(v.lang, locale_tag)) out.push_back(v);
    }
  }
  ApplyDefaultVoiceSelection(out, locale_tag);
  return out;
}

std::vector<SynthesizedVoice> SynthesizeVoiceCatalog(const SpeechProfileConfig& config) {
  const auto templates = GetPlatformTemplates(config.platform);
  const auto locales = BuildNormalizedLocaleSet(config.primary_locale, config.accepted_locales);

  std::vector<SynthesizedVoice> all_eligible;
  for (const auto& tpl : templates) {
    if (config.catalog_policy == VoiceCatalogPolicy::kLocalOnly && !tpl.local_service) {
      continue;
    }
    all_eligible.push_back(MaterializeVoice(tpl));
  }

  std::vector<SynthesizedVoice> filtered;
  if (config.locale_filter_mode == LocaleFilterMode::kAllCatalog) {
    filtered = all_eligible;
  } else {
    for (const auto& v : all_eligible) {
      const bool exact = std::any_of(locales.begin(), locales.end(), [&](const ParsedLocale& l) {
        return LocaleExactMatch(v.lang, l.normalized);
      });
      const bool lang = std::any_of(locales.begin(), locales.end(), [&](const ParsedLocale& l) {
        return LocaleLanguageMatch(v.lang, l.normalized);
      });
      const bool baseline = config.include_en_us_baseline && LocaleExactMatch(v.lang, "en-US");
      if (config.locale_filter_mode == LocaleFilterMode::kAcceptedLocalesExact) {
        if (exact) filtered.push_back(v);
      } else {
        if (lang || baseline) filtered.push_back(v);
      }
    }
    if (filtered.empty() && !all_eligible.empty()) {
      filtered.push_back(all_eligible.front());
    }
  }

  if (config.max_voices > 0 && filtered.size() > config.max_voices) {
    filtered.resize(config.max_voices);
  }

  ApplyDefaultVoiceSelection(filtered, config.primary_locale, config.accepted_locales);
  return filtered;
}

std::uint64_t ComputeDeterministicReadyDelayMs(
    OsPlatform platform, std::uint64_t profile_seed) noexcept {
  SplitMix64 rng(MixPlatformSeed(platform, profile_seed, 0x5245414459444C59ULL));
  switch (platform) {
    case OsPlatform::kWindows: return 18ULL + rng.NextBounded(28ULL);
    case OsPlatform::kMacOS:   return 12ULL + rng.NextBounded(20ULL);
    case OsPlatform::kLinux:   return 22ULL + rng.NextBounded(35ULL);
    case OsPlatform::kAndroid: return 25ULL + rng.NextBounded(40ULL);
    case OsPlatform::kIOS:     return 10ULL + rng.NextBounded(18ULL);
  }
  return 20ULL;
}

SpeechVoicesSynthesizer::SpeechVoicesSynthesizer(SpeechProfileConfig config)
    : config_(std::move(config)) {
  RebuildCatalog();
}

void SpeechVoicesSynthesizer::RebuildCatalog() {
  catalog_ = SynthesizeVoiceCatalog(config_);
  ready_delay_ms_ = config_.ready_delay_override_ms.value_or(
      ComputeDeterministicReadyDelayMs(config_.platform, config_.profile_seed));
  if (config_.readiness_mode == AsyncReadinessMode::kImmediate) {
    state_ = ReadinessState::kReady;
    ready_at_ms_ = 0ULL;
  } else {
    state_ = ReadinessState::kUninitialized;
    ready_at_ms_ = std::nullopt;
  }
}

void SpeechVoicesSynthesizer::BeginAsyncLoad(std::uint64_t now_ms) {
  if (state_ != ReadinessState::kUninitialized) return;
  state_ = ReadinessState::kLoading;
  constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
  ready_at_ms_ = (ready_delay_ms_ > kMaxU64 - now_ms)
                     ? kMaxU64
                     : (now_ms + ready_delay_ms_);
}

bool SpeechVoicesSynthesizer::AdvanceClock(std::uint64_t now_ms) {
  if (state_ == ReadinessState::kLoading && ready_at_ms_.has_value() && now_ms >= *ready_at_ms_) {
    TransitionToReadyAndNotify();
    return true;
  }
  return false;
}

const std::vector<SynthesizedVoice>& SpeechVoicesSynthesizer::GetVoices(std::uint64_t now_ms) {
  if (state_ == ReadinessState::kUninitialized) {
    BeginAsyncLoad(now_ms);
    if (ready_delay_ms_ == 0ULL) {
      TransitionToReadyAndNotify();
    }
  } else if (state_ == ReadinessState::kLoading) {
    (void)AdvanceClock(now_ms);
  }
  return state_ == ReadinessState::kReady ? catalog_ : empty_catalog_;
}

void SpeechVoicesSynthesizer::ForceReady() {
  if (state_ != ReadinessState::kReady) {
    TransitionToReadyAndNotify();
  }
}

void SpeechVoicesSynthesizer::Reset() {
  if (config_.readiness_mode == AsyncReadinessMode::kImmediate) {
    state_ = ReadinessState::kReady;
    ready_at_ms_ = 0ULL;
  } else {
    state_ = ReadinessState::kUninitialized;
    ready_at_ms_ = std::nullopt;
  }
}

void SpeechVoicesSynthesizer::UpdateConfig(SpeechProfileConfig new_config) {
  const bool was_ready = (state_ == ReadinessState::kReady);
  auto old_catalog = catalog_;
  config_ = std::move(new_config);
  catalog_ = SynthesizeVoiceCatalog(config_);
  ready_delay_ms_ = config_.ready_delay_override_ms.value_or(
      ComputeDeterministicReadyDelayMs(config_.platform, config_.profile_seed));
  if (was_ready) {
    state_ = ReadinessState::kReady;
    if (catalog_ != old_catalog) {
      DispatchVoicesChanged();
    }
  } else if (config_.readiness_mode == AsyncReadinessMode::kImmediate) {
    TransitionToReadyAndNotify();
  }
}

void SpeechVoicesSynthesizer::SetOnVoicesChanged(VoicesChangedCallback callback) {
  on_voices_changed_ = std::move(callback);
}

SpeechVoicesSynthesizer::ListenerId SpeechVoicesSynthesizer::AddVoicesChangedListener(
    VoicesChangedCallback callback) {
  const ListenerId id = next_listener_id_++;
  listeners_.push_back(ListenerEntry{id, std::move(callback)});
  return id;
}

bool SpeechVoicesSynthesizer::RemoveVoicesChangedListener(ListenerId id) {
  const auto old_sz = listeners_.size();
  listeners_.erase(
      std::remove_if(listeners_.begin(), listeners_.end(),
                     [id](const ListenerEntry& e) { return e.id == id; }),
      listeners_.end());
  return listeners_.size() < old_sz;
}

std::optional<SynthesizedVoice> SpeechVoicesSynthesizer::GetDefaultVoice() const {
  if (state_ != ReadinessState::kReady) return std::nullopt;
  for (const auto& v : catalog_) {
    if (v.is_default) return v;
  }
  return std::nullopt;
}

void SpeechVoicesSynthesizer::TransitionToReadyAndNotify() {
  state_ = ReadinessState::kReady;
  DispatchVoicesChanged();
}

void SpeechVoicesSynthesizer::DispatchVoicesChanged() {
  ++voices_changed_dispatch_count_;
  if (const auto on_changed = on_voices_changed_; on_changed) {
    on_changed();
  }
  const auto snapshot = listeners_;
  for (const auto& entry : snapshot) {
    if (entry.callback) entry.callback();
  }
}

}  // namespace prism::speech
