// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Deterministic Export Manifest Builder

#include "export_manifest.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "crypto_vault.h"
#include "snapshot_ops.h"

namespace prismd {

namespace {

std::string_view ClampUtf8Safe(std::string_view value, std::size_t max_bytes) {
  if (value.size() <= max_bytes) {
    return value;
  }
  if (max_bytes == 0) {
    return {};
  }

  std::size_t cut = max_bytes;
  if ((static_cast<unsigned char>(value[cut]) & 0xC0U) == 0x80U) {
    std::size_t back = cut;
    std::size_t steps = 0;
    while (back > 0 && steps < 3 &&
           (static_cast<unsigned char>(value[back - 1]) & 0xC0U) == 0x80U) {
      --back;
      ++steps;
    }
    if (back > 0) {
      const unsigned char lead = static_cast<unsigned char>(value[back - 1]);
      std::size_t seq_len = 0;
      if ((lead & 0xE0U) == 0xC0U) {
        seq_len = 2;
      } else if ((lead & 0xF0U) == 0xE0U) {
        seq_len = 3;
      } else if ((lead & 0xF8U) == 0xF0U) {
        seq_len = 4;
      }
      if (seq_len > 0 && (back - 1) + seq_len > max_bytes) {
        cut = back - 1;
      }
    }
  }
  return value.substr(0, cut);
}

void AppendJsonEscaped(std::string& out, std::string_view value,
                       std::size_t max_bytes) {
  static constexpr char kHexDigits[] = "0123456789abcdef";

  const std::string_view bounded = ClampUtf8Safe(value, max_bytes);
  out.push_back('"');
  for (const char ch : bounded) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (uch) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (uch < 0x20U || uch == 0x7FU) {
          out.append("\\u00");
          out.push_back(kHexDigits[(uch >> 4U) & 0x0FU]);
          out.push_back(kHexDigits[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

bool TryAppendBounded(std::string& out, std::string_view chunk) {
  if (chunk.size() > kMaxManifestCanonicalBytes ||
      out.size() > kMaxManifestCanonicalBytes - chunk.size()) {
    return false;
  }
  out.append(chunk);
  return true;
}

}  // namespace

ExportManifest BuildExportManifest(const ProfileStore& profiles,
                                   const SnapshotStore& snapshots,
                                   const DeviceCaptureStore& captures) {
  ExportManifest manifest;

  const std::vector<ProfileRecord> profile_records = profiles.ListProfiles();
  const std::vector<DeviceCaptureRecord> capture_records =
      captures.ListCaptures();

  std::vector<std::string> profile_ids;
  profile_ids.reserve(std::min(profile_records.size(), kMaxManifestEntries));
  for (const auto& profile : profile_records) {
    if (profile.id.empty()) {
      continue;
    }
    if (profile_ids.size() >= kMaxManifestEntries) {
      break;
    }
    const std::string_view clamped =
        ClampUtf8Safe(profile.id, kMaxManifestIdBytes);
    if (!clamped.empty()) {
      profile_ids.emplace_back(clamped);
    }
  }
  std::sort(profile_ids.begin(), profile_ids.end());

  std::vector<std::string> capture_ids;
  capture_ids.reserve(std::min(capture_records.size(), kMaxManifestEntries));
  for (const auto& capture : capture_records) {
    if (capture.capture_id.empty()) {
      continue;
    }
    if (capture_ids.size() >= kMaxManifestEntries) {
      break;
    }
    const std::string_view clamped =
        ClampUtf8Safe(capture.capture_id, kMaxManifestIdBytes);
    if (!clamped.empty()) {
      capture_ids.emplace_back(clamped);
    }
  }
  std::sort(capture_ids.begin(), capture_ids.end());

  manifest.profile_count = profile_ids.size();
  manifest.snapshot_count =
      std::min(CountTotalSnapshots(snapshots, profiles), kMaxManifestEntries);
  manifest.capture_count = capture_ids.size();

  std::string canonical;
  const std::size_t estimated_size =
      128 + (profile_ids.size() + capture_ids.size()) * 48;
  canonical.reserve(std::min(estimated_size, kMaxManifestCanonicalBytes));

  canonical.append("{\"schema_version\":");
  AppendJsonEscaped(canonical, manifest.schema_version, kMaxManifestIdBytes);
  canonical.append(",\"profile_count\":");
  canonical.append(std::to_string(manifest.profile_count));
  canonical.append(",\"profiles\":[");

  std::string item;
  for (std::size_t i = 0; i < profile_ids.size(); ++i) {
    item.clear();
    if (i > 0) {
      item.push_back(',');
    }
    AppendJsonEscaped(item, profile_ids[i], kMaxManifestIdBytes);
    if (!TryAppendBounded(canonical, item)) {
      break;
    }
  }

  std::string mid;
  mid.append("],\"snapshot_count\":");
  mid.append(std::to_string(manifest.snapshot_count));
  mid.append(",\"capture_count\":");
  mid.append(std::to_string(manifest.capture_count));
  mid.append(",\"captures\":[");
  TryAppendBounded(canonical, mid);

  for (std::size_t i = 0; i < capture_ids.size(); ++i) {
    item.clear();
    if (i > 0) {
      item.push_back(',');
    }
    AppendJsonEscaped(item, capture_ids[i], kMaxManifestIdBytes);
    if (!TryAppendBounded(canonical, item)) {
      break;
    }
  }
  TryAppendBounded(canonical, "]}");

  manifest.manifest_sha256 = Sha256Hex(canonical);
  return manifest;
}

}  // namespace prismd
