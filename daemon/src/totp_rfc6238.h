// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// RFC 6238 Time-Based One-Time Password (TOTP) Generator (HMAC-SHA1)

#pragma once

#include <cstdint>
#include <string>

namespace prismd {

struct TotpResult {
  bool ok = false;
  std::string code;
  uint64_t remaining_seconds = 0;
  std::string error;
};

TotpResult GenerateTotpRfc6238(const std::string& base32_secret,
                               int64_t unix_time = 0,
                               uint32_t period = 30,
                               uint32_t digits = 6);

}  // namespace prismd
