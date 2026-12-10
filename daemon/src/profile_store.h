// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Crash-Safe Atomic Profile Store & Honest SHA-256 EngineRegistry

#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace prismd {

inline constexpr std::size_t kMaxProfileIdBytes = 128;
inline constexpr std::size_t kMaxProfileNameBytes = 256;
inline constexpr std::size_t kMaxProfileAnchorIdBytes = 128;
inline constexpr std::size_t kMaxEngineVersionBytes = 64;
inline constexpr std::size_t kMaxEngineBinaryPathBytes = 4096;

bool IsSafeProfileId(const std::string& id);

struct ProfileRecord {
  std::string id;
  std::string name;
  std::string anchor_id;
  std::string engine_flavor;  // "chromium" | "gecko"
  std::string created_at;
  bool deleted = false;
};

std::string ProfileRecordToJson(const ProfileRecord& record);

struct RegisteredEngine {
  std::string engine;
  std::string version;
  std::string binary_path;
  std::string sha256;
  int cpp_modules = 35;
};

class ProfileStore {
 public:
  explicit ProfileStore(std::filesystem::path data_dir);

  ProfileRecord CreateProfile(const std::string& name,
                              const std::string& anchor_id,
                              const std::string& engine_flavor = "chromium");
  std::vector<ProfileRecord> ListProfiles() const;
  std::optional<ProfileRecord> GetProfile(const std::string& id) const;
  bool DeleteProfile(const std::string& id);

  bool RegisterEngine(const std::string& engine,
                      const std::string& version,
                      const std::string& binary_path,
                      int cpp_modules = 35);
  std::vector<RegisteredEngine> ListEngines() const;
  const std::filesystem::path& data_dir() const { return data_dir_; }
  bool VerifyEngineIntegrity(const std::string& engine, const std::string& version) const;

 private:
  void LoadLocked();
  void PersistLocked() const;

  std::filesystem::path data_dir_;
  std::filesystem::path profiles_file_;
  std::filesystem::path engines_file_;
  mutable std::mutex mu_;
  std::vector<ProfileRecord> profiles_;
  std::vector<RegisteredEngine> engines_;
  uint64_t next_seq_ = 1;
};

}  // namespace prismd
