// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Header-only C++20 cross-platform compatibility primitives for prismd
// (Linux, macOS, and Windows).

#ifndef PRISMD_PLATFORM_COMPAT_H_
#define PRISMD_PLATFORM_COMPAT_H_

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <ctime>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <sys/stat.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#elif defined(__linux__)
#include <csignal>
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <unistd.h>
#else
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace prismd::platform {

// Returns the canonical lowercase platform identifier:
// "linux", "macos", or "windows" (or "unknown" on unsupported targets).
inline constexpr const char* PlatformName() noexcept {
#if defined(__linux__)
  return "linux";
#elif defined(__APPLE__)
  return "macos";
#elif defined(_WIN32)
  return "windows";
#else
  return "unknown";
#endif
}

// RAII Winsock 2.2 initializer (no-op on POSIX platforms).
class WinsockInitGuard {
 public:
  WinsockInitGuard() noexcept {
#if defined(_WIN32)
    WSADATA wsa{};
    initialized_ = (::WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
#else
    initialized_ = true;
#endif
  }
  ~WinsockInitGuard() noexcept {
#if defined(_WIN32)
    if (initialized_) {
      ::WSACleanup();
    }
#endif
  }
  WinsockInitGuard(const WinsockInitGuard&) = delete;
  WinsockInitGuard& operator=(const WinsockInitGuard&) = delete;
  bool ok() const noexcept { return initialized_; }

 private:
  bool initialized_ = false;
};

// Portable send(2) flag to suppress SIGPIPE on Linux without breaking macOS/Windows.
#if defined(MSG_NOSIGNAL)
inline constexpr int kSendNoSignal = MSG_NOSIGNAL;
#else
inline constexpr int kSendNoSignal = 0;
#endif

// Disables SIGPIPE on a socket on macOS/BSD via SO_NOSIGPIPE (no-op elsewhere).
inline void DisableSigPipe(int fd) noexcept {
#if defined(SO_NOSIGPIPE)
  if (fd >= 0) {
    int one = 1;
    (void)::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
  }
#else
  (void)fd;
#endif
}

// Closes a socket descriptor safely across POSIX (Linux/macOS) and Winsock
// (Windows). Negative descriptors are ignored as a no-op.
inline void CloseSocket(int fd) noexcept {
  if (fd < 0) {
    return;
  }
#if defined(_WIN32)
  ::closesocket(static_cast<SOCKET>(fd));
#else
  ::close(fd);
#endif
}

// Portable UTC time conversion (gmtime_s on Windows, gmtime_r on POSIX).
inline bool GmTimeUtc(std::time_t t, std::tm* out) noexcept {
  if (!out) {
    return false;
  }
#if defined(_WIN32)
  return ::gmtime_s(out, &t) == 0;
#else
  return ::gmtime_r(&t, out) != nullptr;
#endif
}

// Portable current process ID.
inline long long GetCurrentPid() noexcept {
#if defined(_WIN32)
  return static_cast<long long>(::_getpid());
#else
  return static_cast<long long>(::getpid());
#endif
}

// Portable durable write to a temporary file followed by atomic rename.
// Uses POSIX O_NOFOLLOW + 0600 + fsync + parent dir fsync on Unix/macOS,
// and _open/_write/_commit/_close + std::filesystem::rename on Windows.
inline bool WriteFileDurable(const std::filesystem::path& tmp,
                             const std::filesystem::path& target,
                             std::string_view content,
                             bool sync_parent_dir = false) {
#if defined(_WIN32)
  const int fd = ::_open(tmp.string().c_str(),
                         _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY,
                         _S_IREAD | _S_IWRITE);
  if (fd < 0) {
    return false;
  }
  const char* ptr = content.data();
  std::size_t rem = content.size();
  while (rem > 0) {
    const unsigned int chunk =
        static_cast<unsigned int>(std::min<std::size_t>(rem, 1U << 20));
    const int written = ::_write(fd, ptr, chunk);
    if (written <= 0) {
      ::_close(fd);
      std::error_code rm_ec;
      std::filesystem::remove(tmp, rm_ec);
      return false;
    }
    ptr += written;
    rem -= static_cast<std::size_t>(written);
  }
  if (::_commit(fd) != 0) {
    ::_close(fd);
    std::error_code rm_ec;
    std::filesystem::remove(tmp, rm_ec);
    return false;
  }
  if (::_close(fd) != 0) {
    std::error_code rm_ec;
    std::filesystem::remove(tmp, rm_ec);
    return false;
  }
  std::error_code ec;
  std::filesystem::rename(tmp, target, ec);
  if (ec) {
    // On Windows, rename fails if target already exists; replace atomically-ish.
    std::error_code rm_target_ec;
    std::filesystem::remove(target, rm_target_ec);
    ec.clear();
    std::filesystem::rename(tmp, target, ec);
    if (ec) {
      std::error_code rm_ec;
      std::filesystem::remove(tmp, rm_ec);
      return false;
    }
  }
  (void)sync_parent_dir;
  return true;
#else
  int open_flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_NOFOLLOW
  open_flags |= O_NOFOLLOW;
#endif
  const int fd = ::open(tmp.c_str(), open_flags, 0600);
  if (fd < 0) {
    return false;
  }
  const char* ptr = content.data();
  std::size_t rem = content.size();
  while (rem > 0) {
    const ssize_t written = ::write(fd, ptr, rem);
    if (written < 0) {
      if (errno == EINTR) {
        continue;
      }
      ::close(fd);
      std::error_code rm_ec;
      std::filesystem::remove(tmp, rm_ec);
      return false;
    }
    if (written == 0) {
      ::close(fd);
      std::error_code rm_ec;
      std::filesystem::remove(tmp, rm_ec);
      return false;
    }
    ptr += written;
    rem -= static_cast<std::size_t>(written);
  }
  if (::fsync(fd) != 0) {
    ::close(fd);
    std::error_code rm_ec;
    std::filesystem::remove(tmp, rm_ec);
    return false;
  }
  if (::close(fd) != 0) {
    std::error_code rm_ec;
    std::filesystem::remove(tmp, rm_ec);
    return false;
  }
  std::error_code ec;
  std::filesystem::rename(tmp, target, ec);
  if (ec) {
    std::error_code rm_ec;
    std::filesystem::remove(tmp, rm_ec);
    return false;
  }
  if (sync_parent_dir) {
    const std::filesystem::path parent = target.parent_path();
    if (!parent.empty()) {
      int dir_flags = O_RDONLY;
#ifdef O_DIRECTORY
      dir_flags |= O_DIRECTORY;
#endif
      const int dir_fd = ::open(parent.c_str(), dir_flags);
      if (dir_fd >= 0) {
        (void)::fsync(dir_fd);
        ::close(dir_fd);
      }
    }
  }
  return true;
#endif
}

// Requests kernel-mediated child termination if the parent process exits.
inline bool SetChildDeathSignal() noexcept {
#if defined(__linux__)
  return ::prctl(PR_SET_PDEATHSIG, SIGTERM) == 0;
#elif defined(__APPLE__)
  return false;
#elif defined(_WIN32)
  return false;
#else
  return false;
#endif
}

// Returns true if |p| resolves to an existing regular file that can be
// executed by the current process.
inline bool IsExecutableFile(const std::filesystem::path& p) {
  if (p.empty()) {
    return false;
  }
  std::error_code ec;
  const std::filesystem::file_status st = std::filesystem::status(p, ec);
  if (ec || !std::filesystem::is_regular_file(st)) {
    return false;
  }
#if defined(_WIN32)
  std::string ext = p.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return ext == ".exe" || ext == ".bat" || ext == ".cmd" || ext == ".com";
#else
  return ::access(p.c_str(), X_OK) == 0;
#endif
}

}  // namespace prismd::platform

#endif  // PRISMD_PLATFORM_COMPAT_H_
