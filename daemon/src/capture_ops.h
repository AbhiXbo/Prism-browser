// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Real-Device Capture Store Lookup & Filtering Utilities

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "device_capture.h"

namespace prismd {

std::optional<DeviceCaptureRecord> FindCaptureById(const DeviceCaptureStore& store,
                                                   const std::string& capture_id);

std::vector<DeviceCaptureRecord> FilterCapturesByOs(const DeviceCaptureStore& store,
                                                    const std::string& os_family);

}  // namespace prismd
