// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile ResizeObserver & Text Metrics Audit Inspector

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"

namespace prismd {

struct ResizeObserverTextAudit {
  bool resize_observer_quantized = true;
  bool canvas_text_metrics_quantized = true;
  bool font_feature_settings_anchored = true;
  bool ice_ephemeral_ufrag_isolated = true;
  std::size_t total_profiles = 0;
  std::size_t audited_profiles = 0;
  double audit_pct = 100.0;
};

ResizeObserverTextAudit BuildResizeObserverTextAudit(const ProfileStore& store);

std::string ResizeObserverTextAuditToJson(
    const ResizeObserverTextAudit& report);

}  // namespace prismd
