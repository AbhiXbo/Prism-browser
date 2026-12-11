// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "process_launcher.h"

#if defined(_WIN32)

#include "platform_compat.h"
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace prismd {

namespace {

bool IsValidProfileIdWin(const std::string& id) {
  if (id.empty() || id.size() > 128) return false;
  for (char c : id) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '-' || c == '_';
    if (!ok) return false;
  }
  return true;
}

std::string QuoteWinArg(const std::string& arg) {
  std::string out(1, '"');
  for (char c : arg) {
    if (c == '"') out += "\\\"";
    else out.push_back(c);
  }
  out.push_back('"');
  return out;
}

std::string EscapeJsonWin(const std::string& s) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '"') {
      out += "\\\"";
    } else if (c == '\\') {
      out += "\\\\";
    } else if (c == '\b') {
      out += "\\b";
    } else if (c == '\f') {
      out += "\\f";
    } else if (c == '\n') {
      out += "\\n";
    } else if (c == '\r') {
      out += "\\r";
    } else if (c == '\t') {
      out += "\\t";
    } else if (uc < 0x20) {
      out += "\\u00";
      out.push_back(kHex[(uc >> 4) & 0x0f]);
      out.push_back(kHex[uc & 0x0f]);
    } else {
      out.push_back(c);
    }
  }
  return out;
}

bool IsTestBinaryAllowedWin() {
  const char* v = std::getenv("PRISM_ALLOW_TEST_BINARY");
  return v != nullptr && std::strcmp(v, "1") == 0;
}

}  // namespace

ProcessLauncher::ProcessLauncher(std::filesystem::path data_dir)
    : data_dir_(std::move(data_dir)) {
  std::error_code ec;
  std::filesystem::create_directories(data_dir_ / "runtime_profiles", ec);
}

ProcessLauncher::~ProcessLauncher() { StopAll(); }

void ProcessLauncher::ReapExitedLocked() {
  for (auto it = running_.begin(); it != running_.end();) {
    HANDLE h = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE,
                             static_cast<DWORD>(it->second.pid));
    if (h == nullptr) {
      it = running_.erase(it);
      continue;
    }
    DWORD wait_rc = ::WaitForSingleObject(h, 0);
    ::CloseHandle(h);
    if (wait_rc == WAIT_OBJECT_0) {
      it = running_.erase(it);
    } else {
      ++it;
    }
  }
}

