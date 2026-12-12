// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Daemon Release Manifest Builder & Deterministic JSON Serializer

#include "release_manifest.h"

#include <sstream>
#include <string>
#include <string_view>

#include "snapshot_ops.h"

namespace prismd {

namespace {

std::string JsonEscape(std::string_view s) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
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
        if (c < 0x20) {
          out += "\\u00";
          out.push_back(kHexDigits[(c >> 4) & 0x0f]);
          out.push_back(kHexDigits[c & 0x0f]);
        } else {
          out.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  return out;
}

const char* BoolToJson(bool value) {
  return value ? "true" : "false";
}

}  // namespace

DaemonReleaseManifest BuildDaemonReleaseManifest(
    const std::string& version,
    const ProfileStore& store,
    const SnapshotStore& snapshots,
    const ProxyRelayManager& relays,
    const AuditLedger& ledger,
    const std::vector<AnchorSummary>& anchors) {
  DaemonReleaseManifest manifest;
  manifest.version = version;

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  std::size_t active_count = 0;
  for (const auto& profile : profiles) {
    if (!profile.deleted) {
      ++active_count;
    }
  }

  manifest.active_profiles = active_count;
  manifest.total_snapshots = CountTotalSnapshots(snapshots, store);
  manifest.active_relays = relays.ListRelays().size();
  manifest.builtin_anchors = anchors.size();
  manifest.audit_chain_valid = ledger.VerifyChain();

  return manifest;
}

std::string DaemonReleaseManifestToJson(const DaemonReleaseManifest& manifest) {
  std::ostringstream out;
  out << "{"
      << "\"version\":\"" << JsonEscape(manifest.version) << "\","
      << "\"architecture\":\"" << JsonEscape(manifest.architecture) << "\","
      << "\"license\":\"" << JsonEscape(manifest.license) << "\","
      << "\"cpp_standard\":\"" << JsonEscape(manifest.cpp_standard) << "\","
      << "\"python_runtime_dependency\":" << BoolToJson(manifest.python_runtime_dependency) << ","
      << "\"js_injection_enabled\":" << BoolToJson(manifest.js_injection_enabled) << ","
      << "\"active_profiles\":" << manifest.active_profiles << ","
      << "\"total_snapshots\":" << manifest.total_snapshots << ","
      << "\"active_relays\":" << manifest.active_relays << ","
      << "\"builtin_anchors\":" << manifest.builtin_anchors << ","
      << "\"audit_chain_valid\":" << BoolToJson(manifest.audit_chain_valid)
      << "}";
  return out.str();
}

}  // namespace prismd
