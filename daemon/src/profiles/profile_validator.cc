// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Record Validation Utilities

#include "profile_validator.h"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace prismd {

namespace {

bool EqualsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  return std::equal(a.begin(), a.end(), b.begin(), [](char lhs, char rhs) {
    return std::tolower(static_cast<unsigned char>(lhs)) ==
           std::tolower(static_cast<unsigned char>(rhs));
  });
}

bool ContainsNulByte(std::string_view value) {
  return value.find('\0') != std::string_view::npos;
}

bool ContainsControlChar(std::string_view value) {
  return std::any_of(value.begin(), value.end(), [](char ch) {
    const auto uc = static_cast<unsigned char>(ch);
    return uc < 0x20 || uc == 0x7f;
  });
}

void ValidateBoundedTextField(std::string_view value,
                              std::size_t max_length,
                              std::string_view label,
                              std::vector<std::string>& errors) {
  if (value.size() > max_length) {
    errors.emplace_back(std::string(label) + " exceeds maximum length");
  }
  if (ContainsNulByte(value)) {
    errors.emplace_back(std::string(label) + " must not contain NUL bytes");
  } else if (ContainsControlChar(value)) {
    errors.emplace_back(std::string(label) + " must not contain control characters");
  }
}

}  // namespace

ProfileValidationReport ValidateProfileRecord(const ProfileRecord& profile,
                                              const std::vector<AnchorSummary>& anchors) {
  ProfileValidationReport report;
  report.profile_id = profile.id;

  if (!profile.id.empty()) {
    ValidateBoundedTextField(profile.id, kMaxProfileIdLength, "Profile ID",
                             report.errors);
  }

  if (profile.name.empty()) {
    report.errors.emplace_back("Profile name must not be empty");
  } else {
    ValidateBoundedTextField(profile.name, kMaxProfileNameLength, "Profile name",
                             report.errors);
  }

  if (!EqualsIgnoreCase(profile.engine_flavor, "chromium") &&
      !EqualsIgnoreCase(profile.engine_flavor, "gecko")) {
    report.errors.emplace_back("Engine flavor must be 'chromium' or 'gecko'");
  }

  if (profile.anchor_id.empty()) {
    report.errors.emplace_back("Anchor ID must not be empty");
  } else {
    const std::size_t errors_before = report.errors.size();
    ValidateBoundedTextField(profile.anchor_id, kMaxAnchorIdLength, "Anchor ID",
                             report.errors);
    if (report.errors.size() == errors_before && !anchors.empty()) {
      const bool found = std::any_of(
          anchors.begin(), anchors.end(),
          [&profile](const AnchorSummary& anchor) {
            return anchor.anchor_id == profile.anchor_id;
          });
      if (!found) {
        report.warnings.emplace_back("Anchor ID not found in built-in catalog");
      }
    }
  }

  report.valid = report.errors.empty();
  return report;
}

}  // namespace prismd
