// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Real-Device Capture Store & Cross-Realm Coherence Validator

#pragma once

#include <cstddef>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace prismd {

inline constexpr std::size_t kMaxCaptureIdBytes = 96;
inline constexpr std::size_t kMaxCaptureOsFamilyBytes = 32;
inline constexpr std::size_t kMaxCaptureGpuRendererBytes = 512;
inline constexpr std::size_t kMaxCaptureUserAgentBytes = 1024;
inline constexpr std::size_t kMaxCaptureTimezoneBytes = 128;
inline constexpr std::size_t kMaxCaptureLocaleBytes = 64;
inline constexpr std::size_t kMaxCaptureJsonBytes = 512 * 1024;  // 512 KiB

struct DeviceCaptureRecord {
  std::string capture_id;
  std::string os_family;     // "windows" | "macos" | "linux" | "android"
  std::string gpu_renderer;
  std::string user_agent;
  std::string timezone;
  std::string locale;
  std::string sha256;
};

struct CaptureImportResult {
  bool ok = false;
  std::string error;
  DeviceCaptureRecord record;
};

std::string DeviceCaptureRecordToJson(const DeviceCaptureRecord& record);

class DeviceCaptureStore {
 public:
  explicit DeviceCaptureStore(std::filesystem::path data_dir);

  CaptureImportResult ImportCapture(const std::string& capture_id,
                                    const std::string& os_family,
                                    const std::string& gpu_renderer,
                                    const std::string& user_agent,
                                    const std::string& timezone,
                                    const std::string& locale,
                                    const std::string& raw_json);
  std::vector<DeviceCaptureRecord> ListCaptures() const;

 private:
  void LoadLocked();

  std::filesystem::path captures_dir_;
  mutable std::mutex mu_;
  std::vector<DeviceCaptureRecord> captures_;
};

}  // namespace prismd
