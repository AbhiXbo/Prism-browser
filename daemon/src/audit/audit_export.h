// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger NDJSON Exporter

#pragma once

#include <cstddef>
#include <string>

#include "audit_ledger.h"

namespace prismd {

inline constexpr std::size_t kMaxAuditExportEntries = 10000;
inline constexpr std::size_t kMaxAuditFieldBytes = 4096;
inline constexpr std::size_t kMaxAuditNdjsonBytes = 8 * 1024 * 1024;

struct AuditExportResult {
  std::size_t entry_count = 0;
  bool chain_valid = true;
  std::string sha256;
  std::string ndjson;
};

AuditExportResult ExportAuditNdjson(const AuditLedger& ledger,
                                    std::size_t max_entries = 500);

}  // namespace prismd
