// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Audit Ledger NDJSON Exporter

#include "audit_export.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "crypto_vault.h"

namespace prismd {

namespace {

static_assert(kMaxAuditNdjsonBytes >= 1,
              "kMaxAuditNdjsonBytes must allow at least one byte");

std::string_view ClampUtf8Safe(std::string_view value, std::size_t max_bytes) {
  if (value.size() <= max_bytes) {
    return value;
  }
  if (max_bytes == 0) {
    return {};
  }

  std::size_t cut = max_bytes;
  // If the cut lands on a UTF-8 continuation byte, step back at most 3 bytes
  // to check whether a multi-byte sequence was split across the boundary.
  if ((static_cast<unsigned char>(value[cut]) & 0xC0U) == 0x80U) {
    std::size_t back = cut;
    std::size_t steps = 0;
    while (back > 0 && steps < 3 &&
           (static_cast<unsigned char>(value[back - 1]) & 0xC0U) == 0x80U) {
      --back;
      ++steps;
    }
    if (back > 0) {
      const unsigned char lead = static_cast<unsigned char>(value[back - 1]);
      std::size_t seq_len = 0;
      if ((lead & 0xE0U) == 0xC0U) {
        seq_len = 2;
      } else if ((lead & 0xF0U) == 0xE0U) {
        seq_len = 3;
      } else if ((lead & 0xF8U) == 0xF0U) {
        seq_len = 4;
      }
      if (seq_len > 0 && seq_len > max_bytes - (back - 1)) {
        cut = back - 1;
      }
    }
  }
  return value.substr(0, cut);
}

void AppendJsonEscaped(std::string& out, std::string_view value,
                       std::size_t max_bytes) {
  static constexpr char kHexDigits[] = "0123456789abcdef";

  const std::string_view bounded = ClampUtf8Safe(value, max_bytes);
  out.push_back('"');
  for (const char ch : bounded) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (uch) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (uch < 0x20U || uch == 0x7FU) {
          out.append("\\u00");
          out.push_back(kHexDigits[(uch >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

}  // namespace

AuditExportResult ExportAuditNdjson(const AuditLedger& ledger,
                                    std::size_t max_entries) {
  AuditExportResult result;
  result.chain_valid = ledger.VerifyChain();

  if (max_entries == 0) {
    result.sha256 = Sha256Hex("");
    return result;
  }

  const std::size_t capped_max = std::min(max_entries, kMaxAuditExportEntries);
  const std::vector<AuditEntry> entries = ledger.Tail(capped_max);
  if (entries.empty()) {
    result.sha256 = Sha256Hex("");
    return result;
  }

  const std::size_t entry_limit =
      std::min(entries.size(), kMaxAuditExportEntries);
  constexpr std::size_t kApproxBytesPerEntry = 192;
  constexpr std::size_t kMaxReserveEntries =
      kMaxAuditNdjsonBytes / kApproxBytesPerEntry;
  const std::size_t reserve_bytes =
      std::min(entry_limit, kMaxReserveEntries) * kApproxBytesPerEntry;

  std::string ndjson;
  ndjson.reserve(reserve_bytes);

  std::string line;
  line.reserve(kApproxBytesPerEntry);

  std::size_t emitted = 0;
  for (std::size_t i = 0; i < entry_limit; ++i) {
    const AuditEntry& entry = entries[i];
    line.clear();
    line.append("{\"seq\":");
    line.append(std::to_string(entry.seq));
    line.append(",\"timestamp_utc\":");
    AppendJsonEscaped(line, entry.timestamp_utc, kMaxAuditFieldBytes);
    line.append(",\"event\":");
    AppendJsonEscaped(line, entry.event, kMaxAuditFieldBytes);
    line.append(",\"detail\":");
    AppendJsonEscaped(line, entry.detail, kMaxAuditFieldBytes);
    line.append(",\"hash\":");
    AppendJsonEscaped(line, entry.hash, kMaxAuditFieldBytes);
    line.push_back('}');

    const std::size_t separator = emitted > 0 ? 1U : 0U;
    if (line.size() > kMaxAuditNdjsonBytes - separator ||
        ndjson.size() > kMaxAuditNdjsonBytes - separator - line.size()) {
      break;
    }
    if (emitted > 0) {
      ndjson.push_back('\n');
    }
    ndjson.append(line);
    ++emitted;
  }

  result.entry_count = emitted;
  result.sha256 = Sha256Hex(ndjson);
  result.ndjson = std::move(ndjson);
  return result;
}

}  // namespace prismd
