// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Name & Hardware Anchor Collision Audit

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "profile_store.h"

namespace prismd {

struct CollisionAuditReport {
  std::size_t total_profiles = 0;
  std::size_t duplicate_names = 0;
  std::size_t duplicate_anchors = 0;
  int uniqueness_score = 100;
  std::vector<std::string> findings;
};

CollisionAuditReport AuditProfileCollisions(const ProfileStore& store);

// Escapes quotes, backslashes, and all ASCII control bytes (0x00-0x1F, 0x7F)
// for safe RFC 8259 JSON serialization.
std::string EscapeCollisionAuditJson(std::string_view input);

// Serializes a CollisionAuditReport into a deterministic RFC 8259 JSON object.
std::string FormatCollisionAuditJson(const CollisionAuditReport& report);

}  // namespace prismd
