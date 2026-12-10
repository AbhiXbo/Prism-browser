// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "prism_profile_loader.h"

#include <cctype>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>

namespace prism {

namespace {

std::mutex g_profile_mutex;
std::shared_ptr<const PrismRuntimeProfile> g_active_profile;

std::string LowerAscii(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

std::optional<std::string> ExtractJsonString(std::string_view json,
                                             std::string_view key) {
  const std::string needle = "\"" + std::string(key) + "\"";
  std::size_t pos = json.find(needle);
  if (pos == std::string_view::npos) {
    return std::nullopt;
  }
  pos = json.find(':', pos + needle.size());
  if (pos == std::string_view::npos) {
    return std::nullopt;
  }
  ++pos;
  while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
    ++pos;
  }
  if (pos >= json.size() || json[pos] != '"') {
    return std::nullopt;
  }
  ++pos;
  std::string out;
  while (pos < json.size() && json[pos] != '"') {
    if (json[pos] == '\\' && pos + 1 < json.size()) {
      ++pos;
    }
    out.push_back(json[pos++]);
  }
  return out;
}

std::optional<double> ExtractJsonNumber(std::string_view json,
                                        std::string_view key) {
  const std::string needle = "\"" + std::string(key) + "\"";
  std::size_t pos = json.find(needle);
  if (pos == std::string_view::npos) {
    return std::nullopt;
  }
  pos = json.find(':', pos + needle.size());
  if (pos == std::string_view::npos) {
    return std::nullopt;
  }
  ++pos;
  while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
    ++pos;
  }
  const std::size_t start = pos;
  while (pos < json.size() &&
         (std::isdigit(static_cast<unsigned char>(json[pos])) ||
          json[pos] == '.' || json[pos] == '-' || json[pos] == '+')) {
    ++pos;
  }
  if (pos == start) {
    return std::nullopt;
  }
  std::string tok(json.substr(start, pos - start));
  char* end_ptr = nullptr;
  const double v = std::strtod(tok.c_str(), &end_ptr);
  if (end_ptr != tok.c_str() + tok.size()) {
    return std::nullopt;
  }
  return v;
}

std::optional<std::uint64_t> ExtractJsonUint64(std::string_view json,
                                               std::string_view key) {
  const std::string needle = "\"" + std::string(key) + "\"";
  std::size_t pos = json.find(needle);
  if (pos == std::string_view::npos) {
    return std::nullopt;
  }
  pos = json.find(':', pos + needle.size());
  if (pos == std::string_view::npos) {
    return std::nullopt;
  }
  ++pos;
  while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
    ++pos;
  }
  const std::size_t start = pos;
  while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos]))) {
    ++pos;
  }
  if (pos == start) {
    return std::nullopt;
  }
  std::uint64_t val = 0;
  auto [ptr, ec] = std::from_chars(json.data() + start, json.data() + pos, val);
  if (ec != std::errc() || ptr != json.data() + pos) {
    return std::nullopt;
  }
  return val;
}

}  // namespace

std::optional<std::string> PrismProfileLoader::ResolveProfilePath(
    int argc, const char* const* argv) {
  for (int i = 1; i < argc; ++i) {
    if (!argv[i]) {
      continue;
    }
    std::string_view arg(argv[i]);
    if (arg.starts_with(kCliSwitchPrefix)) {
      std::string_view val = arg.substr(kCliSwitchPrefix.size());
      if (!val.empty()) {
        return std::string(val);
      }
    }
  }
  const char* env = std::getenv("PRISM_PROFILE_PATH");
  if (env && env[0] != '\0') {
    return std::string(env);
  }
  return std::nullopt;
}

std::string PrismProfileLoader::BuildChildProcessSwitch(
    std::string_view profile_path) {
  return std::string(kCliSwitchPrefix) + std::string(profile_path);
}

OsFamily PrismProfileLoader::ParseOsFamily(std::string_view value) noexcept {
  const std::string low = LowerAscii(value);
  if (low == "windows" || low == "win") return OsFamily::kWindows;
  if (low == "macos" || low == "darwin" || low == "mac") return OsFamily::kMacOS;
  if (low == "linux") return OsFamily::kLinux;
  if (low == "android") return OsFamily::kAndroid;
  if (low == "ios") return OsFamily::kIOS;
  return OsFamily::kUnknown;
}

WebRtcPolicy PrismProfileLoader::ParseWebRtcPolicy(
    std::string_view value) noexcept {
  const std::string low = LowerAscii(value);
  if (low == "disabled") return WebRtcPolicy::kDisabled;
  if (low == "proxy_only") return WebRtcPolicy::kProxyOnly;
  if (low == "altered" || low == "disable_non_proxied_udp") {
    return WebRtcPolicy::kDisableNonProxiedUdp;
  }
  return WebRtcPolicy::kDefault;
}

