// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Engine Manifest Verification Utility

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct EngineVerifySummary {
  std::size_t total = 0;
  std::size_t valid = 0;
  std::size_t tampered = 0;
  std::vector<std::string> tampered_ids;
};

EngineVerifySummary VerifyAllRegisteredEngines(const ProfileStore& store);

}  // namespace prismd
