// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Portable Key Readiness & Cross-Device Sync Status Inspector

#include "portable_key_status.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <ios>
#include <locale>
#include <sstream>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char raw_c : s) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (c < 0x20 || c == 0x7f) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(c));
          out += buf;
        } else {
          out.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  return out;
}

}  // namespace

PortableKeyStatus BuildPortableKeyStatus(const ProfileStore& store,
                                         const SnapshotStore& snapshots) {
  PortableKeyStatus status;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  status.total_profiles = profiles.size();

  std::size_t ready_profiles = 0;
  for (const auto& profile : profiles) {
    if (!profile.id.empty() && !snapshots.ListSnapshots(profile.id).empty()) {
      ++ready_profiles;
    }
  }
  status.portable_ready_profiles = ready_profiles;
  if (status.total_profiles == 0) {
    status.portable_readiness_pct = 100.0;
  } else {
    const double pct =
        100.0 * static_cast<double>(status.portable_ready_profiles) /
        static_cast<double>(status.total_profiles);
    status.portable_readiness_pct = std::clamp(pct, 0.0, 100.0);
  }

  status.machine_binding_disabled = true;
  status.cross_device_sync_compatible = true;
  return status;
}

std::string PortableKeyStatusToJson(const PortableKeyStatus& status) {
  double safe_pct = std::isfinite(status.portable_readiness_pct)
                        ? std::clamp(status.portable_readiness_pct, 0.0, 100.0)
                        : 0.0;
  if (safe_pct == 0.0) {
    safe_pct = 0.0;  // Avoid serializing -0.00.
  }

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"portable_key_version\":\""
      << JsonEscape(status.portable_key_version) << "\",\"key_derivation\":\""
      << JsonEscape(status.key_derivation) << "\",\"cipher\":\""
      << JsonEscape(status.cipher) << "\",\"machine_binding_disabled\":"
      << (status.machine_binding_disabled ? "true" : "false")
      << ",\"cross_device_sync_compatible\":"
      << (status.cross_device_sync_compatible ? "true" : "false")
      << ",\"total_profiles\":" << status.total_profiles
      << ",\"portable_ready_profiles\":" << status.portable_ready_profiles
      << ",\"portable_readiness_pct\":" << std::fixed << std::setprecision(2)
      << safe_pct << "}";
  return out.str();
}

}  // namespace prismd
