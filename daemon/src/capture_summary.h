// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Device Capture Summary Aggregator

#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "device_capture.h"

namespace prismd {

struct CaptureSummary {
  std::size_t total_captures = 0;
  std::map<std::string, std::size_t> by_os_family;
  std::size_t unique_gpu_renderers = 0;
};

CaptureSummary SummarizeCaptures(const DeviceCaptureStore& store);

}  // namespace prismd
