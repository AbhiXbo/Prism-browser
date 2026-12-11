// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Crash-Safe Atomic Profile Metadata (Group, Tags, Notes) Store

#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace prismd {

struct ProfileMeta {
  std::string profile_id;
  std::string group_name;
  std::string tags_csv;
  std::string notes;
};

class ProfileMetaStore {
 public:
  static constexpr std::size_t kMaxTagBytes = 64;

  static bool IsValidProfileId(const std::string& profile_id);
  static bool IsValidTag(const std::string& tag);

  explicit ProfileMetaStore(std::filesystem::path data_dir);

  ProfileMeta SetMeta(const std::string& profile_id,
                      const std::string& group_name,
                      const std::string& tags_csv,
                      const std::string& notes);

  std::optional<ProfileMeta> GetMeta(const std::string& profile_id) const;

 private:
  void LoadLocked();
  void PersistLocked() const;

  std::filesystem::path data_dir_;
  std::filesystem::path db_file_;
  mutable std::mutex mu_;
  std::map<std::string, ProfileMeta> meta_by_id_;
};

}  // namespace prismd
