// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Data Directory Storage Budget Analyzer

#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

struct StorageBudgetReport {
  std::uint64_t budget_bytes = 536870912ULL;
  std::uint64_t total_bytes = 0;
  std::uint64_t profiles_bytes = 0;
  std::uint64_t snapshots_bytes = 0;
  std::uint64_t audit_bytes = 0;
  std::uint64_t other_bytes = 0;
  std::size_t file_count = 0;
  std::size_t profile_count = 0;
  std::size_t snapshot_count = 0;
  double utilization_pct = 0.0;
  bool over_budget = false;
};

StorageBudgetReport ComputeStorageBudget(
    const std::filesystem::path& data_dir,
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    std::uint64_t budget_bytes = 536870912ULL);

std::string StorageBudgetToJson(const StorageBudgetReport& report);

}  // namespace prismd
