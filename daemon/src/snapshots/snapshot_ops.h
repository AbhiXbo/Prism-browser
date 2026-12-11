// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Snapshot Store Query Operations

#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

std::optional<SnapshotRecord> FindSnapshotById(const SnapshotStore& store,
                                               const std::string& profile_id,
                                               const std::string& snapshot_id);

std::size_t CountTotalSnapshots(const SnapshotStore& store,
                                const ProfileStore& profiles);

}  // namespace prismd
