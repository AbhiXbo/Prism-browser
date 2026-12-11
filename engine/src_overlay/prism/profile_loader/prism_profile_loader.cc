// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "prism_profile_loader.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <system_error>
#include <utility>

namespace prism {

namespace {

constexpr std::size_t kMaxProfilePathBytes = 4096U;
constexpr std::size_t kMaxProfileFileBytes = 1024U * 1024U;
constexpr std::uint64_t kMinCpuCores = 1ULL;
constexpr std::uint64_t kMaxCpuCores = 256ULL;
constexpr double kMinDeviceMemoryGb = 0.25;
constexpr double kMaxDeviceMemoryGb = 1024.0;
constexpr std::uint64_t kMinScreenDimension = 200ULL;
constexpr std::uint64_t kMaxScreenDimension = 16384ULL;
constexpr double kMinDpr = 0.5;
constexpr double kMaxDpr = 4.0;

std::mutex g_profile_mutex;
std::shared_ptr<const PrismRuntimeProfile> g_active_profile;

bool EqualsIgnoreCaseAscii(std::string_view a, std::string_view b) noexcept {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    const int ca = std::tolower(static_cast<unsigned char>(a[i]));
    const int cb = std::tolower(static_cast<unsigned char>(b[i]));
    if (ca != cb) {
      return false;
    }
  }
  return true;
}

bool IsValidProfilePath(std::string_view path) noexcept {
  if (path.empty() || path.size() > kMaxProfilePathBytes) {
    return false;
  }
  bool has_non_space = false;
  std::size_t seg_start = 0;
  for (std::size_t i = 0; i <= path.size(); ++i) {
    if (i < path.size()) {
      const unsigned char ch = static_cast<unsigned char>(path[i]);
      if (ch < 0x20U || ch == 0x7FU) {
        return false;
      }
      if (!std::isspace(ch)) {
        has_non_space = true;
      }
    }
    if (i == path.size() || path[i] == '/' || path[i] == '\\') {
      const std::string_view seg = path.substr(seg_start, i - seg_start);
      if (seg == "..") {
        return false;
      }
      seg_start = i + 1U;
    }
  }
  return has_non_space;
}

bool HasBalancedJsonObject(std::string_view json) noexcept {
  std::size_t first = 0;
  while (first < json.size() &&
         std::isspace(static_cast<unsigned char>(json[first])) != 0) {
    ++first;
  }
  if (first >= json.size() || json[first] != '{') {
    return false;
  }
  std::size_t last = json.size();
  while (last > first &&
         std::isspace(static_cast<unsigned char>(json[last - 1U])) != 0) {
    --last;
  }
  if (last <= first || json[last - 1U] != '}') {
    return false;
  }

  int brace_depth = 0;
  int bracket_depth = 0;
  bool in_string = false;
  bool escaped = false;
  for (std::size_t i = first; i < last; ++i) {
    const char ch = json[i];
    if (in_string) {
      if (escaped) {
        escaped = false;
      } else if (ch == '\\') {
        escaped = true;
      } else if (ch == '"') {
        in_string = false;
      }
      continue;
    }
    if (ch == '"') {
      in_string = true;
    } else if (ch == '{') {
      ++brace_depth;
    } else if (ch == '}') {
      --brace_depth;
      if (brace_depth < 0) {
        return false;
      }
    } else if (ch == '[') {
      ++bracket_depth;
    } else if (ch == ']') {
      --bracket_depth;
      if (bracket_depth < 0) {
        return false;
      }
    }
  }
  return !in_string && !escaped && brace_depth == 0 && bracket_depth == 0;
}

std::optional<std::size_t> FindJsonKeyValueStart(std::string_view json,
                                                 std::string_view key) {
  const std::string needle = "\"" + std::string(key) + "\"";
  std::size_t search_from = 0;
  while (search_from < json.size()) {
    const std::size_t pos = json.find(needle, search_from);
    if (pos == std::string_view::npos) {
      return std::nullopt;
    }
    std::size_t cursor = pos + needle.size();
    while (cursor < json.size() &&
           std::isspace(static_cast<unsigned char>(json[cursor])) != 0) {
      ++cursor;
    }
    if (cursor < json.size() && json[cursor] == ':') {
      ++cursor;
      while (cursor < json.size() &&
             std::isspace(static_cast<unsigned char>(json[cursor])) != 0) {
        ++cursor;
      }
      return cursor;
    }
    search_from = pos + needle.size();
  }
  return std::nullopt;
}

std::optional<std::string> ExtractJsonString(std::string_view json,
                                             std::string_view key) {
  auto start_opt = FindJsonKeyValueStart(json, key);
  if (!start_opt) {
    return std::nullopt;
  }
  std::size_t pos = *start_opt;
  if (pos >= json.size() || json[pos] != '"') {
    return std::nullopt;
  }
  ++pos;
  std::string out;
  while (pos < json.size() && json[pos] != '"') {
    if (json[pos] == '\\') {
      if (pos + 1U >= json.size()) {
        return std::nullopt;
      }
      ++pos;
    }
    out.push_back(json[pos++]);
  }
  if (pos >= json.size() || json[pos] != '"') {
    return std::nullopt;
  }
  return out;
}

std::optional<double> ExtractJsonNumber(std::string_view json,
                                        std::string_view key) {
  auto start_opt = FindJsonKeyValueStart(json, key);
  if (!start_opt) {
    return std::nullopt;
  }
  const std::size_t start = *start_opt;
  std::size_t pos = start;
  while (pos < json.size() &&
         (std::isdigit(static_cast<unsigned char>(json[pos])) != 0 ||
          json[pos] == '.' || json[pos] == '-' || json[pos] == '+')) {
    ++pos;
  }
  if (pos == start) {
    return std::nullopt;
  }
  const std::string tok(json.substr(start, pos - start));
  char* end_ptr = nullptr;
  const double v = std::strtod(tok.c_str(), &end_ptr);
  if (end_ptr != tok.c_str() + tok.size() || !std::isfinite(v)) {
    return std::nullopt;
  }
  return v;
}

std::optional<std::uint64_t> ExtractJsonUint64(std::string_view json,
                                               std::string_view key) {
  auto start_opt = FindJsonKeyValueStart(json, key);
  if (!start_opt) {
    return std::nullopt;
  }
  const std::size_t start = *start_opt;
  std::size_t pos = start;
  while (pos < json.size() &&
         std::isdigit(static_cast<unsigned char>(json[pos])) != 0) {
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

std::optional<bool> ExtractJsonBool(std::string_view json,
                                    std::string_view key) {
  auto start_opt = FindJsonKeyValueStart(json, key);
  if (!start_opt) {
    return std::nullopt;
  }
  const std::string_view rest = json.substr(*start_opt);
  if (rest.starts_with("true")) {
    return true;
  }
  if (rest.starts_with("false")) {
    return false;
  }
  return std::nullopt;
}

std::optional<std::string_view> ExtractJsonObjectSlice(std::string_view json,
                                                       std::string_view key) {
  auto start_opt = FindJsonKeyValueStart(json, key);
  if (!start_opt) {
    return std::nullopt;
  }
  const std::size_t start = *start_opt;
  if (start >= json.size() || json[start] != '{') {
    return std::nullopt;
  }
  int depth = 0;
  bool in_string = false;
  bool escaped = false;
  for (std::size_t i = start; i < json.size(); ++i) {
    const char ch = json[i];
    if (in_string) {
      if (escaped) {
        escaped = false;
      } else if (ch == '\\') {
        escaped = true;
      } else if (ch == '"') {
        in_string = false;
      }
      continue;
    }
    if (ch == '"') {
      in_string = true;
    } else if (ch == '{') {
      ++depth;
    } else if (ch == '}') {
      --depth;
      if (depth == 0) {
        return json.substr(start, i - start + 1U);
      }
    }
  }
  return std::nullopt;
}

}  // namespace

std::optional<std::string> PrismProfileLoader::ResolveProfilePath(
    int argc, const char* const* argv) {
  if (argc > 1 && argv != nullptr) {
    for (int i = 1; i < argc; ++i) {
      if (argv[i] == nullptr) {
        continue;
      }
      const std::string_view arg(argv[i]);
      if (arg.starts_with(kCliSwitchPrefix)) {
        const std::string_view val = arg.substr(kCliSwitchPrefix.size());
        if (IsValidProfilePath(val)) {
          return std::string(val);
        }
      }
    }
  }
#ifdef _WIN32
  char* env_buf = nullptr;
  std::size_t env_len = 0;
  if (_dupenv_s(&env_buf, &env_len, "PRISM_PROFILE_PATH") == 0 &&
      env_buf != nullptr) {
    std::string env_copy(env_buf);
    std::free(env_buf);
    if (IsValidProfilePath(env_copy)) {
      return env_copy;
    }
  }
#else
  const char* env = std::getenv("PRISM_PROFILE_PATH");
  if (env != nullptr) {
    const std::string_view env_path(env);
    if (IsValidProfilePath(env_path)) {
      return std::string(env_path);
    }
  }
#endif
  return std::nullopt;
}

std::string PrismProfileLoader::BuildChildProcessSwitch(
    std::string_view profile_path) {
  if (!IsValidProfilePath(profile_path)) {
    return {};
  }
  std::string result;
  result.reserve(kCliSwitchPrefix.size() + profile_path.size());
  result.append(kCliSwitchPrefix);
  result.append(profile_path);
  return result;
}

OsFamily PrismProfileLoader::ParseOsFamily(std::string_view value) noexcept {
  if (EqualsIgnoreCaseAscii(value, "windows") ||
      EqualsIgnoreCaseAscii(value, "win")) {
    return OsFamily::kWindows;
  }
  if (EqualsIgnoreCaseAscii(value, "macos") ||
      EqualsIgnoreCaseAscii(value, "darwin") ||
      EqualsIgnoreCaseAscii(value, "mac")) {
    return OsFamily::kMacOS;
  }
  if (EqualsIgnoreCaseAscii(value, "linux")) {
    return OsFamily::kLinux;
  }
  if (EqualsIgnoreCaseAscii(value, "android")) {
    return OsFamily::kAndroid;
  }
  if (EqualsIgnoreCaseAscii(value, "ios")) {
    return OsFamily::kIOS;
  }
  return OsFamily::kUnknown;
}

WebRtcPolicy PrismProfileLoader::ParseWebRtcPolicy(
    std::string_view value) noexcept {
  if (EqualsIgnoreCaseAscii(value, "disabled")) {
    return WebRtcPolicy::kDisabled;
  }
  if (EqualsIgnoreCaseAscii(value, "proxy_only")) {
    return WebRtcPolicy::kProxyOnly;
  }
  if (EqualsIgnoreCaseAscii(value, "altered") ||
      EqualsIgnoreCaseAscii(value, "disable_non_proxied_udp")) {
    return WebRtcPolicy::kDisableNonProxiedUdp;
  }
  return WebRtcPolicy::kDefault;
}

ProfileLoadResult PrismProfileLoader::ParseJson(std::string_view json_text,
                                                std::string_view source_label) {
  ProfileLoadResult res;
  if (json_text.empty() || json_text.size() > kMaxProfileFileBytes) {
    res.error_message = "profile JSON empty or exceeds size limit";
    return res;
  }
  if (!HasBalancedJsonObject(json_text)) {
    res.error_message = "invalid or truncated JSON object";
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

  auto cores = ExtractJsonUint64(json_text, "cpu_cores");
  if (!cores) {
    cores = ExtractJsonUint64(json_text, "hardware_concurrency");
  }
  if (cores && *cores > 0ULL) {
    prof->cpu_cores = static_cast<std::uint32_t>(
        std::clamp(*cores, kMinCpuCores, kMaxCpuCores));
  }

  auto mem_gb = ExtractJsonNumber(json_text, "device_memory_gb");
  if (!mem_gb) {
    mem_gb = ExtractJsonNumber(json_text, "device_memory");
  }
  if (mem_gb && std::isfinite(*mem_gb) && *mem_gb > 0.0) {
    prof->device_memory_gb =
        std::clamp(*mem_gb, kMinDeviceMemoryGb, kMaxDeviceMemoryGb);
  }

  auto width = ExtractJsonUint64(json_text, "screen_width");
  if (!width) {
    width = ExtractJsonUint64(json_text, "width");
  }
  if (width && *width > 0ULL) {
    prof->screen_width = static_cast<std::uint32_t>(
        std::clamp(*width, kMinScreenDimension, kMaxScreenDimension));
  }

  auto height = ExtractJsonUint64(json_text, "screen_height");
  if (!height) {
    height = ExtractJsonUint64(json_text, "height");
  }
  if (height && *height > 0ULL) {
    prof->screen_height = static_cast<std::uint32_t>(
        std::clamp(*height, kMinScreenDimension, kMaxScreenDimension));
  }

  auto dpr = ExtractJsonNumber(json_text, "dpr");
  if (!dpr) {
    dpr = ExtractJsonNumber(json_text, "device_pixel_ratio");
  }
  if (dpr && std::isfinite(*dpr) && *dpr > 0.0) {
    prof->dpr = std::clamp(*dpr, kMinDpr, kMaxDpr);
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

  if (auto socks_obj = ExtractJsonObjectSlice(json_text, "socks5_auth")) {
    if (auto enabled = ExtractJsonBool(*socks_obj, "enabled")) {
      prof->socks5_auth.enabled = *enabled;
    }
    if (auto host = ExtractJsonString(*socks_obj, "host")) {
      prof->socks5_auth.host = *host;
    }
    if (auto port = ExtractJsonUint64(*socks_obj, "port")) {
      if (*port >= 1ULL && *port <= 65535ULL) {
        prof->socks5_auth.port = static_cast<std::uint16_t>(*port);
      }
    }
    if (auto user = ExtractJsonString(*socks_obj, "username")) {
      prof->socks5_auth.username = *user;
    }
    if (auto pass = ExtractJsonString(*socks_obj, "password")) {
      prof->socks5_auth.password = *pass;
    }
    if (auto remote_dns = ExtractJsonBool(*socks_obj, "remote_dns")) {
      prof->socks5_auth.remote_dns = *remote_dns;
    }
  }

  res.ok = true;
  res.profile = std::move(prof);
  return res;
}

ProfileLoadResult PrismProfileLoader::LoadFromFile(const std::string& file_path) {
  ProfileLoadResult res;
  if (!IsValidProfilePath(file_path)) {
    res.error_message = "invalid profile file path";
    return res;
  }

  std::error_code ec;
  const std::filesystem::path fs_path(file_path);
  const std::filesystem::file_status st = std::filesystem::status(fs_path, ec);
  if (ec || !std::filesystem::exists(st)) {
    res.error_message = "cannot open profile file: " + file_path;
    return res;
  }
  if (!std::filesystem::is_regular_file(st)) {
    res.error_message = "profile path is not a regular file: " + file_path;
    return res;
  }

  const std::uintmax_t fsize = std::filesystem::file_size(fs_path, ec);
  if (ec || fsize > kMaxProfileFileBytes) {
    res.error_message = "profile file exceeds maximum allowed size";
    return res;
  }

  std::ifstream ifs(fs_path, std::ios::in | std::ios::binary);
  if (!ifs.is_open()) {
    res.error_message = "cannot open profile file: " + file_path;
    return res;
  }

  std::string buffer(kMaxProfileFileBytes + 1U, '\0');
  ifs.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
  if (ifs.bad()) {
    res.error_message = "I/O error reading profile file: " + file_path;
    return res;
  }
  const std::streamsize read_count = ifs.gcount();
  if (read_count < 0 ||
      static_cast<std::size_t>(read_count) > kMaxProfileFileBytes) {
    res.error_message = "profile file exceeds maximum allowed size";
    return res;
  }
  buffer.resize(static_cast<std::size_t>(read_count));
  return ParseJson(buffer, file_path);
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