ProfileLoadResult PrismProfileLoader::ParseJson(std::string_view json_text,
                                                std::string_view source_label) {
  ProfileLoadResult res;
  if (json_text.find('{') == std::string_view::npos) {
    res.error_message = "invalid JSON object";
    return res;
  }

  auto prof = std::make_shared<PrismRuntimeProfile>();
  prof->source_path = std::string(source_label);

  auto pid = ExtractJsonString(json_text, "profile_id");
  if (!pid || pid->empty()) {
    res.error_message = "missing required profile_id";
    return res;
  }
  prof->profile_id = *pid;

  if (auto v = ExtractJsonString(json_text, "anchor_id")) prof->anchor_id = *v;
  if (auto v = ExtractJsonString(json_text, "os_family")) {
    prof->os_family = *v;
    prof->os_family_enum = ParseOsFamily(*v);
  }
  if (auto v = ExtractJsonString(json_text, "platform")) prof->platform = *v;
  if (auto v = ExtractJsonString(json_text, "user_agent")) prof->user_agent = *v;
  if (auto v = ExtractJsonString(json_text, "webgl_vendor")) prof->webgl_vendor = *v;
  if (auto v = ExtractJsonString(json_text, "webgl_renderer")) prof->webgl_renderer = *v;
  if (auto v = ExtractJsonString(json_text, "timezone")) prof->timezone = *v;
  if (auto v = ExtractJsonString(json_text, "locale")) prof->locale = *v;
  if (auto v = ExtractJsonString(json_text, "webrtc_policy")) {
    prof->webrtc_policy = *v;
    prof->webrtc_policy_enum = ParseWebRtcPolicy(*v);
  }
  if (auto v = ExtractJsonUint64(json_text, "cpu_cores")) {
    prof->cpu_cores = static_cast<std::uint32_t>(*v);
  } else if (auto v2 = ExtractJsonUint64(json_text, "hardware_concurrency")) {
    prof->cpu_cores = static_cast<std::uint32_t>(*v2);
  }
  if (auto v = ExtractJsonNumber(json_text, "device_memory_gb")) {
    prof->device_memory_gb = *v;
  } else if (auto v2 = ExtractJsonNumber(json_text, "device_memory")) {
    prof->device_memory_gb = *v2;
  }
  if (auto v = ExtractJsonUint64(json_text, "screen_width")) {
    prof->screen_width = static_cast<std::uint32_t>(*v);
  } else if (auto v2 = ExtractJsonUint64(json_text, "width")) {
    prof->screen_width = static_cast<std::uint32_t>(*v2);
  }
  if (auto v = ExtractJsonUint64(json_text, "screen_height")) {
    prof->screen_height = static_cast<std::uint32_t>(*v);
  } else if (auto v2 = ExtractJsonUint64(json_text, "height")) {
    prof->screen_height = static_cast<std::uint32_t>(*v2);
  }
  if (auto v = ExtractJsonNumber(json_text, "dpr")) {
    prof->dpr = *v;
  } else if (auto v2 = ExtractJsonNumber(json_text, "device_pixel_ratio")) {
    prof->dpr = *v2;
  }
  if (auto v = ExtractJsonUint64(json_text, "canvas_seed")) {
    prof->canvas_seed = *v;
  } else if (auto v2 = ExtractJsonUint64(json_text, "canvas_noise_seed")) {
    prof->canvas_seed = *v2;
  }
  if (auto v = ExtractJsonUint64(json_text, "audio_seed")) {
    prof->audio_seed = *v;
  } else if (auto v2 = ExtractJsonUint64(json_text, "audio_noise_seed")) {
    prof->audio_seed = *v2;
  }
  if (auto v = ExtractJsonUint64(json_text, "rects_seed")) {
    prof->rects_seed = *v;
  } else if (auto v2 = ExtractJsonUint64(json_text, "client_rects_seed")) {
    prof->rects_seed = *v2;
  }

  res.ok = true;
  res.profile = std::move(prof);
  return res;
}

ProfileLoadResult PrismProfileLoader::LoadFromFile(const std::string& file_path) {
  ProfileLoadResult res;
  std::ifstream ifs(file_path);
  if (!ifs.is_open()) {
    res.error_message = "cannot open profile file: " + file_path;
    return res;
  }
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return ParseJson(oss.str(), file_path);
}

ProfileLoadResult PrismProfileLoader::InitializeFromFile(
    const std::string& file_path) {
  auto loaded = LoadFromFile(file_path);
  if (loaded.ok) {
    std::lock_guard<std::mutex> lock(g_profile_mutex);
    g_active_profile = loaded.profile;
  }
  return loaded;
}

std::shared_ptr<const PrismRuntimeProfile> PrismProfileLoader::GetActive() {
  std::lock_guard<std::mutex> lock(g_profile_mutex);
  return g_active_profile;
}

void PrismProfileLoader::ResetForTesting() noexcept {
  std::lock_guard<std::mutex> lock(g_profile_mutex);
  g_active_profile.reset();
}

std::uint64_t PrismProfileLoader::DeriveSubsystemSeed(
    std::uint64_t base_seed, std::uint64_t domain_salt,
    std::uint64_t index) noexcept {
  std::uint64_t z = base_seed ^ domain_salt ^ (index * 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31U);
}

}  // namespace prism
