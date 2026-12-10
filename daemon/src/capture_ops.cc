// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Real-Device Capture Store Lookup & Filtering Utilities

#include "capture_ops.h"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <utility>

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

}  // namespace

std::optional<DeviceCaptureRecord> FindCaptureById(const DeviceCaptureStore& store,
                                                   const std::string& capture_id) {
  auto captures = store.ListCaptures();
  for (auto& capture : captures) {
    if (capture.capture_id == capture_id) {
      return std::move(capture);
    }
  }
  return std::nullopt;
}

std::vector<DeviceCaptureRecord> FilterCapturesByOs(const DeviceCaptureStore& store,
                                                    const std::string& os_family) {
  auto captures = store.ListCaptures();
  if (os_family.empty()) {
    return captures;
  }

  std::vector<DeviceCaptureRecord> filtered;
  filtered.reserve(captures.size());
  for (auto& capture : captures) {
    if (EqualsIgnoreCase(capture.os_family, os_family)) {
      filtered.push_back(std::move(capture));
    }
  }
  return filtered;
}

}  // namespace prismd
