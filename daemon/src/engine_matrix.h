// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Engine-to-Profile Coverage Matrix Aggregator

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct EngineFlavorRow {
  std::string engine_flavor;
  std::size_t profile_count = 0;
  std::size_t registered_binaries = 0;
  bool has_valid_binary = false;
};

struct EngineProfileMatrix {
  std::size_t total_active_profiles = 0;
  std::size_t total_registered_engines = 0;
  std::vector<EngineFlavorRow> flavors;
};

EngineProfileMatrix BuildEngineProfileMatrix(const ProfileStore& store);

std::string EngineProfileMatrixToJson(const EngineProfileMatrix& matrix);

}  // namespace prismd
