// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Tamper-Evident SHA-256 Hash-Chained Audit Ledger

#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

struct AuditEntry {
  uint64_t seq = 0;
  std::string timestamp_utc;
  std::string event;
  std::string detail;
  std::string prev_hash;
  std::string hash;
};

class AuditLedger {
 public:
  static constexpr std::size_t kMaxTailEntries = 100000;

  explicit AuditLedger(std::filesystem::path data_dir);

  AuditLedger(const AuditLedger&) = delete;
  AuditLedger& operator=(const AuditLedger&) = delete;
  AuditLedger(AuditLedger&&) = delete;
  AuditLedger& operator=(AuditLedger&&) = delete;

  AuditEntry Append(const std::string& event, const std::string& detail);
  bool VerifyChain() const;
  std::vector<AuditEntry> Tail(std::size_t max_entries = 50) const;
  std::vector<AuditEntry> TailPage(std::size_t offset,
                                   std::size_t limit) const;

  static std::string EscapeJsonString(std::string_view input);
  static std::string FormatEntryJson(const AuditEntry& entry);

 private:
  void LoadLocked();
  bool PersistLocked() const;

  std::filesystem::path data_dir_;
  std::filesystem::path log_file_;
  mutable std::mutex mu_;
  std::vector<AuditEntry> entries_;
  bool load_corrupted_ = false;
  bool chain_broken_ = false;
};

}  // namespace prismd
