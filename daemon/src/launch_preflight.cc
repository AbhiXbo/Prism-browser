// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Profile Launch Preflight Checker

#include "launch_preflight.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace prismd {

namespace {

bool ContainsControlOrNul(std::string_view value) noexcept {
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool ContainsPathTraversal(std::string_view value) noexcept {
  if (value == ".") {
    return true;
  }
  if (value.find("..") != std::string_view::npos) {
    return true;
  }
  if (value.find('/') != std::string_view::npos ||
      value.find('\\') != std::string_view::npos) {
    return true;
  }
  return false;
}

std::string SanitizeErrorText(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    if (uch < 0x20U || uch == 0x7FU) {
      continue;
    }
    clean.push_back(ch);
  }
  return clean;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  static constexpr char kHex[] = "0123456789abcdef";
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (ch) {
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
          out.push_back(kHex[(uch >> 4U) & 0x0FU]);
          out.push_back(kHex[uch & 0x0FU]);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

void AppendJsonBool(std::string& out, bool value) {
  out.append(value ? "true" : "false");
}

void AppendChecksArray(std::string& out,
                       const std::vector<PreflightCheck>& checks) {
  out.push_back('[');
  for (std::size_t i = 0; i < checks.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const PreflightCheck& check = checks[i];
    out.append("{\"code\":");
    AppendJsonEscaped(out, check.code);
    out.append(",\"severity\":");
    AppendJsonEscaped(out, check.severity);
    out.append(",\"message\":");
    AppendJsonEscaped(out, check.message);
    out.push_back('}');
  }
  out.push_back(']');
}

}  // namespace

LaunchPreflightReport RunLaunchPreflight(
    const ProfileRecord& profile,
    const std::vector<AnchorSummary>& anchors,
    const std::vector<ProxyRelayInfo>& relays,
    bool engine_registered) {
  LaunchPreflightReport report;
  report.profile_id = profile.id;
  report.profile_name = profile.name;
  report.anchor_id = profile.anchor_id;
  report.engine_flavor = profile.engine_flavor;
  report.engine_registered = engine_registered;

  const bool ctrl_profile_id = ContainsControlOrNul(profile.id);
  const bool traversal_profile_id = ContainsPathTraversal(profile.id);
  const bool invalid_profile_id = ctrl_profile_id || traversal_profile_id;
  if (invalid_profile_id) {
    const std::string detail =
        ctrl_profile_id
            ? "Profile ID contains disallowed NUL bytes or control characters."
            : "Profile ID contains disallowed path traversal or path separator "
              "characters.";
    report.blockers.push_back(PreflightCheck{
        "INVALID_PROFILE_ID",
        "blocker",
        detail,
    });
  }

  if (profile.deleted) {
    const std::string clean_id = SanitizeErrorText(profile.id);
    const std::string detail =
        clean_id.empty()
            ? "Profile is marked as deleted and cannot be launched."
            : "Profile '" + clean_id +
                  "' is marked as deleted and cannot be launched.";
    report.blockers.push_back(PreflightCheck{
        "PROFILE_DELETED",
        "blocker",
        detail,
    });
  }

  const bool ctrl_anchor_id = ContainsControlOrNul(profile.anchor_id);
  const bool traversal_anchor_id = ContainsPathTraversal(profile.anchor_id);
  const bool invalid_anchor_id = ctrl_anchor_id || traversal_anchor_id;
  if (!profile.anchor_id.empty() && !invalid_anchor_id) {
    for (const AnchorSummary& anchor : anchors) {
      if (anchor.anchor_id == profile.anchor_id) {
        report.anchor_found = true;
        break;
      }
    }
  }
  if (!report.anchor_found) {
    std::string detail;
    if (profile.anchor_id.empty()) {
      detail = "Profile has no hardware anchor assigned.";
    } else if (ctrl_anchor_id) {
      detail =
          "Hardware anchor ID contains disallowed NUL bytes or control "
          "characters.";
    } else if (traversal_anchor_id) {
      detail =
          "Hardware anchor ID contains disallowed path traversal or path "
          "separator characters.";
    } else {
      detail = "Hardware anchor '" + SanitizeErrorText(profile.anchor_id) +
               "' was not found in the anchor catalog.";
    }
    report.blockers.push_back(PreflightCheck{
        "ANCHOR_NOT_FOUND",
        "blocker",
        detail,
    });
  }

  if (profile.engine_flavor != "chromium" && profile.engine_flavor != "gecko") {
    std::string detail;
    if (profile.engine_flavor.empty()) {
      detail = "Engine flavor is empty; expected 'chromium' or 'gecko'.";
    } else if (ContainsControlOrNul(profile.engine_flavor)) {
      detail =
          "Engine flavor contains disallowed NUL bytes or control characters; "
          "expected 'chromium' or 'gecko'.";
    } else if (ContainsPathTraversal(profile.engine_flavor)) {
      detail =
          "Engine flavor contains disallowed path traversal or path separator "
          "characters; expected 'chromium' or 'gecko'.";
    } else {
      detail = "Engine flavor '" + SanitizeErrorText(profile.engine_flavor) +
               "' is unsupported; expected 'chromium' or 'gecko'.";
    }
    report.blockers.push_back(PreflightCheck{
        "INVALID_ENGINE_FLAVOR",
        "blocker",
        detail,
    });
  }

  if (!profile.id.empty() && !invalid_profile_id) {
    for (const ProxyRelayInfo& relay : relays) {
      if (relay.profile_id == profile.id && !relay.local_host.empty() &&
          relay.local_port != 0 && !ContainsControlOrNul(relay.local_host)) {
        report.relay_active = true;
        break;
      }
    }
  }
  if (!report.relay_active) {
    report.warnings.push_back(PreflightCheck{
        "NO_ACTIVE_PROXY_RELAY",
        "warning",
        "No active proxy relay is bound to this profile; launch will use a "
        "direct connection.",
    });
  }

  if (!report.engine_registered) {
    const std::string detail =
        profile.engine_flavor.empty()
            ? "Engine binary is not registered in the engine registry (engine "
              "flavor is empty)."
            : "Engine binary for flavor '" +
                  SanitizeErrorText(profile.engine_flavor) +
                  "' is not registered in the engine registry.";
    report.warnings.push_back(PreflightCheck{
        "ENGINE_BINARY_UNREGISTERED",
        "warning",
        detail,
    });
  }

  report.ready = report.blockers.empty();
  return report;
}

std::string LaunchPreflightToJson(const LaunchPreflightReport& report) {
  std::string out;
  constexpr std::size_t kBaseReserve = 256U;
  constexpr std::size_t kPerCheckReserve = 160U;
  constexpr std::size_t kMaxReserve = 1024U * 1024U;
  const std::size_t check_count =
      report.blockers.size() + report.warnings.size();
  const std::size_t reserve_bytes =
      check_count > (kMaxReserve - kBaseReserve) / kPerCheckReserve
          ? kMaxReserve
          : kBaseReserve + check_count * kPerCheckReserve;
  out.reserve(reserve_bytes);

  out.append("{\"profile_id\":");
  AppendJsonEscaped(out, report.profile_id);
  out.append(",\"profile_name\":");
  AppendJsonEscaped(out, report.profile_name);
  out.append(",\"anchor_id\":");
  AppendJsonEscaped(out, report.anchor_id);
  out.append(",\"engine_flavor\":");
  AppendJsonEscaped(out, report.engine_flavor);
  out.append(",\"ready\":");
  AppendJsonBool(out, report.ready);
  out.append(",\"anchor_found\":");
  AppendJsonBool(out, report.anchor_found);
  out.append(",\"relay_active\":");
  AppendJsonBool(out, report.relay_active);
  out.append(",\"engine_registered\":");
  AppendJsonBool(out, report.engine_registered);
  out.append(",\"blockers\":");
  AppendChecksArray(out, report.blockers);
  out.append(",\"warnings\":");
  AppendChecksArray(out, report.warnings);
  out.push_back('}');

  return out;
}

}  // namespace prismd
