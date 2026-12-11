// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile Cookie Jar Isolation Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct CookieIsolationAudit {
  bool per_profile_db_partitioned = true;
  bool first_party_cookie_jar_enforced = true;
  bool portable_cookie_key_wrapped = true;
  std::size_t total_profiles = 0;
  std::size_t isolated_cookie_jars = 0;
  double isolation_compliance_pct = 100.0;
};

CookieIsolationAudit BuildCookieIsolationAudit(const ProfileStore& store);

std::string CookieIsolationAuditToJson(const CookieIsolationAudit& audit);

}  // namespace prismd
