// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Case-Insensitive Audit Ledger Event Prefix Query

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "audit_ledger.h"

namespace prismd {

inline constexpr std::size_t kMaxAuditQueryLimit = AuditLedger::kMaxTailEntries;

std::vector<AuditEntry> FilterAuditByEvent(const AuditLedger& ledger,
                                           const std::string& event_prefix,
                                           std::size_t limit = 100);

std::vector<AuditEntry> FilterAuditByEventPage(const AuditLedger& ledger,
                                               const std::string& event_prefix,
                                               std::size_t offset,
                                               std::size_t limit = 100);

std::string EscapeAuditJsonString(std::string_view input);

std::string AuditEntriesToJson(const std::vector<AuditEntry>& entries);

}  // namespace prismd
