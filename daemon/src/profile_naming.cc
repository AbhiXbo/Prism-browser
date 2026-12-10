// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Profile Naming Validation, Slug Generation & Uniqueness Checks

#include "profile_naming.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace prismd {

namespace {

constexpr std::size_t kMaxRawProfileNameBytes = 128;
constexpr std::size_t kMaxProfileNameLength = 80;

bool IsControlChar(char ch) {
  const auto uc = static_cast<unsigned char>(ch);
  return uc < 0x20U || uc == 0x7FU;
}

bool ContainsControlChar(std::string_view input) {
  return std::any_of(input.begin(), input.end(), IsControlChar);
}

std::string NormalizeName(std::string_view input) {
  const std::size_t bounded_len = std::min(input.size(), kMaxRawProfileNameBytes);
  std::string cleaned;
  cleaned.reserve(bounded_len);
  for (std::size_t i = 0; i < bounded_len; ++i) {
    if (!IsControlChar(input[i])) {
      cleaned.push_back(input[i]);
    }
  }

  std::size_t start = 0;
  while (start < cleaned.size() && cleaned[start] == ' ') {
    ++start;
  }

  std::size_t end = cleaned.size();
  while (end > start && cleaned[end - 1] == ' ') {
    --end;
  }

  return cleaned.substr(start, end - start);
}

bool EqualsIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  return std::equal(a.begin(), a.end(), b.begin(), [](char lhs, char rhs) {
    return std::tolower(static_cast<unsigned char>(lhs)) ==
           std::tolower(static_cast<unsigned char>(rhs));
  });
}

std::string BuildSlug(std::string_view normalized_name) {
  std::string slug;
  slug.reserve(normalized_name.size());

  bool pending_hyphen = false;
  for (char ch : normalized_name) {
    const auto uc = static_cast<unsigned char>(ch);
    if ((uc >= 'a' && uc <= 'z') || (uc >= '0' && uc <= '9')) {
      if (pending_hyphen && !slug.empty()) {
        slug.push_back('-');
      }
      pending_hyphen = false;
      slug.push_back(static_cast<char>(uc));
    } else if (uc >= 'A' && uc <= 'Z') {
      if (pending_hyphen && !slug.empty()) {
        slug.push_back('-');
      }
      pending_hyphen = false;
      slug.push_back(static_cast<char>(uc - 'A' + 'a'));
    } else {
      pending_hyphen = true;
    }
  }

  if (slug.empty()) {
    return "profile";
  }
  return slug;
}

}  // namespace

NameCheckResult CheckProfileName(const ProfileStore& store,
                                 const std::string& proposed_name) {
  NameCheckResult result;

  if (proposed_name.size() > kMaxRawProfileNameBytes) {
    result.reason = "Profile name must be at most 128 bytes";
    return result;
  }

  if (ContainsControlChar(proposed_name)) {
    result.reason = "Profile name must not contain control characters";
    return result;
  }

  std::string normalized = NormalizeName(proposed_name);
  if (normalized.empty()) {
    result.reason = "Profile name must not be empty";
    return result;
  }

  if (normalized.size() > kMaxProfileNameLength) {
    result.reason = "Profile name must be at most 80 characters";
    return result;
  }

  result.valid = true;
  result.normalized_name = std::move(normalized);
  result.slug = BuildSlug(result.normalized_name);

  const auto profiles = store.ListProfiles();
  for (const auto& existing : profiles) {
    if (existing.deleted) {
      continue;
    }
    if (EqualsIgnoreCase(NormalizeName(existing.name),
                         result.normalized_name)) {
      result.available = false;
      result.reason = "Profile name is already in use";
      return result;
    }
  }

  result.available = true;
  return result;
}

}  // namespace prismd
