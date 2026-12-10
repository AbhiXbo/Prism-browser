// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.0.1-alpha-b01 — Module #35: Standalone ISO C++20 Native Profile Loader.

#ifndef PRISM_PROFILE_LOADER_PRISM_PROFILE_LOADER_H_
#define PRISM_PROFILE_LOADER_PRISM_PROFILE_LOADER_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace prism {

enum class OsFamily : std::uint8_t {
  kUnknown = 0,
  kWindows,
  kMacOS,
  kLinux,
  kAndroid,
  kIOS,
};

enum class WebRtcPolicy : std::uint8_t {
  kDefault = 0,
  kDisableNonProxiedUdp,
  kProxyOnly,
  kDisabled,
};

struct Socks5Credentials {
  bool enabled = false;
  std::string host;
  std::uint16_t port = 0;
  std::string username;
  std::string password;
  bool remote_dns = true;
};

struct PrismRuntimeProfile {
  std::string profile_id;
  std::string anchor_id;
  std::string os_family;
  OsFamily os_family_enum = OsFamily::kUnknown;
  std::string platform;
  std::string user_agent;
  std::string webgl_vendor;
  std::string webgl_renderer;
  std::uint32_t cpu_cores = 8;
  double device_memory_gb = 8.0;
  std::uint32_t screen_width = 1920;
  std::uint32_t screen_height = 1080;
  double dpr = 1.0;
  std::string timezone;
  std::string locale;
  std::string webrtc_policy;
  WebRtcPolicy webrtc_policy_enum = WebRtcPolicy::kDisableNonProxiedUdp;
  std::uint64_t canvas_seed = 0;
  std::uint64_t audio_seed = 0;
  std::uint64_t rects_seed = 0;
  Socks5Credentials socks5_auth;
  std::string source_path;
};

struct ProfileLoadResult {
  bool ok = false;
  std::shared_ptr<const PrismRuntimeProfile> profile;
  std::string error_message;

  [[nodiscard]] explicit operator bool() const noexcept { return ok; }
};

namespace seed_domain {
inline constexpr std::uint64_t kCanvas2D = 0x43414E5641533244ULL;
inline constexpr std::uint64_t kWebGL = 0x574542474C5F5345ULL;
inline constexpr std::uint64_t kWebAudio = 0x574542415544494FULL;
inline constexpr std::uint64_t kClientRects = 0x434C49454E545243ULL;
}  // namespace seed_domain

class PrismProfileLoader {
 public:
  static constexpr std::string_view kCliSwitchPrefix = "--prism-profile=";
  static constexpr std::string_view kEnvVarName = "PRISM_PROFILE_PATH";

  [[nodiscard]] static std::optional<std::string> ResolveProfilePath(
      int argc, const char* const* argv);
  [[nodiscard]] static std::string BuildChildProcessSwitch(
      std::string_view profile_path);
  [[nodiscard]] static ProfileLoadResult ParseJson(
      std::string_view json_text, std::string_view source_label = "<memory>");
  [[nodiscard]] static ProfileLoadResult LoadFromFile(
      const std::string& file_path);
  [[nodiscard]] static ProfileLoadResult InitializeFromFile(
      const std::string& file_path);
  [[nodiscard]] static std::shared_ptr<const PrismRuntimeProfile> GetActive();
  static void ResetForTesting() noexcept;

  [[nodiscard]] static std::uint64_t DeriveSubsystemSeed(
      std::uint64_t base_seed, std::uint64_t domain_salt,
      std::uint64_t index = 0) noexcept;
  [[nodiscard]] static OsFamily ParseOsFamily(std::string_view value) noexcept;
  [[nodiscard]] static WebRtcPolicy ParseWebRtcPolicy(
      std::string_view value) noexcept;
};

}  // namespace prism

#endif  // PRISM_PROFILE_LOADER_PRISM_PROFILE_LOADER_H_