LaunchResult ProcessLauncher::LaunchProfile(const ProfileRecord& profile,
                                            const ProfileStore& store,
                                            const std::string& binary_path,
                                            uint16_t local_proxy_port,
                                            const std::string& capture_id) {
  LaunchResult res;
  if (!IsValidProfileIdWin(profile.id)) {
    res.error = "Invalid profile_id";
    return res;
  }
  const bool test_mode = IsTestBinaryAllowedWin();
  std::error_code bin_ec;

  std::string resolved_bin = binary_path;
  if (!test_mode) {
    bool verified_engine = false;
    for (const auto& eng : store.ListEngines()) {
      if (eng.engine == profile.engine_flavor &&
          store.VerifyEngineIntegrity(eng.engine, eng.version)) {
        if (resolved_bin.empty() || resolved_bin == eng.binary_path) {
          resolved_bin = eng.binary_path;
          verified_engine = true;
          break;
        }
      }
    }
    if (!verified_engine) {
      res.error =
          "No SHA-256 verified custom Prism engine installed for flavor '" +
          profile.engine_flavor +
          "'. Stock Chrome/Firefox faking is strictly refused.";
      return res;
    }
  }

  std::filesystem::path resolved_path(resolved_bin);
  if (resolved_path.empty() ||
      !std::filesystem::is_regular_file(resolved_path, bin_ec)) {
    res.error = "EngineNotInstalledError: verified executable not found";
    return res;
  }

  // Dev/CI shell scripts (POSIX shebang payloads) execute through bash when the
  // host provides one; production engines must be native Windows executables.
  std::filesystem::path launch_exe = resolved_path;
  std::filesystem::path shell_target;
  std::string ext = resolved_path.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  const bool native_exe =
      ext == ".exe" || ext == ".bat" || ext == ".cmd" || ext == ".com";
  if (!native_exe) {
    std::filesystem::path bash = "C:\\Program Files\\Git\\bin\\bash.exe";
    const char* env_bash = std::getenv("PRISM_BASH");
    if (env_bash != nullptr && *env_bash != '\0') {
      bash = env_bash;
    }
    if (!std::filesystem::is_regular_file(bash, bin_ec)) {
      res.error = "Engine binary is not a Windows executable";
      return res;
    }
    launch_exe = bash;
    shell_target = resolved_path;
  }

  std::lock_guard<std::mutex> lock(mu_);
  ReapExitedLocked();
  if (running_.find(profile.id) != running_.end()) {
    res.error = "Profile is already running";
    return res;
  }

  std::filesystem::path user_dir = data_dir_ / "runtime_profiles" / profile.id;
  std::error_code ec;
  std::filesystem::create_directories(user_dir, ec);
  std::filesystem::path cfg_path = user_dir / "prism_profile.json";
  (void)store;
  std::string cfg_json;
  cfg_json.reserve(256 + profile.id.size() + profile.name.size() +
                   profile.anchor_id.size() + profile.engine_flavor.size() +
                   capture_id.size());
  cfg_json += "{\"profile_id\":\"";
  cfg_json += EscapeJsonWin(profile.id);
  cfg_json += "\",\"name\":\"";
  cfg_json += EscapeJsonWin(profile.name);
  cfg_json += "\",\"anchor_id\":\"";
  cfg_json += EscapeJsonWin(profile.anchor_id);
  cfg_json += "\",\"engine_flavor\":\"";
  cfg_json += EscapeJsonWin(profile.engine_flavor);
  cfg_json += "\",\"capture_id\":\"";
  cfg_json += EscapeJsonWin(capture_id);
  cfg_json += "\",\"local_proxy_port\":";
  cfg_json += std::to_string(local_proxy_port);
  cfg_json += ",\"js_injection\":false}\n";
  if (!prismd::platform::WriteFileDurable(user_dir / "prism_profile.json.tmp", cfg_path, cfg_json, false)) {
    res.error = "Failed to write native engine profile config";
    return res;
  }

  std::ostringstream cmd;
  cmd << QuoteWinArg(launch_exe.string());
  if (!shell_target.empty()) {
    cmd << " " << QuoteWinArg(shell_target.string());
  }
  cmd << " " << QuoteWinArg("--user-data-dir=" + user_dir.string())
      << " " << QuoteWinArg("--prism-profile=" + cfg_path.string());
  if (local_proxy_port > 0) {
    cmd << " " << QuoteWinArg("--proxy-server=http://127.0.0.1:" + std::to_string(local_proxy_port));
  }
  std::string cmdline = cmd.str();

  STARTUPINFOA si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!::CreateProcessA(launch_exe.string().c_str(), cmdline.data(), nullptr,
                        nullptr, FALSE, CREATE_NEW_PROCESS_GROUP, nullptr,
                        nullptr, &si, &pi)) {
    res.error = "CreateProcessA failed";
    return res;
  }
  ::CloseHandle(pi.hThread);
  ::CloseHandle(pi.hProcess);

  RunningProcessInfo info;
  info.profile_id = profile.id;
  info.pid = static_cast<pid_t>(pi.dwProcessId);
  info.binary_path = resolved_bin;
  info.profile_config_path = cfg_path.string();
  info.user_data_dir = user_dir.string();
  info.proxy_port = local_proxy_port;

  running_[profile.id] = info;
  res.ok = true;
  res.info = info;
  return res;
}

bool ProcessLauncher::StopProfile(const std::string& profile_id) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = running_.find(profile_id);
  if (it == running_.end()) return false;
  HANDLE h = ::OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE,
                           static_cast<DWORD>(it->second.pid));
  if (h != nullptr) {
    ::TerminateProcess(h, 0);
    ::WaitForSingleObject(h, 2000);
    ::CloseHandle(h);
  }
  running_.erase(it);
  return true;
}

std::vector<RunningProcessInfo> ProcessLauncher::ListRunning() {
  std::lock_guard<std::mutex> lock(mu_);
  ReapExitedLocked();
  std::vector<RunningProcessInfo> out;
  out.reserve(running_.size());
  for (const auto& kv : running_) out.push_back(kv.second);
  return out;
}

void ProcessLauncher::StopAll() {
  std::lock_guard<std::mutex> lock(mu_);
  for (const auto& kv : running_) {
    HANDLE h = ::OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE,
                             static_cast<DWORD>(kv.second.pid));
    if (h != nullptr) {
      ::TerminateProcess(h, 0);
      ::WaitForSingleObject(h, 2000);
      ::CloseHandle(h);
    }
  }
  running_.clear();
}

}  // namespace prismd

#else

#include <cctype>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <string_view>
#include <sys/stat.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#include <sys/wait.h>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <unordered_set>

extern char** environ;

namespace prismd {

namespace {

class ScopedFd {
 public:
  ScopedFd() = default;
  explicit ScopedFd(int fd) : fd_(fd) {}
  ~ScopedFd() { Reset(); }

  ScopedFd(const ScopedFd&) = delete;
  ScopedFd& operator=(const ScopedFd&) = delete;

  ScopedFd(ScopedFd&& other) noexcept : fd_(other.fd_) { other.fd_ = -1; }
  ScopedFd& operator=(ScopedFd&& other) noexcept {
    if (this != &other) {
      Reset();
      fd_ = other.fd_;
      other.fd_ = -1;
    }
    return *this;
  }

  int get() const { return fd_; }

  void Reset(int new_fd = -1) noexcept {
    if (fd_ >= 0) {
      ::close(fd_);
    }
    fd_ = new_fd;
  }

 private:
  int fd_ = -1;
};

std::string SafeStrerror(int errnum) {
  return std::system_category().message(errnum);
}

bool HasControlChars(std::string_view s) {
  for (char c : s) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '\0' || c == '\r' || c == '\n' || uc < 0x20 || uc == 0x7f) {
      return true;
    }
  }
  return false;
}

