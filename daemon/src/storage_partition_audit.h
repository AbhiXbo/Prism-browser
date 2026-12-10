// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Storage Partitioning Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct StoragePartitionAudit {
  bool fpi_storage_key_enforced = true;
  bool broadcast_channel_isolated = true;
  bool shared_worker_isolated = true;
  bool web_locks_isolated = true;
  bool quota_gib_bucketing_enabled = true;
  std::size_t total_profiles = 0;
  std::size_t partitioned_profiles = 0;
  double partition_coverage_pct = 100.0;
};

StoragePartitionAudit BuildStoragePartitionAudit(const ProfileStore& store);

std::string StoragePartitionAuditToJson(const StoragePartitionAudit& audit);

}  // namespace prismd
