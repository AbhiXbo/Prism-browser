// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_SPEECH_PRISM_SPEECH_VOICES_SYNTH_H_
#define PRISM_SPEECH_PRISM_SPEECH_VOICES_SYNTH_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::speech {

enum class OsPlatform : std::uint8_t {
  kWindows = 0,
  kMacOS = 1,
  kLinux = 2,
  kAndroid = 3,
  kIOS = 4,
};

enum class VoiceCatalogPolicy : std::uint8_t {
  kLocalOnly = 0,
  kStandardWithRemote = 1,
};

enum class LocaleFilterMode : std::uint8_t {
  kAllCatalog = 0,
  kAcceptedLocalesExact = 1,
  kAcceptedLanguages = 2,
};

enum class AsyncReadinessMode : std::uint8_t {
  kDeferredAsync = 0,
  kImmediate = 1,
};

enum class ReadinessState : std::uint8_t {
  kUninitialized = 0,
  kLoading = 1,
  kReady = 2,
};

struct SynthesizedVoice {
  std::string voice_uri;
  std::string name;
  std::string lang;
  bool local_service = true;
  bool is_default = false;

  [[nodiscard]] bool operator==(const SynthesizedVoice& other) const = default;
};

struct SpeechProfileConfig {
  OsPlatform platform = OsPlatform::kWindows;
  std::uint64_t profile_seed = 0x505249534D5F3134ULL;
  std::string primary_locale = "en-US";
  std::vector<std::string> accepted_locales = {"en-US"};
  VoiceCatalogPolicy catalog_policy = VoiceCatalogPolicy::kStandardWithRemote;
  LocaleFilterMode locale_filter_mode = LocaleFilterMode::kAcceptedLanguages;
  AsyncReadinessMode readiness_mode = AsyncReadinessMode::kDeferredAsync;
  bool include_en_us_baseline = true;
  std::size_t max_voices = 0;
  std::optional<std::uint64_t> ready_delay_override_ms = std::nullopt;
};

struct ParsedLocale {
  std::string language;
  std::string script;
  std::string region;
  std::string normalized;

  [[nodiscard]] bool empty() const noexcept { return language.empty(); }
};

[[nodiscard]] ParsedLocale ParseAndNormalizeLocale(std::string_view raw_locale);
[[nodiscard]] std::string NormalizeLocaleTag(std::string_view raw_locale);
[[nodiscard]] bool LocaleExactMatch(std::string_view lhs, std::string_view rhs);
[[nodiscard]] bool LocaleLanguageMatch(std::string_view lhs, std::string_view rhs);

[[nodiscard]] std::vector<SynthesizedVoice> SynthesizeVoiceCatalog(
    const SpeechProfileConfig& config);

[[nodiscard]] std::vector<SynthesizedVoice> FilterVoicesByLocale(
    const std::vector<SynthesizedVoice>& voices,
    std::string_view locale_tag,
    bool allow_language_fallback = true);

[[nodiscard]] std::optional<std::size_t> SelectDefaultVoiceIndex(
    const std::vector<SynthesizedVoice>& voices,
    std::string_view primary_locale,
    const std::vector<std::string>& accepted_locales = {});

void ApplyDefaultVoiceSelection(
    std::vector<SynthesizedVoice>& voices,
    std::string_view primary_locale,
    const std::vector<std::string>& accepted_locales = {});

[[nodiscard]] std::uint64_t ComputeDeterministicReadyDelayMs(
    OsPlatform platform,
    std::uint64_t profile_seed) noexcept;

class SpeechVoicesSynthesizer {
 public:
  using ListenerId = std::uint64_t;
  using VoicesChangedCallback = std::function<void()>;

  explicit SpeechVoicesSynthesizer(SpeechProfileConfig config);

  SpeechVoicesSynthesizer(const SpeechVoicesSynthesizer&) = delete;
  SpeechVoicesSynthesizer& operator=(const SpeechVoicesSynthesizer&) = delete;
  SpeechVoicesSynthesizer(SpeechVoicesSynthesizer&&) noexcept = default;
  SpeechVoicesSynthesizer& operator=(SpeechVoicesSynthesizer&&) noexcept = default;
  ~SpeechVoicesSynthesizer() = default;

  [[nodiscard]] const SpeechProfileConfig& config() const noexcept { return config_; }
  [[nodiscard]] ReadinessState state() const noexcept { return state_; }
  [[nodiscard]] bool is_ready() const noexcept { return state_ == ReadinessState::kReady; }
  [[nodiscard]] std::uint64_t ready_delay_ms() const noexcept { return ready_delay_ms_; }
  [[nodiscard]] std::optional<std::uint64_t> ready_at_ms() const noexcept { return ready_at_ms_; }
  [[nodiscard]] std::uint64_t voices_changed_dispatch_count() const noexcept {
    return voices_changed_dispatch_count_;
  }

  [[nodiscard]] const std::vector<SynthesizedVoice>& GetVoices(std::uint64_t now_ms);
  bool AdvanceClock(std::uint64_t now_ms);
  void BeginAsyncLoad(std::uint64_t now_ms);
  void ForceReady();
  void Reset();
  void UpdateConfig(SpeechProfileConfig new_config);
  void SetOnVoicesChanged(VoicesChangedCallback callback);
  ListenerId AddVoicesChangedListener(VoicesChangedCallback callback);
  bool RemoveVoicesChangedListener(ListenerId id);
  [[nodiscard]] std::optional<SynthesizedVoice> GetDefaultVoice() const;

 private:
  struct ListenerEntry {
    ListenerId id = 0;
    VoicesChangedCallback callback;
  };

  void RebuildCatalog();
  void TransitionToReadyAndNotify();
  void DispatchVoicesChanged();

  SpeechProfileConfig config_;
  ReadinessState state_ = ReadinessState::kUninitialized;
  std::uint64_t ready_delay_ms_ = 0;
  std::optional<std::uint64_t> ready_at_ms_ = std::nullopt;
  std::uint64_t voices_changed_dispatch_count_ = 0;

  std::vector<SynthesizedVoice> catalog_;
  std::vector<SynthesizedVoice> empty_catalog_;
  VoicesChangedCallback on_voices_changed_;
  std::vector<ListenerEntry> listeners_;
  ListenerId next_listener_id_ = 1;
};

}  // namespace prism::speech

#endif  // PRISM_SPEECH_PRISM_SPEECH_VOICES_SYNTH_H_