bool IsWhitespaceOnly(std::string_view s) {
  for (char c : s) {
    if (!std::isspace(static_cast<unsigned char>(c))) {
      return false;
    }
  }
  return true;
}

bool HasPathTraversal(std::string_view id) {
  if (id.empty() || id == "." || id == "..") {
    return true;
  }
  if (id.find('/') != std::string_view::npos ||
      id.find('\\') != std::string_view::npos ||
      id.find("..") != std::string_view::npos) {
    return true;
  }
  return false;
}

bool HasParentTraversalSegment(std::string_view path) {
  std::size_t pos = 0;
  while (pos < path.size()) {
    const std::size_t sep = path.find_first_of("/\\", pos);
    const std::size_t end = (sep == std::string_view::npos) ? path.size() : sep;
    const std::string_view segment = path.substr(pos, end - pos);
    if (segment == "..") {
      return true;
    }
    if (sep == std::string_view::npos) {
      break;
    }
    pos = sep + 1;
  }
  return false;
}

std::filesystem::path StripTrailingSeparators(const std::filesystem::path& p) {
  std::string s = p.string();
  while (s.size() > 1 && (s.back() == '/' || s.back() == '\\')) {
    s.pop_back();
  }
  return std::filesystem::path(std::move(s));
}

bool IsSymlinkPath(const std::filesystem::path& p) {
  const auto clean = StripTrailingSeparators(p);
  std::error_code ec;
  const auto st = std::filesystem::symlink_status(clean, ec);
  if (ec) {
    return ec == std::errc::too_many_symbolic_link_levels;
  }
  return std::filesystem::is_symlink(st);
}

bool WriteAllFd(int fd, const void* data, std::size_t len) {
  if (fd < 0 || (len > 0 && data == nullptr)) {
    return false;
  }
  const char* p = static_cast<const char*>(data);
  while (len > 0) {
    const ssize_t w = ::write(fd, p, len);
    if (w < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    if (w == 0) return false;
    p += w;
    len -= static_cast<std::size_t>(w);
  }
  return true;
}

int SafeKillPid(pid_t pid, int sig) noexcept {
  if (pid <= 0) {
    errno = EINVAL;
    return -1;
  }
  return ::kill(pid, sig);
}

pid_t WaitPidNoIntr(pid_t pid, int* status, int options) noexcept {
  if (pid <= 0) {
    errno = EINVAL;
    return -1;
  }
  pid_t rc = -1;
  do {
    rc = ::waitpid(pid, status, options);
  } while (rc < 0 && errno == EINTR);
  return rc;
}

bool IsValidEnvKey(std::string_view key) {
  static constexpr std::size_t kMaxEnvKeyBytes = 256;
  if (key.empty() || key.size() > kMaxEnvKeyBytes) {
    return false;
  }
  for (char c : key) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '=' || c == '\0' || c == '(' || c == ')' ||
        uc < 0x20 || uc >= 0x7f || std::isspace(uc)) {
      return false;
    }
  }
  return true;
}

bool IsBlockedEnvKey(std::string_view key) {
  if (key.rfind("BASH_FUNC_", 0) == 0) {
    return true;
  }
  return key == "LD_PRELOAD" || key == "LD_AUDIT" || key == "LD_DEBUG" ||
         key == "LD_DEBUG_OUTPUT" || key == "LD_PROFILE" ||
         key == "LD_DYNAMIC_WEAK" || key == "LD_ORIGIN_PATH" ||
         key == "DYLD_INSERT_LIBRARIES" || key == "DYLD_FORCE_FLAT_NAMESPACE" ||
         key == "BASH_ENV" || key == "ENV" || key == "IFS" ||
         key == "PROMPT_COMMAND" || key == "CDPATH" || key == "GLOBIGNORE";
}

std::string SanitizeEnvValue(std::string_view val, std::size_t max_len) {
  std::string out;
  out.reserve(val.size() < max_len ? val.size() : max_len);
  for (char c : val) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '\0' || uc < 0x20 || uc == 0x7f) {
      continue;
    }
    if (out.size() >= max_len) {
      break;
    }
    out.push_back(c);
  }
  return out;
}

