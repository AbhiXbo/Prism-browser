// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Bundle Backup Digest Verifier

#pragma once

#include <cstddef>
#include <string>

namespace prismd {

inline constexpr std::size_t kMaxBackupBundleBytes =
    std::size_t{64} * 1024u * 1024u;

struct BackupVerifyResult {
  bool valid = false;
  std::string computed_sha256;
  std::string expected_sha256;
  std::size_t byte_length = 0;
};

BackupVerifyResult VerifyProfileBundleDigest(const std::string& bundle_json,
                                             const std::string& expected_sha256);

}  // namespace prismd
