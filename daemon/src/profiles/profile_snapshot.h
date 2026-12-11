// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Crash-Safe Atomic Profile Snapshot Store with SHA-256 Verification

#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

bool IsSafeSnapshotId(const std::string& id);

struct SnapshotRecord {
  std::string snapshot_id;
  std::string profile_id;
  std::string label;
  std::string created_at;
  std::string sha256;
};

class SnapshotStore {
 public:
  explicit SnapshotStore(std::filesystem::path data_dir);

  std::optional<SnapshotRecord> CreateSnapshot(const ProfileRecord& profile,
                                               const std::string& label);
  std::vector<SnapshotRecord> ListSnapshots(const std::string& profile_id) const;
  bool VerifySnapshot(const std::string& profile_id,
                      const std::string& snapshot_id) const;

 private:
  std::filesystem::path data_dir_;
  std::filesystem::path snapshots_dir_;
  mutable std::mutex mu_;
  uint64_t next_seq_ = 1;
};

}  // namespace prismd