std::vector<std::string> BuildSanitizedEnvironment(std::size_t max_entries,
                                                   std::size_t max_entry_bytes,
                                                   std::size_t max_total_bytes) {
  std::vector<std::string> sanitized;
  if (environ == nullptr || max_entries == 0 || max_entry_bytes == 0 ||
      max_total_bytes == 0) {
    return sanitized;
  }
  std::unordered_set<std::string> seen_keys;
  std::size_t total_bytes = 0;

  for (char** ep = environ; *ep != nullptr && sanitized.size() < max_entries; ++ep) {
    const std::string_view entry(*ep);
    const auto eq = entry.find('=');
    if (eq == std::string_view::npos || eq == 0 || eq + 1 > max_entry_bytes) {
      continue;
    }
    const std::string_view key = entry.substr(0, eq);
    if (key.empty() || key.find('=') != std::string_view::npos ||
        !IsValidEnvKey(key) || IsBlockedEnvKey(key)) {
      continue;
    }
    if (!seen_keys.emplace(key).second) {
      continue;
    }
    const std::size_t max_val_len = max_entry_bytes - (eq + 1);
    std::string clean_entry;
    clean_entry.reserve(key.size() + 1 +
                        (entry.size() - eq - 1 < max_val_len ? entry.size() - eq - 1
                                                             : max_val_len));
    clean_entry.append(key);
    clean_entry.push_back('=');
    clean_entry.append(SanitizeEnvValue(entry.substr(eq + 1), max_val_len));

    const std::size_t entry_cost = clean_entry.size() + 1;
    if (entry_cost > max_total_bytes || total_bytes > max_total_bytes - entry_cost) {
      continue;
    }
    total_bytes += entry_cost;
    sanitized.push_back(std::move(clean_entry));
  }
  return sanitized;
}

bool MoveFdAboveStdio(int& fd) noexcept {
  if (fd >= 3) {
    const int flags = ::fcntl(fd, F_GETFD, 0);
    if (flags < 0 || ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC) != 0) {
      return false;
    }
    return true;
  }
  if (fd < 0) {
    errno = EBADF;
    return false;
  }
#ifdef F_DUPFD_CLOEXEC
  const int new_fd = ::fcntl(fd, F_DUPFD_CLOEXEC, 3);
#else
  const int new_fd = ::fcntl(fd, F_DUPFD, 3);
  if (new_fd >= 0 && ::fcntl(new_fd, F_SETFD, FD_CLOEXEC) != 0) {
    const int saved_errno = errno;
    ::close(new_fd);
    errno = saved_errno;
    return false;
  }
#endif
  if (new_fd < 0) {
    return false;
  }
  ::close(fd);
  fd = new_fd;
  return true;
}

bool CreateCloexecPipe(int pipe_fds[2]) {
  pipe_fds[0] = -1;
  pipe_fds[1] = -1;
#ifdef __linux__
  if (::pipe2(pipe_fds, O_CLOEXEC) != 0) {
    return false;
  }
#else
  if (::pipe(pipe_fds) != 0) {
    return false;
  }
  if (::fcntl(pipe_fds[0], F_SETFD, FD_CLOEXEC) != 0 ||
      ::fcntl(pipe_fds[1], F_SETFD, FD_CLOEXEC) != 0) {
    const int saved_errno = errno;
    ::close(pipe_fds[0]);
    ::close(pipe_fds[1]);
    pipe_fds[0] = -1;
    pipe_fds[1] = -1;
    errno = saved_errno;
    return false;
  }
#endif
  if (!MoveFdAboveStdio(pipe_fds[0]) || !MoveFdAboveStdio(pipe_fds[1])) {
    const int saved_errno = errno;
    if (pipe_fds[0] >= 0) ::close(pipe_fds[0]);
    if (pipe_fds[1] >= 0) ::close(pipe_fds[1]);
    pipe_fds[0] = -1;
    pipe_fds[1] = -1;
    errno = saved_errno;
    return false;
  }
  return true;
}

std::string EscapeJson(const std::string& s) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '"') {
      out += "\\\"";
    } else if (c == '\\') {
      out += "\\\\";
    } else if (c == '\b') {
      out += "\\b";
    } else if (c == '\f') {
      out += "\\f";
    } else if (c == '\n') {
      out += "\\n";
    } else if (c == '\r') {
      out += "\\r";
    } else if (c == '\t') {
      out += "\\t";
    } else if (uc < 0x20) {
      out += "\\u00";
      out.push_back(kHex[(uc >> 4) & 0x0f]);
      out.push_back(kHex[uc & 0x0f]);
    } else {
      out.push_back(c);
    }
  }
  return out;
}

bool IsTestBinaryAllowed() {
  const char* v = std::getenv("PRISM_ALLOW_TEST_BINARY");
  return v != nullptr && std::strcmp(v, "1") == 0;
}

}  // namespace

ProcessLauncher::ProcessLauncher(std::filesystem::path data_dir)
    : data_dir_(std::move(data_dir)) {
  const std::string data_dir_str = data_dir_.string();
  const auto profiles_root = data_dir_ / "profiles";
  if (!data_dir_.empty() && data_dir_str.size() <= kMaxArgBytes &&
      !IsWhitespaceOnly(data_dir_str) && !HasControlChars(data_dir_str) &&
      !HasParentTraversalSegment(data_dir_str) &&
      !IsSymlinkPath(data_dir_) && !IsSymlinkPath(profiles_root)) {
    std::error_code ec;
    std::filesystem::create_directories(profiles_root, ec);
  }
}

ProcessLauncher::~ProcessLauncher() { StopAll(); }

