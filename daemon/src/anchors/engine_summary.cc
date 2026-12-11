// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Registered Engine Summary & Integrity Aggregator

#include "engine_summary.h"

#include <vector>

namespace prismd {

EngineSummary SummarizeEngines(const ProfileStore& store) {
  EngineSummary summary{};
  const std::vector<RegisteredEngine> engines = store.ListEngines();
  summary.total_registered = engines.size();

  for (const auto& entry : engines) {
    ++summary.by_engine[entry.engine];
    if (store.VerifyEngineIntegrity(entry.engine, entry.version)) {
      ++summary.valid_count;
    } else {
      ++summary.invalid_count;
    }
  }

  return summary;
}

}  // namespace prismd
