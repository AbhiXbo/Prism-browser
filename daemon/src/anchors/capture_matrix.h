// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Hardware Capture Matrix Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "anchor_catalog.h"

namespace prismd {

struct CaptureMatrixCell {
  std::string os_family;
  std::string gpu_vendor;
  std::size_t count = 0;
};

struct CaptureMatrixReport {
  std::size_t total_captures = 0;
  std::size_t os_count = 0;
  std::size_t vendor_count = 0;
  std::map<std::string, std::size_t> by_os;
  std::map<std::string, std::size_t> by_vendor;
  std::vector<CaptureMatrixCell> cells;
};

CaptureMatrixReport BuildCaptureMatrix(const std::vector<AnchorSummary>& anchors);
std::string CaptureMatrixToJson(const CaptureMatrixReport& report);

}  // namespace prismd
