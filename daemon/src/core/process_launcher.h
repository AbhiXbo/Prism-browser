// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Process Launcher (Zero Stock-Chrome Faking, Isolated Data Dirs)

#pragma once

#include "profile_store.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#if defined(_WIN32)
#include <cstddef>
using pid_t = intptr_t;
#else
#include <sys/types.h>
#endif
#include <vector>

namespace prismd {

struct RunningProcessInfo {
  std::string profile_id;
  pid_t pid = -1;
  std::string binary_path;
  std::string profile_config_path;
  std::string user_data_dir;
  uint16_t proxy_port = 0;
};

struct LaunchResult {
  bool ok = false;
  std::string error;
  RunningProcessInfo info;
};

class ProcessLauncher {
 public:
  explicit ProcessLauncher(std::filesystem::path data_dir);
  ~ProcessLauncher();

  ProcessLauncher(const ProcessLauncher&) = delete;
  ProcessLauncher& operator=(const ProcessLauncher&) = delete;

  LaunchResult LaunchProfile(const ProfileRecord& profile,
                             const ProfileStore& store,
                             const std::string& binary_path,
                             uint16_t local_proxy_port,
                             const std::string& capture_id);
  bool StopProfile(const std::string& profile_id);
  std::vector<RunningProcessInfo> ListRunning();
  void StopAll();

 private:
  static constexpr std::size_t kMaxProfileIdBytes = 128;
  static constexpr std::size_t kMaxMetadataBytes = 1024;
  static constexpr std::size_t kMaxArgsCount = 64;
  static constexpr std::size_t kMaxArgBytes = 4096;
  static constexpr std::size_t kMaxTotalArgBytes = 32768;
  static constexpr std::size_t kMaxEnvEntries = 512;
  static constexpr std::size_t kMaxEnvEntryBytes = 8192;
  static constexpr std::size_t kMaxTotalEnvBytes = 131072;

  void ReapExitedLocked();

  std::filesystem::path data_dir_;
  mutable std::mutex mu_;
  std::map<std::string, RunningProcessInfo> running_;
};

}  // namespace prismd
