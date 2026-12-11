// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Device Capture Summary Aggregator

#include "capture_summary.h"

#include <string>
#include <unordered_set>
#include <vector>

namespace prismd {

CaptureSummary SummarizeCaptures(const DeviceCaptureStore& store) {
  CaptureSummary summary{};
  const std::vector<DeviceCaptureRecord> captures = store.ListCaptures();
  summary.total_captures = captures.size();

  std::unordered_set<std::string> gpu_renderers;
  gpu_renderers.reserve(captures.size());

  for (const auto& record : captures) {
    ++summary.by_os_family[record.os_family];
    if (!record.gpu_renderer.empty()) {
      gpu_renderers.insert(record.gpu_renderer);
    }
  }

  summary.unique_gpu_renderers = gpu_renderers.size();
  return summary;
}

}  // namespace prismd
