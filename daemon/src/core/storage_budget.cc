// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Data Directory Storage Budget Analyzer

#include "storage_budget.h"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string_view>
#include <system_error>
#include <vector>

#include "snapshot_ops.h"

namespace prismd {

namespace {

enum class StorageCategory {
  kProfiles,
  kSnapshots,
  kAudit,
  kOther,
};

bool IsControlByte(unsigned char uch) noexcept {
  return uch < 0x20U || uch == 0x7FU;
}

bool ContainsControlOrNul(std::string_view input) noexcept {
  for (const char ch : input) {
    if (IsControlByte(static_cast<unsigned char>(ch))) {
      return true;
    }
  }
  return false;
}

std::string StripControlChars(std::string input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (!IsControlByte(uch)) {
      out.push_back(static_cast<char>(uch));
    }
  }
  return out;
}

std::uint64_t SaturatingAddU64(std::uint64_t a, std::uint64_t b) noexcept {
  constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
  if (a > kMax - b) {
    return kMax;
  }
  return a + b;
}

std::size_t SaturatingAddSize(std::size_t a, std::size_t b) noexcept {
  constexpr std::size_t kMax = std::numeric_limits<std::size_t>::max();
  if (a > kMax - b) {
    return kMax;
  }
  return a + b;
}

std::uint64_t ClampToU64(std::uintmax_t value) noexcept {
  constexpr std::uintmax_t kMax =
      static_cast<std::uintmax_t>(std::numeric_limits<std::uint64_t>::max());
  return value > kMax ? std::numeric_limits<std::uint64_t>::max()
                      : static_cast<std::uint64_t>(value);
}

double SanitizeUtilizationPct(double value) noexcept {
  if (!std::isfinite(value) || value <= 0.0) {
    return 0.0;
  }
  return value;
}

std::string ToLowerAscii(std::string_view input) {
  std::string lowered;
  lowered.reserve(input.size());
  for (const char raw : input) {
    const unsigned char ch = static_cast<unsigned char>(raw);
    if (ch >= 'A' && ch <= 'Z') {
      lowered.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      lowered.push_back(static_cast<char>(ch));
    }
  }
  return lowered;
}

bool HasDirectoryComponent(const std::filesystem::path& rel_path,
                           std::string_view target_lower) {
  const std::filesystem::path parent = rel_path.parent_path();
  for (const auto& part : parent) {
    if (ToLowerAscii(part.string()) == target_lower) {
      return true;
    }
  }
  return false;
}

StorageCategory CategorizePath(const std::filesystem::path& rel_path) {
  const std::string lowered = ToLowerAscii(rel_path.generic_string());
  if (HasDirectoryComponent(rel_path, "snapshots") ||
      lowered.find("snapshot") != std::string::npos) {
    return StorageCategory::kSnapshots;
  }
  if (lowered.find("audit") != std::string::npos) {
    return StorageCategory::kAudit;
  }
  if (HasDirectoryComponent(rel_path, "profiles") ||
      lowered.find("profile") != std::string::npos) {
    return StorageCategory::kProfiles;
  }
  return StorageCategory::kOther;
}

}  // namespace

StorageBudgetReport ComputeStorageBudget(const std::filesystem::path& data_dir,
                                         const ProfileStore& store,
                                         const SnapshotStore& snapshots,
                                         std::uint64_t budget_bytes) {
  StorageBudgetReport report{};
  report.budget_bytes = budget_bytes;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  report.profile_count = profiles.size();
  report.snapshot_count =
      profiles.empty() ? 0U : CountTotalSnapshots(snapshots, store);

  const std::string dir_str = data_dir.string();
  const bool valid_data_dir =
      !dir_str.empty() && !ContainsControlOrNul(dir_str);

  std::error_code ec;
  const bool exists = valid_data_dir && std::filesystem::exists(data_dir, ec);
  if (!ec && exists && std::filesystem::is_directory(data_dir, ec) && !ec) {
    std::filesystem::recursive_directory_iterator it(
        data_dir, std::filesystem::directory_options::skip_permission_denied,
        ec);
    const std::filesystem::recursive_directory_iterator end;

    while (!ec && it != end) {
      const std::string entry_path_str = it->path().string();
      if (!ContainsControlOrNul(entry_path_str)) {
        std::error_code entry_ec;
        const std::filesystem::file_status st = it->symlink_status(entry_ec);
        if (!entry_ec && std::filesystem::is_regular_file(st)) {
          const std::uintmax_t raw_size = it->file_size(entry_ec);
          if (!entry_ec) {
            const std::uint64_t file_bytes = ClampToU64(raw_size);
            report.total_bytes =
                SaturatingAddU64(report.total_bytes, file_bytes);
            report.file_count = SaturatingAddSize(report.file_count, 1U);

            std::error_code rel_ec;
            std::filesystem::path rel_path =
                std::filesystem::relative(it->path(), data_dir, rel_ec);
            if (rel_ec || rel_path.empty()) {
              rel_path = it->path().filename();
            }

            switch (CategorizePath(rel_path)) {
              case StorageCategory::kProfiles:
                report.profiles_bytes =
                    SaturatingAddU64(report.profiles_bytes, file_bytes);
                break;
              case StorageCategory::kSnapshots:
                report.snapshots_bytes =
                    SaturatingAddU64(report.snapshots_bytes, file_bytes);
                break;
              case StorageCategory::kAudit:
                report.audit_bytes =
                    SaturatingAddU64(report.audit_bytes, file_bytes);
                break;
              case StorageCategory::kOther:
                report.other_bytes =
                    SaturatingAddU64(report.other_bytes, file_bytes);
                break;
            }
          }
        }
      }

      it.increment(ec);
    }
  }

  if (budget_bytes > 0 && report.total_bytes > 0) {
    const double ratio = static_cast<double>(report.total_bytes) /
                         static_cast<double>(budget_bytes);
    const double raw_pct = ratio * 100.0;
    const double scaled = raw_pct * 100.0;
    const double rounded =
        (std::isfinite(raw_pct) && std::isfinite(scaled))
            ? (std::round(scaled) / 100.0)
            : 0.0;
    report.utilization_pct = SanitizeUtilizationPct(rounded);
    report.over_budget = report.total_bytes > budget_bytes;
  } else {
    report.utilization_pct = 0.0;
    report.over_budget = false;
  }

  return report;
}

std::string StorageBudgetToJson(const StorageBudgetReport& report) {
  const double safe_pct = SanitizeUtilizationPct(report.utilization_pct);

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"budget_bytes\":" << report.budget_bytes
      << ",\"total_bytes\":" << report.total_bytes
      << ",\"profiles_bytes\":" << report.profiles_bytes
      << ",\"snapshots_bytes\":" << report.snapshots_bytes
      << ",\"audit_bytes\":" << report.audit_bytes
      << ",\"other_bytes\":" << report.other_bytes
      << ",\"file_count\":" << report.file_count
      << ",\"profile_count\":" << report.profile_count
      << ",\"snapshot_count\":" << report.snapshot_count
      << ",\"utilization_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct
      << ",\"over_budget\":" << (report.over_budget ? "true" : "false") << "}";
  std::string json = out.str();
  if (ContainsControlOrNul(json)) {
    return StripControlChars(std::move(json));
  }
  return json;
}

}  // namespace prismd