void ProcessLauncher::ReapExitedLocked() {
  for (auto it = running_.begin(); it != running_.end();) {
    if (it->second.pid <= 0) {
      it = running_.erase(it);
      continue;
    }
    int status = 0;
    const pid_t rc = WaitPidNoIntr(it->second.pid, &status, WNOHANG);
    if (rc == it->second.pid || (rc < 0 && errno == ECHILD)) {
      it = running_.erase(it);
    } else {
      ++it;
    }
  }
}

LaunchResult ProcessLauncher::LaunchProfile(const ProfileRecord& profile,
                                            const ProfileStore& store,
                                            const std::string& binary_path,
                                            uint16_t local_proxy_port,
                                            const std::string& capture_id) {
  std::lock_guard<std::mutex> lock(mu_);
  ReapExitedLocked();

  // Validate data directory, profile ID, and launch arguments before any filesystem or process work.
  const std::string data_dir_str = data_dir_.string();
  if (data_dir_.empty() || data_dir_str.size() > kMaxArgBytes ||
      IsWhitespaceOnly(data_dir_str) || HasControlChars(data_dir_str) ||
      HasParentTraversalSegment(data_dir_str)) {
    return {false, "Invalid launch spec: data_dir is empty, overlength, or contains forbidden control characters or path traversal", {}};
  }
  if (profile.id.empty() || profile.id.size() > kMaxProfileIdBytes ||
      IsWhitespaceOnly(profile.id) || HasControlChars(profile.id) ||
      HasPathTraversal(profile.id)) {
    return {false, "Invalid profile_id: must be non-empty without control characters or path traversal", {}};
  }
  if (HasControlChars(binary_path)) {
    return {false, "Invalid executable path: contains forbidden control characters", {}};
  }
  if (!binary_path.empty() && IsWhitespaceOnly(binary_path)) {
    return {false, "Invalid executable path: must not be whitespace-only", {}};
  }
  if (binary_path.size() > kMaxArgBytes) {
    return {false, "Invalid executable path: exceeds maximum allowed length", {}};
  }
  if (HasParentTraversalSegment(binary_path)) {
    return {false, "Invalid executable path: contains path traversal", {}};
  }
  if (!binary_path.empty() &&
      (binary_path.front() == '-' || binary_path.back() == '/')) {
    return {false, "Invalid executable path: must not start with '-' or end with '/'", {}};
  }
  if (HasControlChars(profile.engine_flavor) ||
      HasControlChars(profile.anchor_id) ||
      HasControlChars(profile.name) ||
      HasControlChars(capture_id)) {
    return {false, "Invalid profile arguments: contains forbidden control characters", {}};
  }
  if (profile.engine_flavor.empty() || IsWhitespaceOnly(profile.engine_flavor)) {
    return {false, "Invalid launch spec: engine_flavor must be non-empty", {}};
  }
  if (profile.engine_flavor.size() > kMaxMetadataBytes ||
      profile.anchor_id.size() > kMaxMetadataBytes ||
      profile.name.size() > kMaxMetadataBytes ||
      capture_id.size() > kMaxMetadataBytes) {
    return {false, "Invalid profile arguments: metadata field exceeds maximum allowed length", {}};
  }

  if (running_.count(profile.id)) {
    return {false, "Profile is already running", running_[profile.id]};
  }

  // Enforce Zero-Stock-Chrome-Faking: require registered & SHA-256 verified Prism engine
  // unless explicit E2E test mode (PRISM_ALLOW_TEST_BINARY=1) is enabled.
  std::string resolved_bin = binary_path;
  bool verified_engine = false;
  auto engines = store.ListEngines();
  for (const auto& eng : engines) {
    if (eng.engine == profile.engine_flavor &&
        store.VerifyEngineIntegrity(eng.engine, eng.version)) {
      if (resolved_bin.empty() || resolved_bin == eng.binary_path) {
        resolved_bin = eng.binary_path;
        verified_engine = true;
        break;
      }
    }
  }

  if (!verified_engine && !IsTestBinaryAllowed()) {
    return {false,
            "No SHA-256 verified custom Prism engine installed for flavor '" +
                profile.engine_flavor +
                "'. Stock Chrome/Firefox faking is strictly refused.",
            {}};
  }

  if (resolved_bin.empty() || IsWhitespaceOnly(resolved_bin) ||
      HasControlChars(resolved_bin) || resolved_bin.size() > kMaxArgBytes ||
      HasParentTraversalSegment(resolved_bin) ||
      resolved_bin.front() == '-' || resolved_bin.back() == '/') {
    return {false, "Invalid executable path: empty, overlength, or contains forbidden control characters or path traversal", {}};
  }

  struct stat bin_st {};
  if (::stat(resolved_bin.c_str(), &bin_st) != 0) {
    const int stat_errno = errno;
    if (stat_errno == ENOENT || stat_errno == ENOTDIR) {
      return {false, "Engine binary does not exist: " + resolved_bin, {}};
    }
    return {false,
            "Engine binary is inaccessible (" + SafeStrerror(stat_errno) +
                "): " + resolved_bin,
            {}};
  }
  if (S_ISDIR(bin_st.st_mode)) {
    return {false,
            "Engine binary path is a directory, not an executable file: " +
                resolved_bin,
            {}};
  }
  if (!S_ISREG(bin_st.st_mode)) {
    return {false,
            "Engine binary path is not a regular file: " + resolved_bin,
            {}};
  }
  if (::access(resolved_bin.c_str(), X_OK) != 0) {
    const int access_errno = errno;
    return {false,
            "Engine binary is not executable (" + SafeStrerror(access_errno) +
                "): " + resolved_bin,
            {}};
  }

  const auto profiles_root = (data_dir_ / "profiles").lexically_normal();
  const auto prof_dir = (profiles_root / profile.id).lexically_normal();
  if (prof_dir.parent_path() != profiles_root) {
    return {false, "Invalid profile_id: resolved path escapes profiles directory", {}};
  }
  const auto user_data = prof_dir / "user_data";
  const auto cfg_path = prof_dir / "prism_profile.json";

  const std::string user_data_str = user_data.string();
  const std::string cfg_path_str = cfg_path.string();
  if (user_data_str.empty() || user_data_str.size() > kMaxArgBytes ||
      cfg_path_str.empty() || cfg_path_str.size() > kMaxArgBytes ||
      HasControlChars(user_data_str) || HasParentTraversalSegment(user_data_str) ||
      HasControlChars(cfg_path_str) || HasParentTraversalSegment(cfg_path_str)) {
    return {false, "Invalid profile paths: empty, overlength, or contains forbidden control characters or path traversal", {}};
  }
  if (IsSymlinkPath(data_dir_) || IsSymlinkPath(profiles_root) ||
      IsSymlinkPath(prof_dir) || IsSymlinkPath(user_data) ||
      IsSymlinkPath(cfg_path)) {
    return {false, "Invalid profile paths: symlinks are not permitted in profile directory hierarchy", {}};
  }

  std::vector<std::string> args;
  args.push_back(resolved_bin);
  args.push_back("--prism-profile=" + cfg_path_str);
  args.push_back("--user-data-dir=" + user_data_str);
  args.push_back("--no-first-run");
  if (local_proxy_port > 0) {
    args.push_back("--proxy-server=http://127.0.0.1:" + std::to_string(local_proxy_port));
  }

  if (args.empty() || args.size() > kMaxArgsCount) {
    return {false, "Invalid launch arguments: empty or exceeds maximum argument count", {}};
  }
  std::size_t total_arg_bytes = 0;
  for (const auto& arg : args) {
    if (arg.empty() || arg.size() > kMaxArgBytes || HasControlChars(arg)) {
      return {false, "Invalid launch argument: empty, overlength, or contains forbidden control characters", {}};
    }
    const std::size_t arg_cost = arg.size() + 1;
    if (arg_cost > kMaxTotalArgBytes ||
        total_arg_bytes > kMaxTotalArgBytes - arg_cost) {
      return {false, "Invalid launch arguments: total argument length exceeds maximum bound", {}};
    }
    total_arg_bytes += arg_cost;
  }

  std::error_code dir_ec;
  std::filesystem::create_directories(user_data, dir_ec);
  if (dir_ec) {
    return {false, "Failed to create profile data directory: " + dir_ec.message(), {}};
  }
  // Re-verify post-creation to close symlink/type TOCTOU windows.
  if (IsSymlinkPath(data_dir_) || IsSymlinkPath(profiles_root) ||
      IsSymlinkPath(prof_dir) || IsSymlinkPath(user_data) ||
      IsSymlinkPath(cfg_path)) {
    return {false, "Invalid profile paths: symlinks are not permitted in profile directory hierarchy", {}};
  }
  std::error_code type_ec;
  if (!std::filesystem::is_directory(prof_dir, type_ec) || type_ec ||
      !std::filesystem::is_directory(user_data, type_ec) || type_ec) {
    return {false, "Invalid profile paths: profile directories are not valid directories", {}};
  }
  std::error_code canon_root_ec;
  std::error_code canon_prof_ec;
  std::error_code canon_user_ec;
  const auto canon_root = std::filesystem::canonical(profiles_root, canon_root_ec);
  const auto canon_prof = std::filesystem::canonical(prof_dir, canon_prof_ec);
  const auto canon_user_data = std::filesystem::canonical(user_data, canon_user_ec);
  if (canon_root_ec || canon_prof_ec || canon_user_ec ||
      canon_prof.parent_path() != canon_root ||
      canon_prof.filename() != profile.id ||
      canon_user_data.parent_path() != canon_prof ||
      canon_user_data.filename() != "user_data") {
    return {false, "Invalid profile paths: canonicalized profile directory escapes profiles root", {}};
  }
  (void)::chmod(prof_dir.c_str(), 0700);
  (void)::chmod(user_data_str.c_str(), 0700);

  {
    std::string cfg_json;
    cfg_json.reserve(256 + profile.id.size() + profile.name.size() +
                     profile.anchor_id.size() + profile.engine_flavor.size() +
                     capture_id.size());
    cfg_json += "{\"profile_id\":\"";
    cfg_json += EscapeJson(profile.id);
    cfg_json += "\",\"name\":\"";
    cfg_json += EscapeJson(profile.name);
    cfg_json += "\",\"anchor_id\":\"";
    cfg_json += EscapeJson(profile.anchor_id);
    cfg_json += "\",\"engine_flavor\":\"";
    cfg_json += EscapeJson(profile.engine_flavor);
    cfg_json += "\",\"capture_id\":\"";
    cfg_json += EscapeJson(capture_id);
    cfg_json += "\",\"local_proxy_port\":";
    cfg_json += std::to_string(local_proxy_port);
    cfg_json += ",\"js_injection\":false}\n";

    int raw_cfg_fd = -1;
    do {
      raw_cfg_fd = ::open(
          cfg_path_str.c_str(),
          O_CREAT | O_WRONLY | O_TRUNC | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK,
          0600);
    } while (raw_cfg_fd < 0 && errno == EINTR);
    ScopedFd cfg_fd(raw_cfg_fd);
    if (cfg_fd.get() < 0) {
      return {false, "Failed to open profile config for writing: " + cfg_path_str, {}};
    }
    struct stat cfg_st {};
    if (::fstat(cfg_fd.get(), &cfg_st) != 0 || !S_ISREG(cfg_st.st_mode)) {
      return {false, "Failed to verify profile config as regular file: " + cfg_path_str, {}};
    }
    (void)::fchmod(cfg_fd.get(), 0600);
    if (!WriteAllFd(cfg_fd.get(), cfg_json.data(), cfg_json.size())) {
      return {false, "Failed to write profile config: " + cfg_path_str, {}};
    }
  }

  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (auto& s : args) argv.push_back(s.data());
  argv.push_back(nullptr);

  std::vector<std::string> env_storage =
      BuildSanitizedEnvironment(kMaxEnvEntries, kMaxEnvEntryBytes, kMaxTotalEnvBytes);
  // The engine startup hook reads PRISM_PROFILE_PATH from the environment in
  // child content processes, which inherit it through execve(). Drop any
  // inherited value first so a stale path cannot shadow this launch.
  for (auto it = env_storage.begin(); it != env_storage.end();) {
    if (it->rfind("PRISM_PROFILE_PATH=", 0) == 0) {
      it = env_storage.erase(it);
    } else {
      ++it;
    }
  }
  const std::string prism_env_entry = "PRISM_PROFILE_PATH=" + cfg_path_str;
  std::size_t env_bytes = 0;
  for (const auto& entry : env_storage) {
    env_bytes += entry.size() + 1;
  }
  if (env_storage.size() >= kMaxEnvEntries ||
      prism_env_entry.size() + 1 > kMaxEnvEntryBytes ||
      prism_env_entry.size() + 1 > kMaxTotalEnvBytes - env_bytes) {
    return {false,
            "Invalid launch environment: PRISM_PROFILE_PATH exceeds limits",
            {}};
  }
  env_storage.push_back(prism_env_entry);
  std::vector<char*> envp;
  envp.reserve(env_storage.size() + 1);
  for (auto& entry : env_storage) envp.push_back(entry.data());
  envp.push_back(nullptr);

  // Atomic CLOEXEC pipe to report child execve() failures cleanly without leaking FDs.
  int pipe_fds[2] = {-1, -1};
  if (!CreateCloexecPipe(pipe_fds)) {
    return {false, "pipe() failed: " + SafeStrerror(errno), {}};
  }
  ScopedFd err_read_fd(pipe_fds[0]);
  ScopedFd err_write_fd(pipe_fds[1]);

  const long open_max = ::sysconf(_SC_OPEN_MAX);
  static constexpr int kFallbackMaxFdCap = 65536;
  const int max_fd_to_close =
      (open_max > 3 && open_max <= kFallbackMaxFdCap)
          ? static_cast<int>(open_max)
          : kFallbackMaxFdCap;

  // Resolve raw C pointers before fork() so child uses only async-signal-safe calls.
  const char* const bin_cstr = resolved_bin.c_str();
  char* const* const argv_ptr = argv.data();
  char* const* const envp_ptr = envp.data();
  const int read_fd_raw = err_read_fd.get();
  const int write_fd_raw = err_write_fd.get();

  pid_t pid = ::fork();
  if (pid < 0) {
    return {false, "fork() failed: " + SafeStrerror(errno), {}};
  }
  if (pid == 0) {
    // Child lifecycle is managed by ProcessLauncher::StopAll() on daemon exit
    // (avoid PR_SET_PDEATHSIG in short-lived HTTP worker threads on Linux).
    ::close(read_fd_raw);
    // Guarantee FD_CLOEXEC on the error-reporting pipe write end before execve().
    const int wflags = ::fcntl(write_fd_raw, F_GETFD, 0);
    if (wflags >= 0) {
      (void)::fcntl(write_fd_raw, F_SETFD, wflags | FD_CLOEXEC);
    }

    bool closed_via_range = false;
#if defined(__linux__) && defined(SYS_close_range)
    if (write_fd_raw >= 3) {
      long rc1 = 0;
      if (write_fd_raw > 3) {
        rc1 = ::syscall(SYS_close_range, 3U,
                        static_cast<unsigned int>(write_fd_raw - 1), 0U);
      }
      const long rc2 = ::syscall(
          SYS_close_range, static_cast<unsigned int>(write_fd_raw + 1), ~0U, 0U);
      if (rc1 == 0 && rc2 == 0) {
        closed_via_range = true;
      }
    }
#endif
    if (!closed_via_range) {
      for (int fd = 3; fd < max_fd_to_close; ++fd) {
        if (fd != write_fd_raw) {
          ::close(fd);
        }
      }
    }
    ::execve(bin_cstr, argv_ptr, envp_ptr);
    const int exec_errno = errno;
    const char* err_src = reinterpret_cast<const char*>(&exec_errno);
    std::size_t err_rem = sizeof(exec_errno);
    while (err_rem > 0) {
      const ssize_t w = ::write(write_fd_raw, err_src, err_rem);
      if (w < 0) {
        if (errno == EINTR) continue;
        break;
      }
      if (w == 0) break;
      err_src += w;
      err_rem -= static_cast<std::size_t>(w);
    }
    ::close(write_fd_raw);
    ::_exit(127);
  }

  err_write_fd.Reset();

  int child_errno = 0;
  ssize_t bytes_read = 0;
  bool read_failed = false;
  int read_errnum = 0;
  char* dst = reinterpret_cast<char*>(&child_errno);
  while (bytes_read < static_cast<ssize_t>(sizeof(child_errno))) {
    const ssize_t n = ::read(
        err_read_fd.get(), dst + bytes_read,
        sizeof(child_errno) - static_cast<size_t>(bytes_read));
    if (n > 0) {
      bytes_read += n;
    } else if (n == 0) {
      break;
    } else if (errno == EINTR) {
      continue;
    } else {
      read_failed = true;
      read_errnum = errno;
      break;
    }
  }
  err_read_fd.Reset();

  if (read_failed) {
    (void)SafeKillPid(pid, SIGKILL);
    int status = 0;
    (void)WaitPidNoIntr(pid, &status, 0);
    return {false,
            "Failed to read child exec status for '" + resolved_bin + "': " +
                SafeStrerror(read_errnum),
            {}};
  }

  if (bytes_read > 0) {
    int status = 0;
    (void)WaitPidNoIntr(pid, &status, 0);
    if (bytes_read == static_cast<ssize_t>(sizeof(child_errno))) {
      return {false,
              "Failed to execute engine binary '" + resolved_bin + "': " +
                  SafeStrerror(child_errno),
              {}};
    }
    return {false,
            "Failed to execute engine binary '" + resolved_bin +
                "': truncated child error status",
            {}};
  }

  RunningProcessInfo info;
  info.profile_id = profile.id;
  info.pid = pid;
  info.binary_path = resolved_bin;
  info.profile_config_path = cfg_path_str;
  info.user_data_dir = user_data_str;
  info.proxy_port = local_proxy_port;

  running_[profile.id] = info;
  return {true, "", info};
}

