// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Deterministic Export Manifest Builder

#pragma once

#include <cstddef>
#include <string>

#include "device_capture.h"
#include "profile_snapshot.h"
#include "profile_store.h"

namespace prismd {

inline constexpr std::size_t kMaxManifestEntries = 10000;
inline constexpr std::size_t kMaxManifestIdBytes = 256;
inline constexpr std::size_t kMaxManifestCanonicalBytes = 4 * 1024 * 1024;

struct ExportManifest {
  std::string schema_version = "prism-export-v1";
  std::size_t profile_count = 0;
  std::size_t snapshot_count = 0;
  std::size_t capture_count = 0;
  std::string manifest_sha256;
};

ExportManifest BuildExportManifest(const ProfileStore& profiles,
                                   const SnapshotStore& snapshots,
                                   const DeviceCaptureStore& captures);

}  // namespace prismd
