// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Registered Engine Summary & Integrity Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "profile_store.h"

namespace prismd {

struct EngineSummary {
  std::size_t total_registered = 0;
  std::size_t valid_count = 0;
  std::size_t invalid_count = 0;
  std::map<std::string, std::size_t> by_engine;
};

EngineSummary SummarizeEngines(const ProfileStore& store);

}  // namespace prismd