bool ProcessLauncher::StopProfile(const std::string& profile_id) {
  if (profile_id.empty() || profile_id.size() > kMaxProfileIdBytes ||
      IsWhitespaceOnly(profile_id) || HasControlChars(profile_id) ||
      HasPathTraversal(profile_id)) {
    return false;
  }
  pid_t pid = -1;
  {
    std::lock_guard<std::mutex> lock(mu_);
    ReapExitedLocked();
    auto it = running_.find(profile_id);
    if (it == running_.end()) return false;
    pid = it->second.pid;
    // Claim and remove the entry atomically under mu_ so concurrent StopProfile
    // calls cannot race to signal a recycled PID.
    running_.erase(it);
    if (pid <= 0) {
      return false;
    }
  }

  if (SafeKillPid(pid, SIGTERM) < 0 && errno == ESRCH) {
    int status = 0;
    (void)WaitPidNoIntr(pid, &status, WNOHANG);
    return true;
  }
  for (int i = 0; i < 20; ++i) {
    int status = 0;
    const pid_t rc = WaitPidNoIntr(pid, &status, WNOHANG);
    if (rc == pid || (rc < 0 && errno == ECHILD)) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }

  (void)SafeKillPid(pid, SIGKILL);
  int status = 0;
  (void)WaitPidNoIntr(pid, &status, 0);
  return true;
}

std::vector<RunningProcessInfo> ProcessLauncher::ListRunning() {
  std::lock_guard<std::mutex> lock(mu_);
  ReapExitedLocked();
  std::vector<RunningProcessInfo> out;
  for (const auto& kv : running_) out.push_back(kv.second);
  return out;
}

void ProcessLauncher::StopAll() {
  std::vector<std::string> ids;
  {
    std::lock_guard<std::mutex> lock(mu_);
    for (const auto& kv : running_) ids.push_back(kv.first);
  }
  for (const auto& id : ids) StopProfile(id);
}

}  // namespace prismd

#endif  // defined(_WIN32)
