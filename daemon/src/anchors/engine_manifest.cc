// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Engine Manifest Verification Utility

#include "engine_manifest.h"

namespace prismd {

EngineVerifySummary VerifyAllRegisteredEngines(const ProfileStore& store) {
  EngineVerifySummary summary;
  const std::vector<RegisteredEngine> engines = store.ListEngines();
  summary.total = engines.size();

  for (const auto& e : engines) {
    if (store.VerifyEngineIntegrity(e.engine, e.version)) {
      ++summary.valid;
    } else {
      ++summary.tampered;
      summary.tampered_ids.push_back(e.engine + ":" + e.version);
    }
  }

  return summary;
}

}  // namespace prismd
