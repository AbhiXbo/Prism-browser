// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Letterbox 200x100, Container Query, WCO, and SCTP Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct LetterboxSctpAudit {
  bool letterbox_200x100_enforced = true;
  bool container_query_clamped = true;
  bool wco_geometry_clamped = true;
  bool sctp_datachannel_guarded = true;
  std::size_t total_profiles = 0;
  std::size_t compliant_profiles = 0;
  double compliance_pct = 100.0;
};

LetterboxSctpAudit BuildLetterboxSctpAudit(const ProfileStore& store);

std::string LetterboxSctpAuditToJson(const LetterboxSctpAudit& report);

}  // namespace prismd
