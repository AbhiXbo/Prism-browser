// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Proxy URL Validator

#pragma once

#include <cstdint>
#include <string>

namespace prismd {

struct ProxyValidationResult {
  bool valid = false;
  std::string scheme;
  std::string host;
  uint16_t port = 0;
  bool has_auth = false;
  std::string error;
};

ProxyValidationResult ValidateProxyUrl(const std::string& raw_url);

}  // namespace prismd
